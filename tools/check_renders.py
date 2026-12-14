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
  python check_renders.py MODEL --up=+Z --front=-Y --dir OUT --stem NAME [--views=front,top,...]
  (--up/--front also accept vectors "x,y,z"; front = direction towards the front viewer)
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


def parse_dir(text):
    """'+Z' style axis label or 'x,y,z' vector -> unit vector."""
    if text in AXES:
        return AXES[text]
    parts = [float(p) for p in text.split(",")]
    if len(parts) != 3:
        raise ValueError("direction must be an axis like +Z or x,y,z: %r" % text)
    return norm(tuple(parts))


# (azimuth about U, elevation towards U) per view, degrees.
VIEW_ROTATIONS = {
    "front": (0, 0), "side": (90, 0), "back": (180, 0),
    "top": (0, 90), "bottom": (0, -90), "angle": (45, ELEVATION_DEG),
}


def view_bases(up, front, views):
    """Return {view: (camera_position_dir, screen_right, screen_up)}.

    Independent of the app: position/up are obtained from closed-form expressions,
    not by rotating vectors.  U = up, F = front, R = U x F.
      azimuth a: p = F cos a + R sin a, image up = U
      elevation e: p' = p cos e + U sin e, image up' = U cos e - p sin e
    """
    f = parse_dir(front)
    u = parse_dir(up)
    u = norm(add(u, scale(f, -dot(u, f))))  # up made orthogonal to front (as the app does)
    r = cross(u, f)
    bases = {}
    for name in views:
        az, el = (math.radians(x) for x in VIEW_ROTATIONS[name])
        p = add(scale(f, math.cos(az)), scale(r, math.sin(az)))
        up_img = add(scale(u, math.cos(el)), scale(p, -math.sin(el)))
        p = add(scale(p, math.cos(el)), scale(u, math.sin(el)))
        p, up_img = norm(p), norm(up_img)
        right = cross(scale(p, -1), up_img)
        bases[name] = (p, right, up_img)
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
    rows = {}
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            if max(abs(c[0] - bg[0]), abs(c[1] - bg[1]), abs(c[2] - bg[2])) > threshold:
                xs.append(x)
                ys.append(y)
                rows.setdefault(y, []).append(x)
    if not xs:
        return None
    top_row, bottom_row = rows[min(ys)], rows[max(ys)]
    return {
        "x0": min(xs), "x1": max(xs), "y0": min(ys), "y1": max(ys),
        # Midpoint of the extent of the topmost / bottommost silhouette row.
        "top_x": (min(top_row) + max(top_row)) / 2.0,
        "bottom_x": (min(bottom_row) + max(bottom_row)) / 2.0,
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
    ap.add_argument("--views", default="front,side,angle",
                    help="comma list of: " + ",".join(VIEW_ROTATIONS))
    args = ap.parse_args()

    views = [v.strip() for v in args.views.split(",") if v.strip()]
    for v in views:
        if v not in VIEW_ROTATIONS:
            ap.error("unknown view %s" % v)
    verts = read_vertices(args.model)
    bases = view_bases(args.up, args.front, views)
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
        # Mirror check: midpoint (screen x) of the topmost and of the bottommost model edge
        # of THIS view, predicted from the vertices and measured on the silhouette.
        # The test model is asymmetric so that at least one of them is off-centre per view.
        def pred_mid(level):
            pts = [x for x, y in zip(px_, py_) if abs(y - level) < 1e-6]
            return ((min(pts) + max(pts)) / 2.0 - min(px_)) / pw

        pred_top, pred_bot = pred_mid(max(py_)), pred_mid(min(py_))
        meas_top = (s["top_x"] - s["x0"]) / mw
        meas_bot = (s["bottom_x"] - s["x0"]) / mw
        mirror_ok = abs(pred_top - meas_top) < 0.04 and abs(pred_bot - meas_bot) < 0.04
        aspect_ok = abs(sx - sy) / max(sx, sy) < args.tol * 1.5
        margin_ok = margin >= args.margin
        print("%-6s %dx%d  %7.3f  %7.3f  %5d   %8.2f      %6.1f%%     top %.3f/%.3f bottom %.3f/%.3f%s%s%s" % (
            name, img.size[0], img.size[1], sx, sy, mh, ph, margin * 100, pred_top, meas_top,
            pred_bot, meas_bot,
            "" if mirror_ok else " MIRROR-FAIL", "" if aspect_ok else " ASPECT-FAIL",
            "" if margin_ok else " MARGIN-FAIL"))
        ok = ok and mirror_ok and aspect_ok and margin_ok
    if len(scales) == len(views) and views:
        ref = scales[views[0]]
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
