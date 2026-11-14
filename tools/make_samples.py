"""
Makes the SAMPLE placeholder images (stick-figure fighters + a sample stage) in assets/_samples.
They are used only for moves that have no real PNGs yet.
Run:  python tools/make_samples.py
Frame counts differ per move/character on purpose - the game reads any number of frames.
"""
import math
import os

from PIL import Image, ImageDraw, ImageFont

W, H = 400, 300          # one canvas size for every frame; body centred, feet at the bottom
CX, GROUND = 200, 292

COUNTS = {
    "RYO":  dict(idle=4, walk=4, run=4, turn=4, jump=3, punch=3, hit_face=2, ko=4, win=2),
    "IORI": dict(idle=3, walk=6, run=5, turn=3, jump=4, punch=4, hit_face=3, ko=3, win=3),
}
COLORS = {"RYO": (235, 130, 30), "IORI": (150, 50, 170)}
SKIN, PANTS, BELT = (240, 200, 160), (40, 40, 60), (245, 245, 245)


def font(size):
    for name in ("DejaVuSans-Bold.ttf", "arial.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def draw_figure(d, color, cx=CX, lean=0, head=(0, 0), hand_f=None, hand_b=None,
                foot_f=None, foot_b=None, flash=None):
    hip = (cx, 210)
    shoulder = (cx + lean, 140)
    foot_f = foot_f or (cx + 22, GROUND)
    foot_b = foot_b or (cx - 22, GROUND)
    hand_f = hand_f or (cx + 30, 190)
    hand_b = hand_b or (cx - 25, 190)
    d.line([hip, foot_b], fill=PANTS, width=18)
    d.line([hip, foot_f], fill=PANTS, width=18)
    d.line([hip, shoulder], fill=color, width=50)
    d.line([(cx - 22 + lean // 2, 205), (cx + 22 + lean // 2, 205)], fill=BELT, width=7)
    d.line([shoulder, hand_b], fill=SKIN, width=13)
    hc = (shoulder[0] + head[0], 105 + head[1])
    d.ellipse([hc[0] - 24, hc[1] - 24, hc[0] + 24, hc[1] + 24], fill=SKIN, outline=(0, 0, 0))
    d.line([(hc[0] - 24, hc[1] - 8), (hc[0] + 24, hc[1] - 8)], fill=(200, 30, 30), width=6)
    d.ellipse([hc[0] + 6, hc[1] - 4, hc[0] + 12, hc[1] + 2], fill=(0, 0, 0))
    d.line([shoulder, hand_f], fill=SKIN, width=13)
    d.ellipse([hand_f[0] - 9, hand_f[1] - 9, hand_f[0] + 9, hand_f[1] + 9], fill=SKIN)
    if flash == "face":
        d.ellipse([hc[0] - 38, hc[1] - 38, hc[0] + 38, hc[1] + 38], outline=(255, 40, 40), width=6)


def frame_image(char, move, i, n):
    color = COLORS[char]
    t = i / (n - 1) if n > 1 else 0.0
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    if move == "idle":
        bob = round(4 * math.sin(2 * math.pi * i / n))
        draw_figure(d, color, head=(0, bob), hand_f=(CX + 40, 150 + bob), hand_b=(CX + 18, 165 + bob))
    elif move == "walk":
        p = 2 * math.pi * i / n
        draw_figure(d, color,
                    foot_f=(CX + 30 * math.sin(p), GROUND - 10 * max(0, math.cos(p))),
                    foot_b=(CX - 30 * math.sin(p), GROUND - 10 * max(0, -math.cos(p))),
                    hand_f=(CX + 35, 170), hand_b=(CX - 30, 175))
    elif move == "run":
        p = 2 * math.pi * i / n
        draw_figure(d, color, lean=26,
                    foot_f=(CX + 55 * math.sin(p), GROUND - 30 * max(0, math.cos(p))),
                    foot_b=(CX - 55 * math.sin(p), GROUND - 30 * max(0, -math.cos(p))),
                    hand_f=(CX + 30 + 40 * math.sin(p), 175), hand_b=(CX - 20 - 40 * math.sin(p), 175),
                    head=(10, 4))
    elif move == "turn":
        layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        draw_figure(ImageDraw.Draw(layer), color, hand_f=(CX + 45, 160), hand_b=(CX + 15, 170))
        s = math.cos(math.pi * t)                       # 1 (facing right) -> -1 (facing left)
        width = max(10, int(W * abs(s)))
        squeezed = layer.resize((width, H), Image.BILINEAR)
        if s < 0:
            squeezed = squeezed.transpose(Image.FLIP_LEFT_RIGHT)
        img.alpha_composite(squeezed, ((W - width) // 2, 0))
    elif move == "jump":
        up = 45 * math.sin(math.pi * t) if n > 1 else 30
        draw_figure(d, color, foot_f=(CX + 30, GROUND - 35 - up), foot_b=(CX - 20, GROUND - 25 - up),
                    hand_f=(CX + 38, 120), hand_b=(CX - 30, 125))
    elif move == "punch":
        e = math.sin(math.pi * (i + 0.5) / n)           # wind up, hit, pull back
        draw_figure(d, color, lean=int(14 * e), hand_f=(CX + 20 + 130 * e, 150 - 4 * e),
                    hand_b=(CX - 15, 165), foot_f=(CX + 35, GROUND), foot_b=(CX - 35, GROUND))
    elif move == "hit_face":
        draw_figure(d, color, lean=-8 - 5 * i, head=(-14 - 6 * i, -4), flash="face",
                    hand_f=(CX + 10, 175), hand_b=(CX - 40, 170))
    elif move == "ko":
        layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        draw_figure(ImageDraw.Draw(layer), color, cx=CX + 20, hand_f=(CX + 50, 170), hand_b=(CX - 5, 175))
        img = layer.rotate(90 * (t if n > 1 else 1), center=(CX + 20, GROUND), resample=Image.BICUBIC)
        d = ImageDraw.Draw(img)
    elif move == "win":
        hop = 10 * (i % 2)
        draw_figure(d, color, head=(0, -hop), hand_f=(CX + 45, 70 - hop), hand_b=(CX - 45, 70 - hop),
                    foot_f=(CX + 25, GROUND - hop), foot_b=(CX - 25, GROUND - hop))

    f = font(18)
    d.text((10, 8), f"SAMPLE {char}", fill=(255, 255, 255, 255), font=f, stroke_width=2, stroke_fill=(0, 0, 0, 255))
    d.text((10, 30), f"{move}  {i + 1}/{n}", fill=(255, 235, 0, 255), font=f, stroke_width=2, stroke_fill=(0, 0, 0, 255))
    return img


def make_stage(path):
    img = Image.new("RGB", (1280, 720))
    d = ImageDraw.Draw(img)
    for y in range(720):
        k = y / 720
        d.line([(0, y), (1280, y)], fill=(int(40 + 170 * k), int(50 + 80 * k), int(100 - 30 * k)))
    d.polygon([(0, 560), (200, 380), (380, 520), (620, 330), (860, 500), (1060, 400), (1280, 540), (1280, 650), (0, 650)],
              fill=(40, 40, 70))
    d.rectangle([0, 650, 1280, 720], fill=(95, 70, 50))
    for x in range(0, 1280, 80):
        d.line([(x, 650), (x - 30, 720)], fill=(70, 50, 35), width=3)
    d.text((40, 20), "SAMPLE STAGE - put your real backgrounds (e.g. london.gif) in assets/backgrounds",
           fill=(255, 255, 255), font=font(26))
    img.save(path)


for char, moves in COUNTS.items():
    for move, n in moves.items():
        out = os.path.join("assets", "_samples", char, move)
        os.makedirs(out, exist_ok=True)
        for i in range(n):
            frame_image(char, move, i, n).save(os.path.join(out, f"{i + 1}.png"))
os.makedirs(os.path.join("assets", "_samples", "backgrounds"), exist_ok=True)
make_stage(os.path.join("assets", "_samples", "backgrounds", "sample_stage.png"))
print("samples done")
