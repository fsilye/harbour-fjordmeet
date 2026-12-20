#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Draws FjordMeet's icon, FjordMeet's own design, in the same family as
# FjordBoard's (a rounded blue square with white shapes).
#   tools/render-icon.py            the icon in use: icons/harbour-fjordmeet.svg and the PNGs
#   tools/render-icon.py proposals  docs/design/icon-proposals.png (A-C) and
#                                   icon-proposals-2.png (A, B and their combinations D, E)
# Needs Pillow.

import os
import sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
CHOSEN = "D"

BLUE = "#1f5f8b"
WHITE = "#f4f7fa"
TEAL = "#4fbfb0"
SKY = "#5aa9e6"
DEEP = "#174a6d"

# Shapes on a 256 x 256 grid:
#   ("rect", x, y, w, h, radius, colour)
#   ("ellipse", cx, cy, rx, ry, colour)
#   ("polygon", [(x, y), ...], colour)
BACK = ("rect", 16, 16, 224, 224, 52, BLUE)

DESIGNS = {
    # A: two speech bubbles, one behind the other: a conversation
    "A": [
        BACK,
        ("rect", 92, 52, 124, 92, 30, TEAL),
        ("polygon", [(180, 136), (204, 136), (198, 168)], TEAL),
        ("rect", 40, 92, 136, 100, 32, WHITE),
        ("polygon", [(64, 184), (96, 184), (58, 216)], WHITE),
        ("ellipse", 78, 142, 11, 11, BLUE),
        ("ellipse", 108, 142, 11, 11, BLUE),
        ("ellipse", 138, 142, 11, 11, BLUE),
    ],
    # B: a speech bubble with a video camera: chat and calls
    "B": [
        BACK,
        ("rect", 40, 52, 176, 128, 36, WHITE),
        ("polygon", [(70, 172), (110, 172), (62, 214)], WHITE),
        ("rect", 72, 88, 76, 56, 12, BLUE),
        ("polygon", [(152, 116), (186, 92), (186, 140)], BLUE),
    ],
    # C: a speech bubble with a fjord inside: mountains over water
    "C": [
        BACK,
        ("rect", 40, 52, 176, 136, 36, WHITE),
        ("polygon", [(70, 180), (110, 180), (62, 220)], WHITE),
        ("polygon", [(60, 156), (104, 92), (132, 130), (156, 104), (196, 156)], DEEP),
        ("polygon", [(60, 156), (196, 156), (186, 168), (70, 168)], SKY),
    ],
    # D (A + B): A's two speech bubbles, a video camera in the front one
    "D": [
        BACK,
        ("rect", 92, 52, 124, 92, 30, TEAL),
        ("polygon", [(180, 136), (204, 136), (198, 168)], TEAL),
        ("rect", 40, 92, 136, 100, 32, WHITE),
        ("polygon", [(64, 184), (96, 184), (58, 216)], WHITE),
        ("rect", 64, 120, 62, 44, 10, BLUE),
        ("polygon", [(128, 142), (154, 124), (154, 160)], BLUE),
    ],
    # E (B + A): B's large bubble with the camera, A's teal bubble behind it
    "E": [
        BACK,
        ("rect", 116, 38, 104, 76, 26, TEAL),
        ("polygon", [(184, 108), (208, 108), (204, 134)], TEAL),
        ("rect", 36, 78, 164, 118, 34, WHITE),
        ("polygon", [(62, 188), (100, 188), (54, 222)], WHITE),
        ("rect", 66, 110, 72, 54, 12, BLUE),
        ("polygon", [(142, 137), (174, 115), (174, 159)], BLUE),
    ],
}


def svg(shapes, name):
    parts = []
    for shape in shapes:
        kind = shape[0]
        if kind == "rect":
            _, x, y, w, h, r, c = shape
            parts.append(f'  <rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{c}"/>')
        elif kind == "ellipse":
            _, cx, cy, rx, ry, c = shape
            parts.append(f'  <ellipse cx="{cx}" cy="{cy}" rx="{rx}" ry="{ry}" fill="{c}"/>')
        else:
            _, points, c = shape
            pts = " ".join(f"{x},{y}" for x, y in points)
            parts.append(f'  <polygon points="{pts}" fill="{c}"/>')
    body = "\n".join(parts)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">\n'
            "  <title>FjordMeet</title>\n"
            f"  <!-- FjordMeet's icon ({name}). GPL-3.0-or-later. -->\n"
            f"{body}\n</svg>\n")


def png(shapes, size):
    scale = 8  # draw large, then shrink, for smooth edges
    s = size * scale / 256
    img = Image.new("RGBA", (size * scale, size * scale), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for shape in shapes:
        kind = shape[0]
        if kind == "rect":
            _, x, y, w, h, r, c = shape
            d.rounded_rectangle([x * s, y * s, (x + w) * s, (y + h) * s], radius=r * s, fill=c)
        elif kind == "ellipse":
            _, cx, cy, rx, ry, c = shape
            d.ellipse([(cx - rx) * s, (cy - ry) * s, (cx + rx) * s, (cy + ry) * s], fill=c)
        else:
            _, points, c = shape
            d.polygon([(x * s, y * s) for x, y in points], fill=c)
    return img.resize((size, size), Image.LANCZOS)


def proposals(names, out):
    font = "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
    big = ImageFont.truetype(font, 44)
    small = ImageFont.truetype(font, 22)
    cell = 420
    sheet = Image.new("RGB", (cell * len(names), 560), (12, 22, 44))
    d = ImageDraw.Draw(sheet)
    texts = {"A": "To snakkebobler", "B": "Boble med kamera", "C": "Boble med fjord",
             "D": "A + B: kamera i boblene", "E": "B + A: to bobler, kamera"}
    for i, name in enumerate(names):
        x0 = i * cell
        d.text((x0 + 24, 16), name, font=big, fill=(250, 200, 60))
        icon = png(DESIGNS[name], 172)
        sheet.paste(icon, (x0 + (cell - 172) // 2, 90), icon)
        # small, on a light background too
        d.rounded_rectangle([x0 + 60, 300, x0 + cell - 60, 430], radius=16, fill=(225, 230, 236))
        for j, size in enumerate((86, 64)):
            small_icon = png(DESIGNS[name], size)
            sheet.paste(small_icon, (x0 + 100 + j * 130, 365 - size // 2), small_icon)
        d.text((x0 + cell // 2, 480), texts[name], font=small, fill=(235, 238, 245), anchor="mm")
    out = os.path.join(ROOT, "docs", "design", out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    sheet.save(out)


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "proposals":
        proposals(["A", "B", "C"], "icon-proposals.png")
        proposals(["A", "B", "D", "E"], "icon-proposals-2.png")
    else:
        icons = os.path.join(ROOT, "icons")
        with open(os.path.join(icons, "harbour-fjordmeet.svg"), "w") as f:
            f.write(svg(DESIGNS[CHOSEN], CHOSEN))
        for size in (86, 108, 128, 172):
            folder = os.path.join(icons, f"{size}x{size}")
            os.makedirs(folder, exist_ok=True)
            png(DESIGNS[CHOSEN], size).save(os.path.join(folder, "harbour-fjordmeet.png"))
    print("ok")
