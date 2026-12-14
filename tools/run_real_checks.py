"""Run tools/check_renders.py over the renders kept by test_real_f3d.

Usage: python run_real_checks.py KEEP_DIR

KEEP_DIR is the MODELSHOTS_KEEP_DIR used by test_real_f3d. Exit codes:
  0   all cases PASS
  1   at least one case failed, or the manifest / a case / a PNG is missing
  77  MODELSHOTS_F3D is not set, so the real-F3D test was skipped (ctest SKIP)

When MODELSHOTS_F3D is set, test_real_f3d must have produced KEEP_DIR/manifest.json (run id +
list of completed cases); anything missing is a FAIL, never a skip.
"""

import json
import math
import os
import subprocess
import sys
from pathlib import Path

SKIP_CODE = 77
HERE = Path(__file__).resolve().parent

ALL_VIEWS = "front,side,back,top,bottom,angle"


def _free_front():
    """Front vector of the unsnapped camera at (100,-100,50) around a focal point at 0."""
    v = (1.0, -1.0, 0.5)
    n = math.sqrt(sum(c * c for c in v))
    return ",".join("%.9f" % (c / n) for c in v)


RED, GREEN, BLUE = "#D03030", "#30B040", "#3060D0"

# (sub folder, model file, stem, up, front, views, geometry file, colour expectations)
# up/front are axes or "x,y,z" vectors. check_renders.py reads vertices only from STL/OBJ, so
# the colour cases name an STL/OBJ with the same geometry as the geometry file. Colour
# expectations map a view to the colours that must be visible there (the grey STL cases have
# none: they are never judged by colour). The pole is red and visible from the front; the
# angle view shows all three colours.
CASES = [
    ("a_stl_zup", "asym_zup.stl", "asym_zup", "+Z", "-Y", ALL_VIEWS, None, {}),
    ("b_obj_yup", "asym_yup.obj", "asym_yup", "+Y", "+Z", ALL_VIEWS, None, {}),
    ("c_stl_frontX", "asym_zup.stl", "asym_zup", "+Z", "+X", ALL_VIEWS, None, {}),
    # d: unsnapped preview frame (check_renders orthogonalizes up against the front vector)
    ("d_stl_free", "asym_zup.stl", "asym_zup", "0,0,1", _free_front(), ALL_VIEWS, None, {}),
    # e: only the top view selected
    ("e_stl_toponly", "asym_zup.stl", "asym_zup", "+Z", "-Y", "top", None, {}),
    # f-i: models with their own colours
    ("f_ply", "asym_colors.ply", "asym_colors", "+Z", "-Y", ALL_VIEWS, "asym_zup.stl",
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    ("g_objmtl", "asym_colors.obj", "asym_colors", "+Y", "+Z", ALL_VIEWS, None,
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    ("h_gltf", "asym_colors.gltf", "asym_colors", "+Y", "+Z", ALL_VIEWS, "asym_yup.obj",
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    ("i_3mf", "asym_colors.3mf", "asym_colors", "+Z", "-Y", ALL_VIEWS, "asym_zup.stl",
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    # j: binary glTF with a root node transform (translation (100,0,0), scale 2); the reference
    # OBJ holds the transformed coordinates
    ("j_glb_transformed", "asym_colors.glb", "asym_colors", "+Y", "+Z", ALL_VIEWS,
     "asym_glb_transformed.obj", {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    # k: COLLADA, lambert colour per geometry
    ("k_dae", "asym_colors.dae", "asym_colors", "+Y", "+Z", ALL_VIEWS, "asym_yup.obj",
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    # l, m: USD ASCII / USDZ, primvars:displayColor per mesh
    ("l_usda", "asym_colors.usda", "asym_colors", "+Y", "+Z", ALL_VIEWS, "asym_yup.obj",
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
    ("m_usdz", "asym_colors.usdz", "asym_colors", "+Y", "+Z", ALL_VIEWS, "asym_yup.obj",
     {"front": [RED], "angle": [RED, GREEN, BLUE]}),
]


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 1
    keep = Path(sys.argv[1])
    if not os.environ.get("MODELSHOTS_F3D"):
        # Stale renders from an earlier run must never turn into a pass.
        print("SKIP: MODELSHOTS_F3D is not set")
        return SKIP_CODE
    # From here on MODELSHOTS_F3D is set: the real test must have produced this run's manifest.
    manifest_path = keep / "manifest.json"
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        completed = set(manifest["cases"])
        print("run id: %s" % manifest["run_id"])
    except (OSError, ValueError, KeyError, TypeError) as exc:
        print("FAIL: no valid manifest %s (%s)" % (manifest_path, exc))
        return 1

    ok = True
    for sub, model, stem, up, front, views, geometry, colors in CASES:
        folder = keep / sub
        print("=== %s (up %s, front %s)" % (sub, up, front), flush=True)
        if sub not in completed:
            print("FAIL: case %s is not listed in the manifest (not completed in this run)" % sub)
            ok = False
            continue
        if not (folder / model).is_file():
            print("FAIL: missing %s" % (folder / model))
            ok = False
            continue
        missing = [v for v in views.split(",") if not (folder / ("%s_%s.png" % (stem, v))).is_file()]
        if missing:
            print("FAIL: missing PNG for views %s in %s" % (",".join(missing), folder))
            ok = False
            continue
        geometry_file = folder / (geometry or model)
        if not geometry_file.is_file():
            print("FAIL: missing %s" % geometry_file)
            ok = False
            continue
        cmd = [sys.executable, str(HERE / "check_renders.py"), str(geometry_file),
               "--up=" + up, "--front=" + front, "--dir", str(folder), "--stem", stem,
               "--views=" + views]
        if subprocess.run(cmd).returncode != 0:
            ok = False
        for view, expected in colors.items():
            png = folder / ("%s_%s.png" % (stem, view))
            print("--- colours of %s view" % view, flush=True)
            cmd = [sys.executable, str(HERE / "check_colors.py"), str(png),
                   "--expect=" + ",".join(expected)]
            if subprocess.run(cmd).returncode != 0:
                ok = False
    print("OVERALL:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
