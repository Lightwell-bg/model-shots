"""Generate asymmetric test models for Model Shots render checks (stdlib only).

Geometry is defined in a Z-up frame where the model front faces -Y and the
viewer's right side (R = U x F) is +X:

  base   x 0..60, y 0..30, z 0..10   wide slab
  pole   x 56..60, y 0..4, z 0..80   front-right vertical control pole (tallest)
  tower  x 0..20, y 15..30, z 0..30  back-left block

Expected silhouettes: front view -> pole on the right, tower on the left;
side (right) view -> pole on the left, tower on the right.

Outputs (into the given directory):
  asym_zup.stl        binary STL, Z up, front -Y
  asym_yup.obj        OBJ, Y up, front +Z (mapped (x, y, z) -> (x, z, -y))
  broken.stl          truncated garbage for error-path tests
  model_meta.json     boxes and frames, consumed by tools/check_renders.py

Usage: python tools/make_test_models.py <output_dir>
"""

import json
import struct
import sys
from pathlib import Path

BOXES = {
    "base": ((0, 0, 0), (60, 30, 10)),
    "pole": ((56, 0, 0), (60, 4, 80)),
    "tower": ((0, 15, 0), (20, 30, 30)),
}


def box_triangles(lo, hi):
    """Return 12 outward-facing triangles of an axis-aligned box."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    v = [
        (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
        (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
    ]
    quads = [
        (0, 3, 2, 1),  # bottom (-Z)
        (4, 5, 6, 7),  # top (+Z)
        (0, 1, 5, 4),  # front (-Y)
        (2, 3, 7, 6),  # back (+Y)
        (1, 2, 6, 5),  # right (+X)
        (3, 0, 4, 7),  # left (-X)
    ]
    tris = []
    for a, b, c, d in quads:
        tris.append((v[a], v[b], v[c]))
        tris.append((v[a], v[c], v[d]))
    return tris


def normal(t):
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
    ux, uy, uz = bx - ax, by - ay, bz - az
    vx, vy, vz = cx - ax, cy - ay, cz - az
    n = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
    length = sum(c * c for c in n) ** 0.5 or 1.0
    return tuple(c / length for c in n)


def zup_to_yup(p):
    x, y, z = p
    return (x, z, -y)


def all_triangles():
    tris = []
    for lo, hi in BOXES.values():
        tris.extend(box_triangles(lo, hi))
    return tris


def write_stl(path, tris):
    with open(path, "wb") as f:
        f.write(b"ModelShots asymmetric test model".ljust(80, b"\0"))
        f.write(struct.pack("<I", len(tris)))
        for t in tris:
            f.write(struct.pack("<3f", *normal(t)))
            for p in t:
                f.write(struct.pack("<3f", *p))
            f.write(struct.pack("<H", 0))


def write_obj(path, tris):
    lines = ["# ModelShots asymmetric test model, Y up, front +Z"]
    for t in tris:
        for p in t:
            lines.append("v %g %g %g" % p)
    for i in range(len(tris)):
        lines.append("f %d %d %d" % (3 * i + 1, 3 * i + 2, 3 * i + 3))
    Path(path).write_text("\n".join(lines) + "\n", encoding="ascii")


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    tris = all_triangles()
    write_stl(out / "asym_zup.stl", tris)
    write_obj(out / "asym_yup.obj", [tuple(zup_to_yup(p) for p in t) for t in tris])
    (out / "broken.stl").write_bytes(b"solid broken\nfacet normal 0 0 1\n outer loop\n vertex 1 2")
    meta = {
        "boxes_zup": BOXES,
        "models": {
            "asym_zup.stl": {"up": "+Z", "front": "-Y", "yup_mapped": False},
            "asym_yup.obj": {"up": "+Y", "front": "+Z", "yup_mapped": True},
        },
    }
    (out / "model_meta.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    print("written to", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
