"""Create motion-interpolated 19-column atlases from the original 10-column art.

Requires Pillow, NumPy and SciPy. Original keyframes remain unchanged.
Usage: python tools/build_smooth_atlases.py INPUT_CHARACTERS OUTPUT_CHARACTERS
The input and output directories each contain <NAME>/atlases/<group>.png.
"""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates, zoom

GROUPS = ("locomotion", "punch", "kick", "special", "air", "low",
          "reaction", "finish", "aircombo", "variants")
NAMES = ("AKARI", "SHION", "RAIZO")
TILE = 320


def luminance(rgba):
    small = Image.fromarray(rgba, "RGBA").resize((80, 80), Image.Resampling.BILINEAR)
    a = np.asarray(small, dtype=np.float32) / 255
    return (a[..., 0] * .299 + a[..., 1] * .587 + a[..., 2] * .114 + .35) * a[..., 3]


def sample(a, y, x):
    return map_coordinates(a, (y, x), order=1, mode="constant", cval=0, prefilter=False)


def flow_between(first, second):
    """Coarse-to-fine local optical flow, in pixel units."""
    flow = None
    for size in (20, 40, 80):
        scale = size / 80
        a, b = zoom(first, scale, order=1), zoom(second, scale, order=1)
        if flow is None:
            flow = np.zeros((2, size, size), dtype=np.float32)
        else:
            flow = np.stack([zoom(v, 2, order=1) * 2 for v in flow])
        y, x = np.mgrid[:size, :size].astype(np.float32)
        gy, gx = np.gradient(b)
        for _ in range(6):
            yy, xx = y + flow[0], x + flow[1]
            error = a - sample(b, yy, xx)
            dy, dx = sample(gy, yy, xx), sample(gx, yy, xx)
            smooth = lambda v: gaussian_filter(v, 1.4, mode="nearest")
            aa, bb, ab = smooth(dy * dy) + .0003, smooth(dx * dx) + .0003, smooth(dy * dx)
            ay, ax = smooth(dy * error), smooth(dx * error)
            det = np.maximum(aa * bb - ab * ab, 1e-8)
            delta = np.stack(((bb * ay - ab * ax) / det, (aa * ax - ab * ay) / det))
            flow += np.clip(delta, -2, 2)
            flow = np.stack([gaussian_filter(v, .65, mode="nearest") for v in flow])
        flow = np.clip(flow, -size * .22, size * .22)
    return flow


def midpoint(a, b):
    if np.array_equal(a, b):
        return a
    la, lb = luminance(a), luminance(b)
    fa, fb = flow_between(la, lb), flow_between(lb, la)
    y, x = np.mgrid[:TILE, :TILE].astype(np.float32)

    def warp(image, flow):
        fy, fx = (zoom(v, 4, order=1) * 4 for v in flow)
        rgba = image.astype(np.float32) / 255
        rgba[..., :3] *= rgba[..., 3:4]
        return np.stack([sample(rgba[..., c], y - .5 * fy, x - .5 * fx) for c in range(4)], axis=-1)

    wa, wb = warp(a, fa), warp(b, fb)
    # Avoid translucent double limbs where the two warped poses disagree.
    difference = np.max(np.abs(wa - wb), axis=-1, keepdims=True)
    weight = .5 * np.clip(1 - (difference - .08) / .32, 0, 1)
    out = wa * (1 - weight) + wb * weight
    alpha = out[..., 3:4]
    out[..., :3] /= np.maximum(alpha, 1e-5)
    out[alpha[..., 0] < .12] = 0
    return np.rint(np.clip(out, 0, 1) * 255).astype(np.uint8)


def build(source, destination):
    with Image.open(source) as image:
        if image.size != (TILE * 10, TILE * 4):
            raise ValueError(f"Expected a 10-column atlas, got {image.size}: {source}")
        pixels = np.asarray(image.convert("RGBA"))
    result = Image.new("RGBA", (TILE * 19, TILE * 4))
    cache = {}
    for row in range(4):
        frames = [pixels[row*TILE:(row+1)*TILE, col*TILE:(col+1)*TILE].copy() for col in range(10)]
        for col, frame in enumerate(frames):
            result.paste(Image.fromarray(frame, "RGBA"), (col * 2 * TILE, row * TILE))
            if col == 9:
                continue
            key = (frame.tobytes(), frames[col+1].tobytes())
            if key not in cache:
                cache[key] = midpoint(frame, frames[col+1])
            result.paste(Image.fromarray(cache[key], "RGBA"), ((col * 2 + 1) * TILE, row * TILE))
    destination.parent.mkdir(parents=True, exist_ok=True)
    result.save(destination, compress_level=6)


def build_throw(source_dir, destination):
    # Reuse the original uppercut and reaction poses for a throw and its
    # victim. These are approximations, with interpolated in-between frames.
    with Image.open(source_dir / "special.png") as image:
        special = image.convert("RGBA")
    with Image.open(source_dir / "reaction.png") as image:
        reaction = image.convert("RGBA")
    for image in (special, reaction):
        if image.size != (TILE * 10, TILE * 4):
            raise ValueError("Throw generation requires the original 10-column atlases")

    def crop(image, row, col):
        return image.crop((col * TILE, row * TILE, (col + 1) * TILE, (row + 1) * TILE))

    attacker = [(0, 0), (1, 0), (1, 2), (1, 4), (1, 5),
                (1, 6), (2, 5), (2, 7), (2, 8), (2, 9)]
    victim = [(0, 0), (0, 5), (1, 0), (1, 2), (1, 4),
              (1, 5), (1, 7), (1, 8), (1, 9), (2, 0)]
    atlas = Image.new("RGBA", (TILE * 10, TILE * 4))
    for target_row, (image, poses) in enumerate(
            ((special, attacker), (reaction, victim), (special, attacker), (reaction, victim))):
        for col, (row, source_col) in enumerate(poses):
            atlas.paste(crop(image, row, source_col), (col * TILE, target_row * TILE))
    with TemporaryDirectory() as temporary:
        source = Path(temporary) / "throws.png"
        atlas.save(source)
        build(source, destination)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--name", choices=NAMES)
    parser.add_argument("--group", choices=GROUPS + ("throws",))
    args = parser.parse_args()
    for name in ((args.name,) if args.name else NAMES):
        for group in ((args.group,) if args.group else GROUPS + ("throws",)):
            source_dir = args.source / name / "atlases"
            destination = args.destination / name / "atlases" / (group + ".png")
            if group == "throws":
                build_throw(source_dir, destination)
            else:
                build(source_dir / (group + ".png"), destination)
            print(name, group, flush=True)
