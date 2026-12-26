"""Draws the MSI wizard bitmaps (installer/banner.bmp, installer/dialog.bmp) from res/app.png.

Requires Pillow and Windows (Segoe UI). Run from anywhere: python tools/make_installer_art.py
The BMPs are committed, so the MSI build itself does not need Pillow.
"""
import os
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FONT = Path(os.environ.get("WINDIR", r"C:\Windows")) / "Fonts" / "segoeuib.ttf"
WHITE = (255, 255, 255)
PANEL = (0xEE, 0xF2, 0xFF)
ACCENT = (0x25, 0x63, 0xEB)
PANEL_WIDTH = 164  # the dialog text of WixUI starts to the right of this panel


def paste_icon(canvas, icon, size, x, y):
    scaled = icon.resize((size, size), Image.LANCZOS)
    canvas.paste(scaled, (x, y), scaled)


def main():
    icon = Image.open(ROOT / "res" / "app.png").convert("RGBA")

    # Top strip of the inner pages: WixUI prints the page title on the left.
    banner = Image.new("RGB", (493, 58), WHITE)
    paste_icon(banner, icon, 44, 493 - 44 - 10, 7)
    banner.save(ROOT / "installer" / "banner.bmp")

    # Welcome and finish pages: left panel with the icon and the product name.
    dialog = Image.new("RGB", (493, 312), WHITE)
    draw = ImageDraw.Draw(dialog)
    draw.rectangle((0, 0, PANEL_WIDTH - 1, 311), fill=PANEL)
    paste_icon(dialog, icon, 96, (PANEL_WIDTH - 96) // 2, 72)
    font = ImageFont.truetype(str(FONT), 24)
    draw.text((PANEL_WIDTH // 2, 196), "Model Shots", font=font, fill=ACCENT, anchor="mm")
    dialog.save(ROOT / "installer" / "dialog.bmp")


if __name__ == "__main__":
    main()
