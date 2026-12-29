#!/usr/bin/env python3
"""Measure the projection, anchor and lighting of the original Astonia sprites.

Reads res/gx1.zip (the 1x base art) and writes tools/art/projection.json, which
warrior.py uses to set up its camera and lights. Plain Python 3 + Pillow + numpy.

    python tools/art/measure_projection.py [--gx1 res/gx1.zip] [--out tools/art/projection.json]

What it measures:
  * Floor tiles: the opaque diamond of a set of ground tiles. Width / height of
    the diamond gives the camera elevation (sin(elev) = height / width for an
    orthographic camera at 45 degrees azimuth), width / sqrt(2) gives pixels per
    tile edge, i.e. pixels per world unit if one tile is one unit.
  * The male warrior (sprite 85 + 1 = 86 -> PNG 186000..): canvas size, the
    standing figure's top, bottom and foot x in the 8 idle frames, which give
    the anchor (the PNG centre is drawn on the tile centre) and the figure's
    height in world units.
  * Light direction of the old art: mean brightness of the figure's left vs
    right half and top vs bottom half, averaged over the 8 idle facings.
"""

import argparse
import io
import json
import math
import os
import zipfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

# Plain floor tiles (40x19 PNGs): stone, sand and wood floors seen all over the game.
FLOOR_TILES = [17066, 17073, 20132, 20181, 20184, 20202, 20209, 20216, 20223, 20300]
# Male warrior with a one-handed weapon (server: sbase 85 + off 1), base PNG number.
WARRIOR_BASE = 100000 + 86 * 1000


def load(zf, nr):
    return np.array(Image.open(io.BytesIO(zf.read("%08d.png" % nr))).convert("RGBA"))


def measure_tiles(zf):
    widths, heights = [], []
    for nr in FLOOR_TILES:
        a = load(zf, nr)
        ys, xs = np.nonzero(a[..., 3] > 128)
        widths.append(xs.max() - xs.min() + 1)
        heights.append(ys.max() - ys.min() + 1)
    w = float(np.median(widths))
    h = float(np.median(heights))
    # The engine steps 20 px right and 10 px down per tile along a map axis
    # (src/game/sprite.c dirxadd/diryadd), so the true diamond is 40x20; PNGs
    # are 40x19 because neighbouring tiles share their edge row.
    return {"tile_png_width": w, "tile_png_height": h, "tile_step_px": [20, 10], "diamond_px": [40, 20]}


def measure_warrior(zf):
    tops, bots, footx, lr, tb = [], [], [], [], []
    a0 = load(zf, WARRIOR_BASE)
    for d in range(8):
        a = load(zf, WARRIOR_BASE + d)
        alpha = a[..., 3] > 128
        ys, xs = np.nonzero(alpha)
        tops.append(ys.min())
        bots.append(ys.max())
        _, bx = np.nonzero(alpha[ys.max() - 3 : ys.max() + 1])
        footx.append(bx.mean())
        lum = a[..., :3].astype(float).mean(-1)
        cx, cy = xs.mean(), ys.mean()
        col = np.arange(a.shape[1])[None, :]
        row = np.arange(a.shape[0])[:, None]
        left = lum[alpha & (col < cx)].mean()
        right = lum[alpha & (col >= cx)].mean()
        top = lum[alpha & (row < cy)].mean()
        bottom = lum[alpha & (row >= cy)].mean()
        lr.append((left - right) / (left + right))
        tb.append((top - bottom) / (top + bottom))
    return {
        "canvas_px": [int(a0.shape[1]), int(a0.shape[0])],
        "anchor_px": [a0.shape[1] // 2, a0.shape[0] // 2],
        "figure_top_px": float(np.median(tops)),
        "figure_bottom_px": float(np.median(bots)),
        "foot_x_px": round(float(np.mean(footx)), 2),
        "left_right_contrast": round(float(np.mean(lr)), 3),
        "top_bottom_contrast": round(float(np.mean(tb)), 3),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--gx1", default=os.path.join(REPO, "res", "gx1.zip"))
    ap.add_argument("--out", default=os.path.join(HERE, "projection.json"))
    args = ap.parse_args()

    zf = zipfile.ZipFile(args.gx1)
    tiles = measure_tiles(zf)
    war = measure_warrior(zf)

    dw, dh = tiles["diamond_px"]
    elevation = math.degrees(math.asin(dh / dw))  # 2:1 diamond -> 30 degrees
    px_per_unit = dw / math.sqrt(2.0)  # tile edge = 1 world unit
    # Vertical extents shrink by cos(elevation) under an orthographic camera.
    anchor_y = war["anchor_px"][1]
    # The soles sit about 2 px below the ground point in the old art (front foot).
    height_px = anchor_y - war["figure_top_px"]
    height_units = height_px / (px_per_unit * math.cos(math.radians(elevation)))

    # Light: the old art is brighter on the left and on top. Turn the contrasts
    # into a rough screen-space direction the light comes from.
    lr = war["left_right_contrast"]
    tb = war["top_bottom_contrast"]
    light_screen_angle = math.degrees(math.atan2(tb, -lr))  # 0 = from the right, 90 = from the top, 180 = from the left

    out = {
        "source": "res/gx1.zip, measured by tools/art/measure_projection.py",
        "camera": {
            "type": "orthographic",
            "elevation_deg": round(elevation, 3),
            "azimuth_note": "map axes run along screen diagonals: the camera looks along a world diagonal of the tile grid",
            "px_per_unit_1x": round(px_per_unit, 4),
            "unit": "one tile edge",
        },
        "sprite": {
            "canvas_px_1x": war["canvas_px"],
            "anchor_px_1x": war["anchor_px"],
            "anchor_note": "the client draws the PNG centre on the tile centre (sdl_image.c: xoff = -w/2 + crop)",
            "figure_top_px_1x": war["figure_top_px"],
            "figure_bottom_px_1x": war["figure_bottom_px"],
            "foot_x_px_1x": war["foot_x_px"],
            "figure_height_units": round(height_units, 3),
        },
        "light": {
            "left_right_contrast": lr,
            "top_bottom_contrast": tb,
            "screen_angle_deg": round(light_screen_angle, 1),
            "note": "positive left_right = left half brighter; positive top_bottom = top half brighter",
        },
        "tiles": tiles,
    }
    with open(args.out, "w", newline="\n") as f:
        json.dump(out, f, indent=2)
        f.write("\n")
    print(json.dumps(out, indent=2))


if __name__ == "__main__":
    main()
