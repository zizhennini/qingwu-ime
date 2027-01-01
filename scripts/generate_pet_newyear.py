#!/usr/bin/env python3
"""Generate the Qingwu New Year 2027 pet outfit stickers.

The stickers are committed as C++ byte arrays in
`src/pet/newyear_outfit_data.h` so the pet library needs no runtime image
files. Run from the repo root:

    python3 scripts/generate_pet_newyear.py
"""
import io
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT_HEADER = ROOT / "src" / "pet" / "newyear_outfit_data.h"
PREVIEW_DIR = Path("/tmp/opencode/pet-outfit")
SERIF = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Black.ttc"

RED_TOP = (214, 48, 48, 255)
RED_MID = (176, 28, 34, 255)
RED_DARK = (110, 16, 22, 255)
GOLD = (250, 198, 96, 255)
GOLD_LIGHT = (255, 232, 164, 255)
GOLD_DEEP = (196, 140, 58, 255)
DARK = (42, 8, 12, 255)
IVORY = (255, 246, 230, 255)


def font(size):
    return ImageFont.truetype(SERIF, size, index=2)


def s(v, k):
    return int(round(v * k))


def canvas(w, h, scale=4):
    img = Image.new("RGBA", (w * scale, h * scale), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img), scale


def finish(img, w, h):
    return img.resize((w, h), Image.Resampling.LANCZOS)


def rr(d, box, radius, fill, outline=DARK, width=3, k=1):
    x0, y0, x1, y1 = [s(v, k) for v in box]
    d.rounded_rectangle((x0, y0, x1, y1), radius=s(radius, k),
                        fill=fill, outline=outline, width=s(width, k))


def ell(d, box, fill, outline=DARK, width=3, k=1):
    x0, y0, x1, y1 = [s(v, k) for v in box]
    d.ellipse((x0, y0, x1, y1), fill=fill, outline=outline, width=s(width, k))


def make_hat():
    w, h = 180, 116
    img, d, k = canvas(w, h)
    for cx in (43, 137):
        ell(d, (cx - 21, 6, cx + 21, 48), RED_MID, DARK, 3, k)
        ell(d, (cx - 10, 17, cx + 10, 37), GOLD, GOLD_DEEP, 2, k)
        ell(d, (cx - 4, 23, cx + 4, 31), GOLD_LIGHT, None, 0, k)
    rr(d, (18, 30, 162, 104), 34, RED_MID, DARK, 3.5, k)
    rr(d, (34, 34, 146, 70), 24, RED_TOP, None, 0, k)
    rr(d, (18, 84, 162, 104), 10, GOLD_DEEP, DARK, 3, k)
    rr(d, (21, 85, 159, 99), 7, GOLD, None, 0, k)
    for x in range(38, 150, 28):
        ell(d, (x - 3, 89, x + 3, 95), IVORY, None, 0, k)
    for side, cx in ((-1, 36), (1, 144)):
        a0 = 0 if side < 0 else 180
        d.arc((s(cx - 18, k), s(54, k), s(cx + 18, k), s(84, k)),
              a0, 300 if side < 0 else 180, fill=GOLD_LIGHT, width=s(3, k))
        d.arc((s(cx - 13, k), s(59, k), s(cx + 13, k), s(79, k)),
              a0, 300 if side < 0 else 180, fill=GOLD, width=s(2, k))
    ell(d, (66, 42, 114, 90), GOLD, DARK, 3, k)
    ell(d, (71, 47, 109, 85), GOLD_LIGHT, GOLD_DEEP, 2, k)
    ell(d, (75, 51, 105, 81), RED_DARK, GOLD, 1.5, k)
    d.text((s(90, k), s(66, k)), "新", font=font(s(22, k)), fill=GOLD_LIGHT, anchor="mm")
    for x in (24, 156):
        d.line((s(x, k), s(102, k), s(x, k), s(114, k)), fill=GOLD, width=s(3, k))
        ell(d, (x - 4, 109, x + 4, 117), GOLD_LIGHT, GOLD_DEEP, 1.5, k)
    return finish(img, w, h)


def make_scarf():
    w, h = 220, 104
    img, d, k = canvas(w, h)
    for pts in [((42, 56), (20, 92), (54, 84)), ((178, 56), (200, 92), (166, 84))]:
        d.polygon([(s(x, k), s(y, k)) for x, y in pts], fill=RED_DARK, outline=DARK, width=s(3, k))
        d.line([(s(pts[0][0], k), s(pts[0][1], k)), (s(pts[1][0], k), s(pts[1][1], k))], fill=GOLD, width=s(3, k))
    rr(d, (22, 24, 198, 72), 24, RED_MID, DARK, 3.5, k)
    rr(d, (32, 27, 188, 50), 14, RED_TOP, None, 0, k)
    for yy in (29, 67):
        d.line((s(34, k), s(yy, k), s(186, k), s(yy, k)), fill=GOLD, width=s(4, k))
        d.line((s(36, k), s(yy - 3, k), s(184, k), s(yy - 3, k)), fill=GOLD_LIGHT, width=s(1, k))
    for x in (58, 162):
        ell(d, (x - 8, 42, x + 8, 58), GOLD, GOLD_DEEP, 2, k)
        ell(d, (x - 3, 47, x + 3, 53), RED_DARK, None, 0, k)
    d.line((s(110, k), s(54, k), s(110, k), s(66, k)), fill=GOLD_DEEP, width=s(4, k))
    ell(d, (84, 58, 136, 104), GOLD, DARK, 3.5, k)
    ell(d, (90, 63, 130, 98), GOLD_LIGHT, GOLD_DEEP, 2, k)
    d.arc((s(95, k), s(67, k), s(125, k), s(93, k)), 200, 320, fill=IVORY, width=s(2, k))
    d.line((s(96, k), s(86, k), s(124, k), s(86, k)), fill=DARK, width=s(3, k))
    ell(d, (104, 88, 116, 100), GOLD_DEEP, DARK, 2, k)
    ell(d, (108, 91, 112, 95), GOLD_LIGHT, None, 0, k)
    return finish(img, w, h)


def make_tail_bow():
    w, h = 124, 100
    img, d, k = canvas(w, h)
    for pts in [((52, 54), (30, 92), (56, 86)), ((72, 54), (94, 92), (68, 86))]:
        d.polygon([(s(x, k), s(y, k)) for x, y in pts], fill=RED_DARK, outline=DARK, width=s(3, k))
        d.line([(s(pts[0][0], k), s(pts[0][1], k)), (s(pts[1][0], k), s(pts[1][1], k))], fill=GOLD, width=s(3, k))
    ell(d, (8, 20, 62, 70), RED_MID, DARK, 3.5, k)
    ell(d, (62, 20, 116, 70), RED_MID, DARK, 3.5, k)
    ell(d, (18, 28, 54, 60), RED_TOP, GOLD, 2.5, k)
    ell(d, (70, 28, 106, 60), RED_TOP, GOLD, 2.5, k)
    ell(d, (22, 34, 34, 44), GOLD_LIGHT, None, 0, k)
    ell(d, (50, 34, 74, 62), GOLD, DARK, 3, k)
    ell(d, (55, 39, 69, 57), GOLD_LIGHT, GOLD_DEEP, 1.5, k)
    ell(d, (60, 46, 64, 50), RED_DARK, None, 0, k)
    return finish(img, w, h)


def to_png_bytes(img):
    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=True)
    return buf.getvalue()


def write_array(name, size_name, data):
    lines = [f"inline const unsigned char {name}[] = {{"]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i+16]) + ",")
    lines.append("};")
    lines.append(f"inline const unsigned int {size_name} = {len(data)}u;")
    return "\n".join(lines)


def main():
    PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
    parts = [
        ("kNewYearHatPng", "kNewYearHatPngSize", make_hat()),
        ("kNewYearScarfPng", "kNewYearScarfPngSize", make_scarf()),
        ("kNewYearTailBowPng", "kNewYearTailBowPngSize", make_tail_bow()),
    ]
    body = []
    for name, size_name, img in parts:
        img.save(PREVIEW_DIR / f"{name}.png")
        body.append(write_array(name, size_name, to_png_bytes(img)))
    content = ("// Generated by scripts/generate_pet_newyear.py — do not edit by hand.\n"
               "// Qingwu New Year 2027 outfit stickers for the desktop pet (GPL-3.0-only).\n"
               "#pragma once\n\nnamespace qingwu_pet_newyear {\n\n"
               + "\n\n".join(body) + "\n\n}  // namespace qingwu_pet_newyear\n")
    OUT_HEADER.write_text(content, encoding="utf-8")
    print("wrote", OUT_HEADER.relative_to(ROOT))


if __name__ == "__main__":
    main()
