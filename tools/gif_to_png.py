"""
Takes the frames out of GIF files and saves them as PNG images.

    pip install pillow

ONE GIF  ->  one folder:
    python tools/gif_to_png.py idle.gif assets/characters/RYO/idle

A FOLDER FULL OF GIFs  ->  one sub-folder per GIF (named like the GIF):
    python tools/gif_to_png.py my_gifs/RYO assets/characters/RYO
    (idle.gif becomes assets/characters/RYO/idle/001.png, 002.png ...)

ONLY SOME FRAMES of a big GIF (numbers start at 1, same as ezgif.com):
    python tools/gif_to_png.py attacks.gif assets/characters/RYO/punch --frames 1-5
    --frames can be  1-5   or  1,2,3,7   or  5-9,12   or  9-5 (backwards)

The game reads any number of frames and sorts them by number, so 3 frames or 30 is fine.
Transparent GIFs stay transparent. A GIF with a solid-colour background keeps that colour.
"""
import os
import sys

from PIL import Image, ImageSequence


def parse_frames(text, count):
    out = []
    for token in text.replace(" ", "").split(","):
        if "-" in token:
            a, b = (int(x) for x in token.split("-"))
            out += list(range(a, b + 1)) if a <= b else list(range(a, b - 1, -1))
        else:
            out.append(int(token))
    return [n for n in out if 1 <= n <= count]


def extract(gif_path, out_dir, frames_spec=None):
    with Image.open(gif_path) as im:
        frames = [f.convert("RGBA") for f in ImageSequence.Iterator(im)]
    numbers = parse_frames(frames_spec, len(frames)) if frames_spec else list(range(1, len(frames) + 1))
    os.makedirs(out_dir, exist_ok=True)
    for k, n in enumerate(numbers, start=1):
        frames[n - 1].save(os.path.join(out_dir, f"{k:03d}.png"))
    size = frames[0].size
    print(f"{os.path.basename(gif_path)}: {len(numbers)} of {len(frames)} frames, {size[0]}x{size[1]}  ->  {out_dir}")


def main():
    args = sys.argv[1:]
    frames_spec = None
    if "--frames" in args:
        i = args.index("--frames")
        frames_spec = args[i + 1]
        del args[i:i + 2]
    if len(args) != 2:
        print(__doc__)
        sys.exit(1)
    src, dst = args

    if os.path.isdir(src):
        gifs = sorted(f for f in os.listdir(src) if f.lower().endswith(".gif"))
        if not gifs:
            print("No .gif files found in", src)
            sys.exit(1)
        for g in gifs:
            extract(os.path.join(src, g), os.path.join(dst, os.path.splitext(g)[0]), frames_spec)
    else:
        extract(src, dst, frames_spec)


main()
