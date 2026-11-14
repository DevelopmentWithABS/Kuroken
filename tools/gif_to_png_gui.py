"""
GIF to PNG Extractor  -  a small app that turns GIF animations into PNG frames.

Start it:   python gif_to_png_gui.py        (or double-click GifToPng.bat on Windows)
Needs:      pip install pillow              (optional: pip install tkinterdnd2  for drag & drop)

How to use
  1. Add GIFs (button, or drag & drop them / a folder of GIFs onto the window).
  2. Click a GIF in the list to preview it. Use "From / To" to export only some frames
     (e.g. one move out of a GIF that holds several moves).
     To get several moves from ONE GIF: select it, press "Duplicate", set the other range.
  3. Type the "Output name" you want (for the game: idle, walk, run, turn, punch, hit_face ...).
  4. Choose where the PNGs go: next to each GIF, or one folder of your choice - any folder.
  5. Press Convert.  Frames are saved as 001.png, 002.png, ...
"""
import base64
import io
import os
import queue
import re
import subprocess
import sys
import threading

from PIL import Image, ImageChops, ImageSequence

try:
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
except ImportError:              # lets the core functions be imported without a screen
    tk = None

try:
    from tkinterdnd2 import DND_FILES, TkinterDnD
    HAVE_DND = True
except Exception:
    HAVE_DND = False


# ----------------------------------------------------------------------------------------
#  Core (no GUI): reading GIFs, removing a solid background, writing PNGs
# ----------------------------------------------------------------------------------------
BAD_CHARS = re.compile(r'[<>:"/\\|?*]')


def clean_name(name):
    name = BAD_CHARS.sub("_", name.strip()).strip(". ")
    return name or "frames"


def decode_gif(path):
    """All frames of a GIF as RGBA images (in order) + the delay of each frame in ms."""
    frames, durations = [], []
    with Image.open(path) as im:
        for frame in ImageSequence.Iterator(im):
            durations.append(frame.info.get("duration", 100) or 100)
            frames.append(frame.convert("RGBA"))
    return frames, durations


def remove_solid_background(img, tolerance):
    """Makes the colour of the top-left pixel transparent (for GIFs with a solid background)."""
    if img.getpixel((0, 0))[3] == 0:          # already transparent -> nothing to do
        return img
    bg = img.getpixel((0, 0))[:3]
    diff = ImageChops.difference(img.convert("RGB"), Image.new("RGB", img.size, bg))
    r, g, b = diff.split()
    biggest = ImageChops.lighter(ImageChops.lighter(r, g), b)
    mask = biggest.point(lambda v: 0 if v <= tolerance else 255)
    out = img.copy()
    out.putalpha(ImageChops.multiply(img.getchannel("A"), mask))
    return out


class GifItem:
    """One entry of the list: a GIF plus which frames to export and what to call them."""

    def __init__(self, path):
        self.path = path
        with Image.open(path) as im:
            self.count = getattr(im, "n_frames", 1)
            self.size = im.size
        self.start = 1
        self.end = self.count
        self.out_name = clean_name(os.path.splitext(os.path.basename(path))[0])
        self._decoded = None

    def decoded(self):
        if self._decoded is None:
            self._decoded = decode_gif(self.path)
        return self._decoded

    def selected_count(self):
        return self.end - self.start + 1


class Options:
    def __init__(self, out_root=None, subfolder=True, remove_bg=False, tolerance=10):
        self.out_root = out_root or None      # None = next to each GIF
        self.subfolder = subfolder
        self.remove_bg = remove_bg
        self.tolerance = tolerance


def plan_output(item, opts):
    """Returns (folder, function frame_number -> file name)."""
    base = opts.out_root or os.path.dirname(os.path.abspath(item.path))
    if opts.subfolder:
        return os.path.join(base, item.out_name), (lambda n: f"{n:03d}.png")
    return base, (lambda n: f"{item.out_name}_{n:03d}.png")


def old_frame_files(item, opts):
    """PNG files from an earlier export of this item (so they can be replaced cleanly)."""
    folder, _ = plan_output(item, opts)
    if not os.path.isdir(folder):
        return []
    pattern = r"^\d+\.png$" if opts.subfolder else rf"^{re.escape(item.out_name)}_\d+\.png$"
    return [os.path.join(folder, f) for f in os.listdir(folder) if re.match(pattern, f, re.I)]


def export_item(item, opts, on_frame=None):
    frames, _ = item.decoded()
    chosen = frames[item.start - 1:item.end]
    folder, filename = plan_output(item, opts)
    os.makedirs(folder, exist_ok=True)
    for number, frame in enumerate(chosen, start=1):
        img = remove_solid_background(frame, opts.tolerance) if opts.remove_bg else frame
        img.save(os.path.join(folder, filename(number)))
        if on_frame:
            on_frame()
    return folder, len(chosen)


def open_folder(path):
    try:
        if sys.platform.startswith("win"):
            os.startfile(path)                      # noqa
        elif sys.platform == "darwin":
            subprocess.Popen(["open", path])
        else:
            subprocess.Popen(["xdg-open", path])
    except Exception:
        pass


# ----------------------------------------------------------------------------------------
#  GUI
# ----------------------------------------------------------------------------------------
PREVIEW = 320


class App:
    def __init__(self, root):
        self.root = root
        root.title("GIF to PNG Extractor")
        root.geometry("1040x740")
        root.minsize(940, 680)

        self.items = {}              # tree row id -> GifItem
        self.cur = None
        self.frame_index = 0
        self.playing = False
        self.play_job = None
        self.photo = None
        self.loading_vars = False
        self.slider_busy = False
        self.busy = False
        self.messages = queue.Queue()

        self.build_ui()
        if HAVE_DND:
            root.drop_target_register(DND_FILES)
            root.dnd_bind("<<Drop>>", self.on_drop)

    # ---------------- layout ----------------
    def build_ui(self):
        root = self.root
        root.columnconfigure(0, weight=1)
        root.rowconfigure(1, weight=1)

        bar = ttk.Frame(root, padding=(10, 8))
        bar.grid(row=0, column=0, sticky="ew")
        for text, cmd in (("Add GIFs...", self.add_files), ("Add folder...", self.add_folder),
                          ("Duplicate", self.duplicate), ("Remove", self.remove), ("Clear", self.clear)):
            ttk.Button(bar, text=text, command=cmd).pack(side="left", padx=(0, 6))
        hint = ("Drag && drop GIFs or folders here" if HAVE_DND
                else "(tip: pip install tkinterdnd2  adds drag && drop)").replace("&&", "&")
        ttk.Label(bar, text=hint, foreground="#666").pack(side="right")

        middle = ttk.Frame(root, padding=(10, 0))
        middle.grid(row=1, column=0, sticky="nsew")
        middle.columnconfigure(0, weight=1)
        middle.rowconfigure(0, weight=1)

        # list of GIFs
        cols = ("gif", "frames", "size", "range", "name")
        self.tree = ttk.Treeview(middle, columns=cols, show="headings", selectmode="browse", height=12)
        for col, title, width in (("gif", "GIF", 230), ("frames", "Frames", 60), ("size", "Size", 80),
                                  ("range", "Export frames", 100), ("name", "Output name", 130)):
            self.tree.heading(col, text=title)
            self.tree.column(col, width=width, anchor="w" if col in ("gif", "name") else "center")
        self.tree.grid(row=0, column=0, sticky="nsew")
        scroll = ttk.Scrollbar(middle, orient="vertical", command=self.tree.yview)
        scroll.grid(row=0, column=1, sticky="ns")
        self.tree.configure(yscrollcommand=scroll.set)
        self.tree.bind("<<TreeviewSelect>>", self.on_select)

        # preview + selected GIF settings
        side = ttk.Frame(middle, padding=(12, 0, 0, 0))
        side.grid(row=0, column=2, sticky="n")
        self.canvas = tk.Canvas(side, width=PREVIEW, height=PREVIEW, highlightthickness=1,
                                highlightbackground="#999")
        self.canvas.pack()
        self.draw_checkerboard()

        row = ttk.Frame(side)
        row.pack(fill="x", pady=(6, 0))
        self.play_btn = ttk.Button(row, text="Play", width=7, command=self.toggle_play)
        self.play_btn.pack(side="left")
        self.slider = ttk.Scale(row, from_=1, to=1, orient="horizontal", command=self.on_slider)
        self.slider.pack(side="left", fill="x", expand=True, padx=8)
        self.frame_label = ttk.Label(side, text="No GIF selected", foreground="#444")
        self.frame_label.pack(anchor="w", pady=(2, 8))

        box = ttk.LabelFrame(side, text="Selected GIF", padding=8)
        box.pack(fill="x")
        self.v_start, self.v_end, self.v_name = tk.StringVar(), tk.StringVar(), tk.StringVar()
        ttk.Label(box, text="Export frames from").grid(row=0, column=0, sticky="w")
        self.sp_start = ttk.Spinbox(box, from_=1, to=1, width=5, textvariable=self.v_start)
        self.sp_start.grid(row=0, column=1, padx=4)
        ttk.Label(box, text="to").grid(row=0, column=2)
        self.sp_end = ttk.Spinbox(box, from_=1, to=1, width=5, textvariable=self.v_end)
        self.sp_end.grid(row=0, column=3, padx=4)
        ttk.Button(box, text="All", width=4, command=self.select_all_frames).grid(row=0, column=4)
        ttk.Label(box, text="Output name").grid(row=1, column=0, sticky="w", pady=(8, 0))
        ttk.Entry(box, textvariable=self.v_name, width=26).grid(row=1, column=1, columnspan=4,
                                                                 sticky="ew", padx=4, pady=(8, 0))
        for var in (self.v_start, self.v_end, self.v_name):
            var.trace_add("write", lambda *_: self.apply_selected())

        # output options
        out = ttk.LabelFrame(root, text="Output", padding=8)
        out.grid(row=2, column=0, sticky="ew", padx=10, pady=(8, 0))
        out.columnconfigure(2, weight=1)
        self.v_where = tk.StringVar(value="same")
        self.v_folder = tk.StringVar()
        self.v_sub = tk.BooleanVar(value=True)
        self.v_bg = tk.BooleanVar(value=False)
        self.v_tol = tk.StringVar(value="10")
        self.v_open = tk.BooleanVar(value=True)

        ttk.Radiobutton(out, text="Next to each GIF", variable=self.v_where, value="same").grid(
            row=0, column=0, columnspan=2, sticky="w")
        ttk.Radiobutton(out, text="This folder:", variable=self.v_where, value="folder").grid(
            row=1, column=0, sticky="w")
        ttk.Entry(out, textvariable=self.v_folder).grid(row=1, column=1, columnspan=2, sticky="ew", padx=6)
        ttk.Button(out, text="Browse...", command=self.browse_output).grid(row=1, column=3)
        ttk.Checkbutton(out, text="Put the frames of each GIF in their own folder (named by Output name)",
                        variable=self.v_sub).grid(row=2, column=0, columnspan=4, sticky="w", pady=(6, 0))
        bgrow = ttk.Frame(out)
        bgrow.grid(row=3, column=0, columnspan=4, sticky="w", pady=(4, 0))
        ttk.Checkbutton(bgrow, text="Remove solid background colour (colour of the top-left pixel)",
                        variable=self.v_bg, command=self.refresh_preview).pack(side="left")
        ttk.Label(bgrow, text="  tolerance").pack(side="left")
        ttk.Spinbox(bgrow, from_=0, to=100, width=4, textvariable=self.v_tol,
                    command=self.refresh_preview).pack(side="left", padx=4)
        ttk.Checkbutton(out, text="Open the output folder when finished", variable=self.v_open).grid(
            row=4, column=0, columnspan=4, sticky="w", pady=(4, 0))

        # convert + progress + log
        bottom = ttk.Frame(root, padding=(10, 8))
        bottom.grid(row=3, column=0, sticky="ew")
        bottom.columnconfigure(1, weight=1)
        self.convert_btn = ttk.Button(bottom, text="Convert to PNG", command=self.convert)
        self.convert_btn.grid(row=0, column=0, padx=(0, 10))
        self.progress = ttk.Progressbar(bottom, mode="determinate")
        self.progress.grid(row=0, column=1, sticky="ew")
        self.log = tk.Text(bottom, height=6, state="disabled", background="#f6f6f6")
        self.log.grid(row=1, column=0, columnspan=2, sticky="ew", pady=(8, 0))

    def draw_checkerboard(self):
        size = 16
        for y in range(0, PREVIEW, size):
            for x in range(0, PREVIEW, size):
                color = "#d9d9d9" if (x // size + y // size) % 2 == 0 else "#f2f2f2"
                self.canvas.create_rectangle(x, y, x + size, y + size, fill=color, outline="", tags="bg")

    def write_log(self, text):
        self.log.configure(state="normal")
        self.log.insert("end", text + "\n")
        self.log.see("end")
        self.log.configure(state="disabled")

    # ---------------- adding / removing ----------------
    def add_files(self):
        paths = filedialog.askopenfilenames(title="Choose GIF files",
                                            filetypes=[("GIF images", "*.gif"), ("All files", "*.*")])
        self.add_paths(paths)

    def add_folder(self):
        folder = filedialog.askdirectory(title="Choose a folder that contains GIFs")
        if folder:
            self.add_paths([folder])

    def on_drop(self, event):
        self.add_paths(self.root.tk.splitlist(event.data))

    def add_paths(self, paths):
        gifs = []
        for p in paths:
            if os.path.isdir(p):
                gifs += [os.path.join(p, f) for f in sorted(os.listdir(p)) if f.lower().endswith(".gif")]
            elif p.lower().endswith(".gif"):
                gifs.append(p)
            else:
                self.write_log(f"Skipped (not a GIF): {os.path.basename(p)}")
        last = None
        for path in gifs:
            try:
                last = self.insert_item(GifItem(path))
            except Exception as error:
                self.write_log(f"Cannot read {os.path.basename(path)}: {error}")
        if last:
            self.tree.selection_set(last)
            self.tree.see(last)

    def insert_item(self, item):
        row = self.tree.insert("", "end")
        self.items[row] = item
        self.refresh_row(row)
        return row

    def refresh_row(self, row):
        item = self.items[row]
        self.tree.item(row, values=(os.path.basename(item.path), item.count,
                                    f"{item.size[0]}x{item.size[1]}",
                                    f"{item.start} - {item.end}", item.out_name))

    def duplicate(self):
        if not self.cur:
            return
        copy = GifItem(self.cur.path)
        copy.start, copy.end = self.cur.start, self.cur.end
        copy.out_name = clean_name(self.cur.out_name + "_2")
        copy._decoded = self.cur._decoded          # no need to decode again
        row = self.insert_item(copy)
        self.tree.selection_set(row)

    def remove(self):
        for row in self.tree.selection():
            self.tree.delete(row)
            del self.items[row]
        if not self.tree.selection():
            self.set_current(None)

    def clear(self):
        self.tree.delete(*self.tree.get_children())
        self.items.clear()
        self.set_current(None)

    # ---------------- selection / editing ----------------
    def selected_row(self):
        sel = self.tree.selection()
        return sel[0] if sel else None

    def on_select(self, _event=None):
        row = self.selected_row()
        self.set_current(self.items.get(row) if row else None)

    def set_current(self, item):
        self.stop_play()
        self.cur = item
        self.frame_index = 0
        self.loading_vars = True
        if item:
            self.sp_start.configure(to=item.count)
            self.sp_end.configure(to=item.count)
            self.v_start.set(str(item.start))
            self.v_end.set(str(item.end))
            self.v_name.set(item.out_name)
            self.slider.configure(from_=1, to=max(1, item.count))
            try:
                item.decoded()
            except Exception as error:
                self.write_log(f"Cannot preview {os.path.basename(item.path)}: {error}")
            self.frame_index = item.start - 1
        else:
            self.v_start.set("")
            self.v_end.set("")
            self.v_name.set("")
            self.canvas.delete("img")
            self.frame_label.configure(text="No GIF selected")
        self.loading_vars = False
        self.show_frame(self.frame_index)

    def apply_selected(self):
        if self.loading_vars or not self.cur:
            return
        item = self.cur
        try:
            start, end = int(self.v_start.get()), int(self.v_end.get())
            if 1 <= start <= end <= item.count:
                item.start, item.end = start, end
        except ValueError:
            pass
        item.out_name = clean_name(self.v_name.get()) if self.v_name.get().strip() else item.out_name
        for row, it in self.items.items():
            if it is item:
                self.refresh_row(row)
        self.show_frame(min(max(self.frame_index, 0), item.count - 1))

    def select_all_frames(self):
        if self.cur:
            self.v_start.set("1")
            self.v_end.set(str(self.cur.count))

    def browse_output(self):
        folder = filedialog.askdirectory(title="Choose the output folder")
        if folder:
            self.v_folder.set(folder)
            self.v_where.set("folder")

    # ---------------- preview ----------------
    def tolerance(self):
        try:
            return max(0, min(100, int(self.v_tol.get())))
        except ValueError:
            return 10

    def refresh_preview(self):
        if self.cur:
            self.show_frame(self.frame_index)

    def show_frame(self, index):
        item = self.cur
        if not item or item._decoded is None:
            return
        frames, _ = item._decoded
        index = max(0, min(index, len(frames) - 1))
        self.frame_index = index
        img = frames[index]
        if self.v_bg.get():
            img = remove_solid_background(img, self.tolerance())
        scale = min(4.0, PREVIEW / img.width, PREVIEW / img.height)
        shown = img.resize((max(1, int(img.width * scale)), max(1, int(img.height * scale))), Image.NEAREST)
        buffer = io.BytesIO()
        shown.save(buffer, format="PNG")
        self.photo = tk.PhotoImage(data=base64.b64encode(buffer.getvalue()))
        self.canvas.delete("img")
        self.canvas.create_image(PREVIEW // 2, PREVIEW // 2, image=self.photo, tags="img")

        exported = item.start - 1 <= index <= item.end - 1
        self.frame_label.configure(
            text=f"Frame {index + 1} / {item.count}   " + ("(will be exported)" if exported else "(not exported)"),
            foreground="#2a6b2a" if exported else "#a33")
        self.slider_busy = True
        self.slider.set(index + 1)
        self.slider_busy = False

    def on_slider(self, value):
        if self.slider_busy or not self.cur:
            return
        self.stop_play()
        self.show_frame(int(round(float(value))) - 1)

    def toggle_play(self):
        if self.playing:
            self.stop_play()
        elif self.cur and self.cur._decoded:
            self.playing = True
            self.play_btn.configure(text="Stop")
            if not self.cur.start - 1 <= self.frame_index <= self.cur.end - 1:
                self.frame_index = self.cur.start - 1
            self.tick()

    def stop_play(self):
        self.playing = False
        if self.play_job:
            self.root.after_cancel(self.play_job)
            self.play_job = None
        self.play_btn.configure(text="Play")

    def tick(self):
        item = self.cur
        if not self.playing or not item:
            return
        self.show_frame(self.frame_index)
        delay = item._decoded[1][self.frame_index]
        nxt = self.frame_index + 1
        self.frame_index = item.start - 1 if nxt > item.end - 1 else nxt      # loops over the chosen frames
        self.play_job = self.root.after(max(20, int(delay)), self.tick)

    # ---------------- converting ----------------
    def options(self):
        where = self.v_where.get() == "folder"
        return Options(out_root=self.v_folder.get().strip() if where else None,
                       subfolder=self.v_sub.get(), remove_bg=self.v_bg.get(), tolerance=self.tolerance())

    def convert(self):
        if self.busy:
            return
        items = [self.items[row] for row in self.tree.get_children()]
        if not items:
            messagebox.showinfo("Nothing to convert", "Add some GIFs first.")
            return
        opts = self.options()
        if self.v_where.get() == "folder" and not opts.out_root:
            messagebox.showinfo("Output folder", "Choose the output folder first (Browse...).")
            return

        # two list entries must not write the same files
        targets = {}
        for item in items:
            key = plan_output(item, opts)[0] if opts.subfolder else (plan_output(item, opts)[0], item.out_name)
            if key in targets:
                messagebox.showwarning("Same output name",
                                       f"'{item.out_name}' is used twice for the same folder.\n"
                                       "Give each entry its own Output name.")
                return
            targets[key] = item

        old = [f for item in items for f in old_frame_files(item, opts)]
        if old:
            if not messagebox.askyesno("Replace old frames?",
                                       f"{len(old)} PNG frame file(s) from an earlier conversion already exist "
                                       "in the output location.\nReplace them?"):
                return
            for path in old:
                try:
                    os.remove(path)
                except OSError:
                    pass

        total = sum(item.selected_count() for item in items)
        self.progress.configure(maximum=max(1, total), value=0)
        self.busy = True
        self.convert_btn.configure(state="disabled")
        self.write_log(f"Converting {len(items)} item(s), {total} frame(s)...")
        threading.Thread(target=self.worker, args=(items, opts), daemon=True).start()
        self.root.after(50, self.poll_messages)

    def worker(self, items, opts):
        last_folder = None
        for item in items:
            try:
                folder, count = export_item(item, opts, on_frame=lambda: self.messages.put(("step", None)))
                last_folder = folder
                self.messages.put(("log", f"OK  {os.path.basename(item.path)}  ->  {count} frame(s)  ->  {folder}"))
            except Exception as error:
                self.messages.put(("log", f"FAILED  {os.path.basename(item.path)}: {error}"))
        self.messages.put(("done", last_folder))

    def poll_messages(self):
        try:
            while True:
                kind, value = self.messages.get_nowait()
                if kind == "step":
                    self.progress.step(1)
                elif kind == "log":
                    self.write_log(value)
                elif kind == "done":
                    self.busy = False
                    self.convert_btn.configure(state="normal")
                    self.write_log("Finished.")
                    if value and self.v_open.get():
                        open_folder(value)
                    return
        except queue.Empty:
            pass
        self.root.after(50, self.poll_messages)


def main():
    if tk is None:
        print("Tkinter is not installed. Install the normal Python from python.org (it includes Tkinter).")
        sys.exit(1)
    root = TkinterDnD.Tk() if HAVE_DND else tk.Tk()
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
