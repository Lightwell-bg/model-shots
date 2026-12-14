"""Run tools/check_renders.py over the renders kept by test_real_f3d.

Usage: python run_real_checks.py KEEP_DIR

KEEP_DIR is the MODELSHOTS_KEEP_DIR used by test_real_f3d. Exit codes:
  0   all three cases PASS
  1   at least one case failed or its files are missing
  77  KEEP_DIR is missing/empty because the real-F3D test was skipped (ctest SKIP)
"""

import os
import subprocess
import sys
from pathlib import Path

SKIP_CODE = 77
HERE = Path(__file__).resolve().parent

# (sub folder, model file, stem, up axis, front axis)
CASES = [
    ("a_stl_zup", "asym_zup.stl", "asym_zup", "+Z", "-Y"),
    ("b_obj_yup", "asym_yup.obj", "asym_yup", "+Y", "+Z"),
    ("c_stl_frontX", "asym_zup.stl", "asym_zup", "+Z", "+X"),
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
    if not keep.is_dir() or not any(keep.iterdir()):
        print("SKIP: no renders in %s (MODELSHOTS_F3D not set?)" % keep)
        return SKIP_CODE

    ok = True
    for sub, model, stem, up, front in CASES:
        folder = keep / sub
        print("=== %s (up %s, front %s)" % (sub, up, front), flush=True)
        if not (folder / model).is_file():
            print("FAIL: missing %s" % (folder / model))
            ok = False
            continue
        cmd = [sys.executable, str(HERE / "check_renders.py"), str(folder / model),
               "--up=" + up, "--front=" + front, "--dir", str(folder), "--stem", stem]
        if subprocess.run(cmd).returncode != 0:
            ok = False
    print("OVERALL:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
