"""Check that a render shows the model's own colours (needs Pillow).

For each expected colour the script counts the pixels whose hue is within +-HUE_TOL degrees
of the colour's hue and whose saturation is above SAT_MIN (HSV). The check passes when every
expected colour covers at least MIN_COVER percent of the whole image. Shading only changes
value/saturation a little, so a hue test is robust against lighting.

Usage:
  python check_colors.py IMAGE.png --expect "#D03030,#30B040,#3060D0"
                         [--min-cover 0.3] [--hue-tol 15] [--sat-min 0.25]
Exit code 0 when every colour is present, 1 otherwise.
"""

import argparse
import colorsys
import sys

from PIL import Image


def parse_color(text):
    text = text.strip().lstrip("#")
    if len(text) != 6:
        raise ValueError("colour must be #RRGGBB: %r" % text)
    return tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))


def hue_deg(rgb):
    h, _s, _v = colorsys.rgb_to_hsv(*(c / 255.0 for c in rgb))
    return h * 360.0


def coverage(img, expected, hue_tol=15.0, sat_min=0.25):
    """Return {colour text: percent of image pixels near that hue}."""
    hsv = img.convert("RGB").convert("HSV")
    total = img.size[0] * img.size[1]
    targets = {text: hue_deg(parse_color(text)) for text in expected}
    counts = {text: 0 for text in expected}
    sat_floor = sat_min * 255.0
    pixels = hsv.get_flattened_data() if hasattr(hsv, "get_flattened_data") else hsv.getdata()
    for h8, s8, _v8 in pixels:
        if s8 <= sat_floor:
            continue
        hue = h8 * 360.0 / 256.0
        for text, target in targets.items():
            diff = abs(hue - target)
            if min(diff, 360.0 - diff) <= hue_tol:
                counts[text] += 1
    return {text: 100.0 * n / total for text, n in counts.items()}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--expect", required=True, help='comma list of colours, e.g. "#D03030,#30B040"')
    ap.add_argument("--min-cover", type=float, default=0.3, help="minimum image share, percent")
    ap.add_argument("--hue-tol", type=float, default=15.0, help="hue tolerance, degrees")
    ap.add_argument("--sat-min", type=float, default=0.25, help="minimum HSV saturation 0..1")
    args = ap.parse_args()

    expected = [c.strip() for c in args.expect.split(",") if c.strip()]
    try:
        img = Image.open(args.image)
        img.load()
    except Exception as exc:  # noqa: BLE001
        print("FAIL cannot open %s: %s" % (args.image, exc))
        return 1
    result = coverage(img, expected, args.hue_tol, args.sat_min)
    ok = True
    for text in expected:
        good = result[text] >= args.min_cover
        ok = ok and good
        print("  %s  %.2f%%  %s" % (text, result[text], "ok" if good else "MISSING (need >= %.2f%%)" % args.min_cover))
    print("COLORS %s: %s" % (args.image, "PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
