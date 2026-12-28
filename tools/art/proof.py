#!/usr/bin/env python3
"""Render proof pictures of the 3D warrior over real ground tiles, without the game.

    python tools/art/proof.py [--variants] [--elevation 30] [--zoom 1] [--light -60 50] [--key 0.75] [--amb 0.45] [--ss 3]

Builds tools/art/proof.c (with MSYS2 clang64, like the client) and draws the
model through the client's own model code (src/game/model3d.c +
src/sdl/sdl_model.c, SDL software renderer) onto a background made here from
res/gx1.zip: rows of floor tiles, with the original warrior sprites in the
"old" rows for comparison. Output: tools/art/out/proof*.png (2x nearest
upscale of the 1x picture, as at 1280x720 the client runs at 1x).

Rows: old idle (8 sprite directions), new idle at the same 8 facings, new at
16 facings (free 360 degree facing), old walk, new walk, old attack, new
attack, new die. Pillow is needed (pip install pillow).
"""

import argparse
import io
import os
import subprocess
import sys
import zipfile

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(HERE, "out")
MSYS_BASH = r"C:\msys64\usr\bin\bash.exe"
FLOOR = [20216, 20223, 20230, 20237]  # dark cobblestone variants
OLD_BASE = 100000 + 86 * 1000  # male warrior with a one-handed weapon
STEP = 40  # px between characters in a row (one tile along a screen-horizontal map diagonal)
ROW_H = 72
LEFT = 70


def msys_path(p):
    p = os.path.abspath(p).replace("\\", "/")
    return "/" + p[0].lower() + p[2:]


def run_msys(cmd):
    env = dict(os.environ, MSYSTEM="CLANG64", CHERE_INVOKING="1")
    return subprocess.run([MSYS_BASH, "-l", "-c", cmd], env=env, capture_output=True, text=True)


def build_tool():
    exe = os.path.join(OUT, "proof.exe")
    srcs = [os.path.join(HERE, "proof.c"), os.path.join(REPO, "src", "game", "model3d.c"), os.path.join(REPO, "src", "sdl", "sdl_model.c")]
    if os.path.exists(exe) and all(os.path.getmtime(exe) > os.path.getmtime(s) for s in srcs):
        return exe
    cmd = "clang -O2 -Wall -Wextra -I%s -I%s %s -o %s $(pkg-config --cflags --libs sdl3) -lm" % (
        msys_path(os.path.join(REPO, "src")),
        msys_path(os.path.join(REPO, "include")),
        " ".join(msys_path(s) for s in srcs),
        msys_path(exe),
    )
    r = run_msys(cmd)
    if r.returncode:
        sys.exit("building proof.exe failed:\n" + r.stdout + r.stderr)
    return exe


def sprite(zf, nr):
    return Image.open(io.BytesIO(zf.read("%08d.png" % nr))).convert("RGBA")


def ground_row(img, zf, y, n):
    """Floor tiles behind a row of n characters whose ground points are at y."""
    k = 0
    for row in (-3, -2, -1, 0, 1, 2, 3):
        cy = y + row * 10
        x0 = LEFT - STEP + (20 if row % 2 else 0)
        for i in range(n + 3):
            t = sprite(zf, FLOOR[(i + row * 3 + k) % len(FLOOR)])
            img.alpha_composite(t, (x0 + i * STEP - 20, cy - 9))
        k += 1


def compose(zf, label_rows):
    """Background with ground rows and old sprites; returns (image, placements)."""
    n_cols = 16
    w = LEFT + n_cols * STEP + 30
    h = len(label_rows) * ROW_H + 20
    img = Image.new("RGBA", (w, h), (20, 20, 24, 255))
    draw = ImageDraw.Draw(img)
    placements = []
    for r, (label, items) in enumerate(label_rows):
        y = 16 + r * ROW_H + 55  # ground point of this row
        ground_row(img, zf, y, len(items))
        draw.text((4, y - 30), label, fill=(230, 230, 230, 255))
        for i, it in enumerate(items):
            cx = LEFT + i * STEP
            if it[0] == "old":
                img.alpha_composite(sprite(zf, OLD_BASE + it[1]), (cx - 60, y - 120))
            else:
                _, facing, action, phase, mask = it
                placements.append("%d %d %.2f %s %.4f %d" % (cx, y, facing, action, phase, mask))
    return img, placements


def rows():
    def facing(z):  # old zdir 0..7 -> facing degrees
        return -45.0 * (z + 1)

    return [
        ("old", [("old", z) for z in range(8)]),
        ("new", [("new", facing(z), "idle", 0.0, 7) for z in range(8)]),
        ("360", [("new", -90.0 + 22.5 * i, "idle", 0.0, 7) for i in range(16)]),
        ("old walk", [("old", 8 + 0 * 8 + k) for k in range(8)]),
        ("new walk", [("new", -45.0, "walk", k / 8.0, 7) for k in range(8)]),
        ("old atk", [("old", 136 + k) for k in range(8)]),
        ("new atk", [("new", -45.0, "attack1", k / 7.0, 7) for k in range(8)]),
        ("new slash", [("new", -45.0, "attack2", k / 7.0, 7) for k in range(8)]),
        ("new cast", [("new", -45.0, "cast", k / 7.0, 7) for k in range(8)]),
        ("new die", [("new", -45.0, "die", k / 7.0, 7) for k in range(8)]),
    ]


def render(exe, zf, name, view, ss):
    img, placements = compose(zf, rows())
    os.makedirs(OUT, exist_ok=True)
    bg = os.path.join(OUT, name + "_bg.bmp")
    pl = os.path.join(OUT, name + "_placements.txt")
    out_bmp = os.path.join(OUT, name + ".bmp")
    img.convert("RGB").save(bg)
    with open(pl, "w", newline="\n") as f:
        f.write("#view %g %g %g %g %g %g\n" % view)
        f.write("\n".join(placements) + "\n")
    model = os.path.join(REPO, "res", "models", "warrior.a4m")
    r = run_msys("%s %s %s %s %s %d" % (msys_path(exe), msys_path(model), msys_path(bg), msys_path(pl), msys_path(out_bmp), ss))
    if r.returncode:
        sys.exit("proof.exe failed:\n" + r.stdout + r.stderr)
    res = Image.open(out_bmp).convert("RGB")
    png = os.path.join(OUT, name + ".png")
    res.resize((res.width * 2, res.height * 2), Image.NEAREST).save(png)
    for p in (bg, pl, out_bmp):
        os.remove(p)
    print("wrote " + png)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--elevation", type=float, default=30.0)
    ap.add_argument("--zoom", type=float, default=1.0)
    ap.add_argument("--light", type=float, nargs=2, default=(-60.0, 50.0), metavar=("AZ", "EL"))
    ap.add_argument("--key", type=float, default=0.75)
    ap.add_argument("--amb", type=float, default=0.45)
    ap.add_argument("--ss", type=int, default=3, help="supersampling (1 = raw SDL_RenderGeometry edges)")
    ap.add_argument("--variants", action="store_true", help="also render 3 elevations x 2 lightings")
    args = ap.parse_args()

    exe = build_tool()
    zf = zipfile.ZipFile(os.path.join(REPO, "res", "gx1.zip"))
    render(exe, zf, "proof", (args.elevation, args.zoom, args.light[0], args.light[1], args.key, args.amb), args.ss)
    if args.variants:
        render(exe, zf, "proof_ss1", (args.elevation, args.zoom, args.light[0], args.light[1], args.key, args.amb), 1)
        for elev in (26.0, 30.0, 40.0):
            for lname, light in (("upperleft", (-60.0, 50.0, 0.75, 0.45)), ("front_soft", (-20.0, 35.0, 0.55, 0.6))):
                render(exe, zf, "proof_elev%d_%s" % (elev, lname), (elev, args.zoom, light[0], light[1], light[2], light[3]), args.ss)


if __name__ == "__main__":
    main()
