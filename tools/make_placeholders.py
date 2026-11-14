#!/usr/bin/env python3
"""
Creates PLACEHOLDER art and sounds so every new feature runs before you have real files:

  assets/characters/RYO/<move>/N.png, assets/characters/IORI/<move>/N.png   (the NEW moves only)
  assets/characters/_TEMPLATE/<every move>/N.png     (copy this folder to start a new character)
  assets/sounds/*.wav                                 (effects + a short music loop)
  assets/backgrounds/parallax_sample/*.png            (a 4-layer parallax stage)

Run from the project folder:   python tools/make_placeholders.py
It never overwrites a file that already exists, so your real art is safe.
Needs:  pip install pillow
"""
import math, os, random, struct, sys, wave
from PIL import Image, ImageDraw, ImageFont

ROOT = sys.argv[1] if len(sys.argv) > 1 else "."
NEW_MOVES = ["crouch", "block", "kick", "uppercut", "special", "fireball"]
ALL_MOVES = ["idle", "walk", "run", "crouch", "block", "jump", "punch", "kick", "uppercut",
             "special", "fireball", "hit_face", "ko", "win"]

def save(img, path):
    full = os.path.join(ROOT, path)
    if os.path.exists(full):
        return
    os.makedirs(os.path.dirname(full), exist_ok=True)
    img.save(full)

# ----------------------------------------------------------------- fighters (stick figures)
W, H, GX, GY = 150, 130, 62, 122          # canvas, feet position (leaves empty padding on purpose)
OUTFITS = {
    "RYO":      dict(top=(235, 120, 20), legs=(235, 120, 20), skin=(240, 200, 150), hair=(235, 200, 90), belt=(30, 30, 30)),
    "IORI":     dict(top=(45, 45, 55),   legs=(175, 30, 40),  skin=(240, 205, 190), hair=(190, 40, 50),  belt=(230, 230, 230)),
    "_TEMPLATE":dict(top=(150, 150, 165),legs=(110, 110, 130),skin=(220, 220, 225), hair=(90, 90, 100),  belt=(60, 60, 70)),
}
try:
    FONT = ImageFont.load_default(size=9)
except TypeError:
    FONT = ImageFont.load_default()

STAND = dict(head=(2, -92), neck=(0, -80), hip=(0, -46), hand1=(16, -62), hand2=(24, -76),
             foot1=(-15, 0), foot2=(15, 0))

def pose(**kw):
    p = dict(STAND); p.update(kw); return p

def moves():
    """name -> list of poses (the frames of the move)"""
    m = {}
    m["idle"] = [pose(), pose(head=(2, -91), hand2=(24, -75)), pose(head=(2, -90), neck=(0, -78), hand2=(24, -73)), pose(head=(2, -91))]
    m["walk"] = [pose(foot1=(-22, 0), foot2=(20, 0)), pose(foot1=(-8, 0), foot2=(8, 0)),
                 pose(foot1=(20, 0), foot2=(-22, 0)), pose(foot1=(8, 0), foot2=(-8, 0))]
    lean = dict(head=(22, -80), neck=(14, -70), hip=(0, -44), hand1=(30, -52), hand2=(-12, -58))
    m["run"] = [pose(**lean, foot1=(-26, -6), foot2=(24, 0)), pose(**lean, foot1=(-6, 0), foot2=(10, -14)),
                pose(**lean, foot1=(22, 0), foot2=(-24, -6)), pose(**lean, foot1=(10, -14), foot2=(-6, 0))]
    m["crouch"] = [pose(head=(4, -84), neck=(2, -72), hip=(-2, -38), foot1=(-18, 0), foot2=(18, 0), hand1=(18, -54), hand2=(26, -62)),
                   pose(head=(6, -68), neck=(4, -58), hip=(-4, -30), foot1=(-22, 0), foot2=(22, 0), hand1=(20, -42), hand2=(28, -50)),
                   pose(head=(8, -56), neck=(6, -48), hip=(-6, -24), foot1=(-26, 0), foot2=(26, 0), hand1=(22, -34), hand2=(30, -42))]
    m["block"] = [pose(hand1=(20, -72), hand2=(24, -86)),
                  pose(hand1=(26, -76), hand2=(26, -90), head=(0, -92)),
                  pose(hand1=(28, -78), hand2=(28, -92), head=(-2, -92), neck=(-2, -80))]
    m["jump"] = [pose(head=(2, -80), neck=(0, -68), hip=(0, -36), foot1=(-16, 0), foot2=(16, 0), hand1=(14, -48), hand2=(22, -60)),
                 pose(head=(2, -100), neck=(0, -86), hip=(0, -50), foot1=(-8, 0), foot2=(8, 0), hand1=(14, -92), hand2=(22, -100)),
                 pose(head=(2, -82), neck=(0, -70), hip=(0, -46), foot1=(-18, -14), foot2=(18, -22), hand1=(18, -60), hand2=(24, -70)),
                 pose(head=(2, -98), neck=(0, -84), hip=(0, -48), foot1=(-10, 0), foot2=(10, 0), hand1=(14, -88), hand2=(22, -96))]
    m["punch"] = [pose(hand2=(10, -70), hand1=(14, -64)), pose(hand2=(40, -74), hand1=(8, -66), head=(6, -92)),
                  pose(hand2=(58, -75), hand1=(8, -66), head=(8, -92)), pose(hand2=(34, -74))]
    m["kick"] = [pose(hand1=(12, -66), hand2=(20, -78), foot2=(18, -10)),
                 pose(hand1=(12, -66), hand2=(20, -78), foot2=(40, -30), head=(-2, -92)),
                 pose(hand1=(10, -68), hand2=(18, -80), foot2=(62, -42), head=(-6, -92), neck=(-4, -80)),
                 pose(hand1=(12, -66), hand2=(20, -78), foot2=(30, -14))]
    m["uppercut"] = [pose(hand2=(10, -40), head=(0, -80), neck=(-2, -68), hip=(-4, -36), foot1=(-18, 0), foot2=(18, 0)),
                     pose(hand2=(24, -86), head=(2, -92)),
                     pose(hand2=(26, -112), head=(4, -92), foot1=(-12, -4), foot2=(12, -8)),
                     pose(hand2=(22, -108), head=(4, -94), foot1=(-10, -2), foot2=(10, -2))]
    m["special"] = [pose(hand1=(6, -64), hand2=(10, -70), head=(-2, -92)),
                    pose(hand1=(-2, -66), hand2=(2, -72), head=(-4, -92), neck=(-4, -80)),
                    pose(hand1=(46, -70), hand2=(50, -76), head=(6, -92), neck=(4, -80)),
                    pose(hand1=(52, -70), hand2=(56, -76), head=(6, -92), neck=(4, -80))]
    m["hit_face"] = [pose(head=(-8, -92), neck=(-6, -80), hand1=(2, -66), hand2=(8, -80)),
                     pose(head=(-14, -88), neck=(-10, -78), hip=(2, -46), hand1=(0, -60), hand2=(6, -76))]
    m["ko"] = [pose(head=(-14, -84), neck=(-8, -74), hip=(4, -44), hand1=(-4, -62), hand2=(2, -78), foot1=(-8, -4), foot2=(18, 0)),
               pose(head=(-30, -62), neck=(-20, -58), hip=(2, -30), hand1=(-14, -44), hand2=(-26, -40), foot1=(12, -10), foot2=(30, -4)),
               pose(head=(-52, -16), neck=(-38, -14), hip=(-10, -12), hand1=(-30, -8), hand2=(-48, -6), foot1=(22, -4), foot2=(40, 0))]
    m["win"] = [pose(hand2=(14, -100), hand1=(16, -62)), pose(hand2=(18, -112), hand1=(16, -62), head=(2, -94))]
    return m

MOVES = moves()

def draw_figure(d, p, outfit, label):
    ox, oy = GX, GY
    P = lambda k: (ox + p[k][0], oy + p[k][1])
    skin, top, legs, belt = outfit["skin"], outfit["top"], outfit["legs"], outfit["belt"]
    line = lambda a, b, w, c: d.line([a, b], fill=c, width=w)
    line(P("hip"), P("foot1"), 11, legs)                     # legs
    line(P("hip"), P("foot2"), 11, legs)
    for k in ("foot1", "foot2"):                             # feet
        x, y = P(k); d.rectangle([x - 6, y - 4, x + 9, y], fill=(30, 30, 30))
    line(P("neck"), P("hip"), 18, top)                       # torso
    hx, hy = P("hip"); d.rectangle([hx - 9, hy - 3, hx + 9, hy + 2], fill=belt)
    line(P("neck"), P("hand1"), 8, skin)                     # arms
    line(P("neck"), P("hand2"), 8, skin)
    for k in ("hand1", "hand2"):
        x, y = P(k); d.ellipse([x - 5, y - 5, x + 5, y + 5], fill=skin)
    x, y = P("head")                                         # head + hair
    d.ellipse([x - 12, y - 12, x + 12, y + 12], fill=skin)
    d.pieslice([x - 13, y - 14, x + 13, y + 8], 180, 360, fill=outfit["hair"])
    d.ellipse([x + 3, y - 3, x + 7, y + 1], fill=(20, 20, 20))
    nx, ny = P("neck"); d.text((nx - 8, (ny + hy) // 2 - 6), label, fill=(255, 255, 255), font=FONT)

def make_move_frames(character, move):
    outfit = OUTFITS[character]
    for i, p in enumerate(MOVES[move], start=1):
        img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        draw_figure(ImageDraw.Draw(img), p, outfit, f"{move[:5]}{i}")
        save(img, f"assets/characters/{character}/{move}/{i}.png")

def make_fireball(character):
    for i, (r, glow) in enumerate([(22, 30), (26, 33), (20, 34)], start=1):
        img = Image.new("RGBA", (72, 72), (0, 0, 0, 0))
        d = ImageDraw.Draw(img); c = 36
        for rad, col in [(glow, (255, 120, 20, 90)), (r, (255, 170, 30, 255)), (r - 8, (255, 230, 120, 255)), (r - 15, (255, 255, 230, 255))]:
            d.ellipse([c - rad, c - rad, c + rad, c + rad], fill=col)
        d.polygon([(c - glow, c), (c - glow - 14 - i * 3, c - 5), (c - glow - 8, c), (c - glow - 14 - i * 3, c + 5)], fill=(255, 140, 30, 200))
        save(img, f"assets/characters/{character}/fireball/{i}.png")

for ch in ("RYO", "IORI"):
    for mv in NEW_MOVES:
        if mv == "fireball": make_fireball(ch)
        else: make_move_frames(ch, mv)
for mv in ALL_MOVES:
    if mv == "fireball": make_fireball("_TEMPLATE")
    else: make_move_frames("_TEMPLATE", mv)

# ----------------------------------------------------------------- sounds
SR = 22050
def write_wav(name, samples):
    full = os.path.join(ROOT, "assets", "sounds", name + ".wav")
    if os.path.exists(full): return
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with wave.open(full, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s)) * 30000)) for s in samples))

def tone(freq, dur, vol=0.6, kind="sine", decay=4.0, sweep=0.0):
    n, out, ph = int(SR * dur), [], 0.0
    for i in range(n):
        t = i / SR
        f = freq + sweep * t
        ph += 2 * math.pi * f / SR
        s = math.sin(ph) if kind == "sine" else (1.0 if math.sin(ph) >= 0 else -1.0)
        out.append(s * vol * math.exp(-decay * t / dur))
    return out

def noise(dur, vol=0.5, decay=5.0, lowpass=0.3, rise=0.0):
    n, out, y = int(SR * dur), [], 0.0
    for i in range(n):
        a = min(1.0, lowpass + rise * i / n)
        y += a * (random.uniform(-1, 1) - y)
        out.append(y * vol * math.exp(-decay * i / n))
    return out

def mix(*parts):
    n = max(len(p) for p in parts)
    return [sum(p[i] for p in parts if i < len(p)) for i in range(n)]

def seq(*parts):
    out = []
    for p in parts: out += p
    return out

random.seed(7)
write_wav("punch", noise(0.14, 0.7, 6, 0.15, 0.6))
write_wav("kick", mix(noise(0.2, 0.7, 5, 0.1, 0.5), tone(110, 0.2, 0.3, decay=6)))
write_wav("uppercut", mix(noise(0.32, 0.6, 3.5, 0.1, 0.8), tone(220, 0.32, 0.35, decay=2, sweep=600)))
write_wav("jump", tone(300, 0.16, 0.5, decay=3, sweep=900))
write_wav("fireball", mix(noise(0.5, 0.5, 2.5, 0.06, 0.2), tone(140, 0.5, 0.4, decay=2.5, sweep=-60)))
write_wav("hit", mix(tone(95, 0.16, 0.9, decay=7), noise(0.1, 0.8, 9, 0.5)))
write_wav("block", mix(tone(1400, 0.09, 0.5, kind="square", decay=9), noise(0.05, 0.5, 8, 0.9)))
write_wav("ko", mix(tone(260, 0.7, 0.55, decay=3, sweep=-300), noise(0.4, 0.5, 5, 0.2)))
write_wav("fight", seq(tone(392, 0.22, 0.6, kind="square", decay=1.5), tone(523, 0.38, 0.6, kind="square", decay=2.0)))
write_wav("win", seq(tone(523, 0.14, 0.5, decay=1.5), tone(659, 0.14, 0.5, decay=1.5), tone(784, 0.14, 0.5, decay=1.5), tone(1046, 0.4, 0.5, decay=2.5)))
write_wav("menu_move", tone(660, 0.05, 0.4, kind="square", decay=3))
write_wav("menu_select", seq(tone(660, 0.06, 0.4, kind="square", decay=2), tone(990, 0.1, 0.4, kind="square", decay=3)))
# a short chiptune loop as placeholder music (replace with music.ogg / music.mp3 any time)
notes = [220, 262, 330, 262, 196, 247, 294, 247, 175, 220, 262, 220, 196, 247, 294, 330]
bass = [seq(tone(f / 2, 0.19, 0.28, kind="square", decay=1.2), [0.0] * int(SR * 0.01)) for f in notes]
arp = [seq(tone(f * 2, 0.095, 0.12, kind="square", decay=1.5), tone(f * 3, 0.095, 0.1, kind="square", decay=1.5)) for f in notes]
write_wav("music", [x for a, b in zip(bass, arp) for x in mix(a, b)] * 2)

readme = """Sound files (any of .wav .ogg .flac .mp3). A missing file is simply silent.

  punch  kick  uppercut  jump  fireball      played when the move starts
  hit  block  ko                              played when a hit lands / is blocked / knocks out
  fight  win                                  round start, round won
  menu_move  menu_select                      menu sounds
  music                                       background music, loops forever

The files here are generated PLACEHOLDERS - replace them with your own, keeping the same names.
M mutes everything in the game. Volumes: MASTER_VOLUME and MUSIC_VOLUME in src/Config.h.
"""
rp = os.path.join(ROOT, "assets", "sounds", "README.txt")
if not os.path.exists(rp):
    open(rp, "w").write(readme)

# ----------------------------------------------------------------- parallax stage (4 layers, 1600x360)
LW, LH = 1600, 360
def layer_path(n): return f"assets/backgrounds/parallax_sample/{n}.png"
lab = ImageFont.load_default(size=16) if hasattr(ImageFont, "load_default") else ImageFont.load_default()

sky = Image.new("RGBA", (LW, LH), (0, 0, 0, 255)); d = ImageDraw.Draw(sky)
for y in range(LH):
    t = y / LH
    d.line([(0, y), (LW, y)], fill=(int(40 + 190 * t), int(40 + 100 * t), int(110 + 40 * t), 255))
d.ellipse([1050, 90, 1150, 190], fill=(255, 230, 150, 255))
random.seed(3)
for _ in range(14):
    x, y = random.randint(0, LW), random.randint(20, 140)
    for dx, r in [(-26, 18), (0, 26), (28, 20)]:
        d.ellipse([x + dx - r, y - r // 2, x + dx + r, y + r // 2], fill=(255, 255, 255, 140))
d.text((20, 10), "LAYER 1 - SKY (slowest)", fill=(255, 255, 255, 255), font=lab)
save(sky, layer_path("1_sky"))

far = Image.new("RGBA", (LW, LH), (0, 0, 0, 0)); d = ImageDraw.Draw(far)
pts = [(0, 330)]; x = 0
random.seed(5)
while x < LW:
    x += random.randint(70, 150); pts.append((x, random.randint(150, 250)))
pts += [(LW, 330)]
d.polygon(pts, fill=(78, 84, 140, 255))
d.text((20, 120), "LAYER 2 - FAR MOUNTAINS", fill=(255, 255, 255, 255), font=lab)
save(far, layer_path("2_far"))

mid = Image.new("RGBA", (LW, LH), (0, 0, 0, 0)); d = ImageDraw.Draw(mid)
random.seed(8)
for x in range(0, LW, 90):
    h = random.randint(70, 150); w = random.randint(50, 80)
    d.rectangle([x, 330 - h, x + w, 330], fill=(48, 70, 78, 255))
    for wy in range(330 - h + 10, 320, 22):
        d.rectangle([x + 10, wy, x + 18, wy + 10], fill=(240, 210, 120, 255))
        d.rectangle([x + w - 20, wy, x + w - 12, wy + 10], fill=(240, 210, 120, 255))
d.text((20, 200), "LAYER 3 - MID BUILDINGS", fill=(255, 255, 255, 255), font=lab)
save(mid, layer_path("3_mid"))

ground = Image.new("RGBA", (LW, LH), (0, 0, 0, 0)); d = ImageDraw.Draw(ground)
d.rectangle([0, 325, LW, LH], fill=(96, 92, 100, 255))                       # floor top edge at y=325 -> 650 on screen
d.rectangle([0, 325, LW, 331], fill=(150, 146, 156, 255))
for x in range(0, LW, 100):
    d.line([(x, 331), (x - 20, LH)], fill=(70, 66, 74, 255), width=3)
for x in range(150, LW, 400):                                                 # lamp posts
    d.rectangle([x, 150, x + 8, 325], fill=(30, 30, 36, 255))
    d.ellipse([x - 10, 130, x + 18, 158], fill=(255, 235, 150, 255))
d.text((20, 290), "LAYER 4 - FRONT (moves with the fighters)", fill=(255, 255, 255, 255), font=lab)
save(ground, layer_path("4_ground"))

print("placeholders ready in", os.path.abspath(ROOT))
