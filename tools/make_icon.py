"""Generates res/app.ico (and res/app.png): a rounded blue square with a white cube glyph.

Usage (needs Pillow: pip install pillow):
    python tools/make_icon.py
The icon is committed; re-run only when the design changes.
"""
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw

SIZES = [16, 32, 48, 256]
BIG = 1024  # draw large, then downscale for smooth edges


def draw_master() -> Image.Image:
    img = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # Rounded square background with a vertical gradient (built from a mask).
    grad = Image.new("RGBA", (BIG, BIG))
    gp = grad.load()
    top, bottom = (58, 134, 255), (24, 64, 168)
    for y in range(BIG):
        t = y / (BIG - 1)
        c = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)) + (255,)
        for x in range(BIG):
            gp[x, y] = c
    mask = Image.new("L", (BIG, BIG), 0)
    ImageDraw.Draw(mask).rounded_rectangle((32, 32, BIG - 32, BIG - 32), radius=200, fill=255)
    img.paste(grad, (0, 0), mask)

    # Isometric cube: hexagon outline with three visible faces in different white tones.
    cx, cy, r = BIG / 2, BIG / 2 + 10, 310
    pts = [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a)))
           for a in (-90, -30, 30, 90, 150, 210)]
    centre = (cx, cy)
    top_face = [pts[0], pts[1], centre, pts[5]]
    right_face = [centre, pts[1], pts[2], pts[3]]
    left_face = [pts[5], centre, pts[3], pts[4]]
    d.polygon(top_face, fill=(255, 255, 255, 255))
    d.polygon(right_face, fill=(205, 222, 250, 255))
    d.polygon(left_face, fill=(160, 190, 240, 255))
    edge = (24, 64, 168, 255)
    for poly in (top_face, right_face, left_face):
        d.line(poly + [poly[0]], fill=edge, width=18, joint="curve")
    return img


def main() -> int:
    out_dir = Path(__file__).resolve().parent.parent / "res"
    out_dir.mkdir(exist_ok=True)
    master = draw_master()
    master.resize((256, 256), Image.LANCZOS).save(out_dir / "app.png")
    master.save(out_dir / "app.ico", format="ICO", sizes=[(s, s) for s in SIZES])
    print("written", out_dir / "app.ico")
    return 0


if __name__ == "__main__":
    sys.exit(main())
