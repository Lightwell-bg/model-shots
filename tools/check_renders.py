"""Measure Model Shots renders against the model geometry (needs Pillow).

For every view (front, side, angle) the script:
  * checks the PNG opens and has the expected resolution;
  * finds the object silhouette (pixels that differ from the corner background);
  * projects all model vertices onto the view basis computed independently
    from the app (U = up, F = front, R = U x F, angle = normalize(H cos25 + U sin25));
  * derives the pixel scale (px per model unit) horizontally and vertically;
  * measures the vertical control segment: the full vertical silhouette extent,
    compared with its predicted projection (for front/side this is the pole
    height, for angle it includes the 25 degree tilt);
  * checks margins (no silhouette pixel touches the border, min margin >= --margin);
  * checks mirroring: the screen x of the highest model point (pole top) relative
    to the silhouette box must match the prediction.

Scale must agree across the three views within --tol.

Usage:
  python check_renders.py MODEL --up +Z --front -Y --dir OUT --stem NAME
                          [--res 1080] [--margin 0.05] [--tol 0.01]
Exit code 0 when every check passes, 1 otherwise.
"""

import argparse
import math
import struct
import sys
from pathlib import Path

from PIL import Image

AXES = {
    "+X": (1, 0, 0), "-X": (-1, 0, 0),
    "+Y": (0, 1, 0), "-Y": (0, -1, 0),
    "+Z": (0, 0, 1), "-Z": (0, 0, -1),
}
ELEVATION_DEG = 25.0


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def scale(a, s):
    return tuple(x * s for x in a)


def norm(a):
    length = math.sqrt(dot(a, a))
    return scale(a, 1.0 / length)


def view_bases(up, front):
    """Return {view: (camera_position_dir, screen_right, screen_up)}."""
    u = AXES[up]
    f = AXES[front]
    r = cross(u, f)
    el = math.radians(ELEVATION_DEG)
    h = norm(add(f, r))
    positions = {
        "front": f,
        "side": r,
        "angle": norm(add(scale(h, math.cos(el)), scale(u, math.sin(el)))),
    }
    bases = {}
    for name, p in positions.items():
        # Camera looks along -p; screen right = (-p) x up_ortho, screen up = orthogonalized U.
        up_ortho = norm(add(u, scale(p, -dot(u, p))))
        right = cross(scale(p, -1), up_ortho)
        bases[name] = (p, right, up_ortho)
    return bases


def read_vertices(path):
    data = Path(path).read_bytes()
    if path.lower().endswith(".obj"):
        verts = []
        for line in data.decode("utf-8", "replace").splitlines():
            if line.startswith("v "):
                verts.append(tuple(float(c) for c in line.split()[1:4]))
        return verts
    if data[:5] == b"solid" and b"facet" in data[:400]:
        verts = []
        for line in data.decode("ascii", "replace").splitlines():
            parts = line.split()
            if parts and parts[0] == "vertex":
                verts.append(tuple(float(c) for c in parts[1:4]))
        return verts
    count = struct.unpack_from("<I", data, 80)[0]
    verts = []
    for i in range(count):
        off = 84 + i * 50 + 12
        for k in range(3):
            verts.append(struct.unpack_from("<3f", data, off + 12 * k))
    return verts


def silhouette(img, threshold=24):
    img = img.convert("RGB")
    w, h = img.size
    bg = img.getpixel((0, 0))
    px = img.load()
    xs, ys = [], []
    top_y = None
    top_xs = []
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            if max(abs(c[0] - bg[0]), abs(c[1] - bg[1]), abs(c[2] - bg[2])) > threshold:
                xs.append(x)
                ys.append(y)
                if top_y is None or y == top_y:
                    top_y = y
                    top_xs.append(x)
    if not xs:
        return None
    return {
        "x0": min(xs), "x1": max(xs), "y0": min(ys), "y1": max(ys),
        "top_x": sum(top_xs) / len(top_xs),
        "w": w, "h": h,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model")
    ap.add_argument("--up", required=True)
    ap.add_argument("--front", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--stem", required=True)
    ap.add_argument("--res", type=int, default=1080)
    ap.add_argument("--margin", type=float, default=0.05)
    ap.add_argument("--tol", type=float, default=0.01)
    args = ap.parse_args()

    verts = read_vertices(args.model)
    bases = view_bases(args.up, args.front)
    u = AXES[args.up]
    top_h = max(dot(v, u) for v in verts)
    top_pts = [v for v in verts if dot(v, u) > top_h - 1e-6]
    ok = True
    scales = {}
    print("view   size       scale_x  scale_y  L_px    L_pred_units  margin_min  mirror(pred/meas)")
    for name, (_p, right, upv) in bases.items():
        path = Path(args.dir) / ("%s_%s.png" % (args.stem, name))
        try:
            img = Image.open(path)
            img.load()
        except Exception as exc:  # noqa: BLE001
            print("%-6s FAIL cannot open %s: %s" % (name, path, exc))
            ok = False
            continue
        if img.format != "PNG" or img.size != (args.res, args.res):
            print("%-6s FAIL format=%s size=%s" % (name, img.format, img.size))
            ok = False
            continue
        s = silhouette(img)
        if s is None:
            print("%-6s FAIL empty image" % name)
            ok = False
            continue
        px_ = [dot(v, right) for v in verts]
        py_ = [dot(v, upv) for v in verts]
        pw, ph = max(px_) - min(px_), max(py_) - min(py_)
        mw, mh = s["x1"] - s["x0"] + 1, s["y1"] - s["y0"] + 1
        sx, sy = mw / pw, mh / ph
        scales[name] = (sx + sy) / 2
        margin = min(s["x0"], s["y0"], s["w"] - 1 - s["x1"], s["h"] - 1 - s["y1"]) / s["w"]
        pred_top = (sum(dot(v, right) for v in top_pts) / len(top_pts) - min(px_)) / pw
        meas_top = (s["top_x"] - s["x0"]) / mw
        mirror_ok = abs(pred_top - meas_top) < 0.04
        aspect_ok = abs(sx - sy) / max(sx, sy) < args.tol * 1.5
        margin_ok = margin >= args.margin
        print("%-6s %dx%d  %7.3f  %7.3f  %5d   %8.2f      %6.1f%%     %.3f/%.3f %s%s%s" % (
            name, img.size[0], img.size[1], sx, sy, mh, ph, margin * 100, pred_top, meas_top,
            "" if mirror_ok else " MIRROR-FAIL", "" if aspect_ok else " ASPECT-FAIL",
            "" if margin_ok else " MARGIN-FAIL"))
        ok = ok and mirror_ok and aspect_ok and margin_ok
    if len(scales) == 3:
        ref = scales["front"]
        spread = max(abs(v - ref) / ref for v in scales.values())
        same = spread <= args.tol
        print("scale spread across views: %.2f%% (tol %.1f%%) %s" % (spread * 100, args.tol * 100,
                                                                    "OK" if same else "SCALE-FAIL"))
        ok = ok and same
    else:
        ok = False
    print("RESULT:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
