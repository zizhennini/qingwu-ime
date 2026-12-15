#!/usr/bin/python3
"""Generate the Qingwu desktop pet (梧小喵) frame animation.

Every frame is drawn from scratch with Pillow at 2x and downsampled, so the
pet needs no third-party artwork and the whole animation can be regenerated
from this script. Frames are committed to data/pet/wuxiaomiao/ so packaging
does not need Pillow.

    python3 scripts/generate_pet.py

Single skin for now: a cream cat with a green leaf on its ear, matching the
青梧 palette. Additional skins can be added as further palettes here.
"""
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = ROOT / "data" / "pet" / "wuxiaomiao"

CANVAS = 128
SS = 3  # supersampling factor; 3x keeps the thin whiskers crisp

FONT = ImageFont.truetype(
    "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 18 * SS
)

PALETTE = {
    "fur": (247, 233, 206, 255),
    "fur_shade": (233, 211, 176, 255),
    "outline": (186, 152, 112, 255),
    "belly": (255, 249, 236, 255),
    "ear": (241, 170, 170, 255),
    "eye": (92, 156, 88, 255),
    "eye_dark": (46, 78, 58, 255),
    "nose": (214, 122, 130, 255),
    "mouth": (150, 96, 92, 255),
    "leaf": (96, 148, 52, 255),
    "leaf_light": (134, 180, 76, 255),
    "leaf_dark": (70, 114, 40, 255),
    "blush": (243, 204, 196, 255),
    "shadow": (60, 50, 40, 40),
    "spark": (255, 214, 120, 255),
}

FRAME_MS = {
    "idle": 150,
    "type": 85,
    "commit": 90,
    "happy": 110,
    "sleep": 260,
}

COUNTS = {
    "idle": 10,
    "type": 8,
    "commit": 8,
    "happy": 8,
    "sleep": 10,
}


def sc(value):
    return value * SS


def box(x0, y0, x1, y1):
    return (sc(x0), sc(y0), sc(x1), sc(y1))


def ellipse(draw, x0, y0, x1, y1, fill=None, outline=None, width=0):
    draw.ellipse(box(x0, y0, x1, y1), fill=fill, outline=outline,
                 width=max(1, int(sc(width))) if width else 0)


def quad(p0, p1, p2, steps):
    points = []
    for index in range(steps + 1):
        t = index / steps
        x = (1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t ** 2 * p2[0]
        y = (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t ** 2 * p2[1]
        points.append((sc(x), sc(y)))
    return points


def stroke(draw, points, fill, width):
    draw.line(points, fill=fill, width=int(sc(width)), joint="curve")
    for x, y in (points[0], points[-1]):
        r = width / 2
        draw.ellipse((x - sc(r), y - sc(r), x + sc(r), y + sc(r)), fill=fill)


def paw(draw, cx, cy, dy, fill, shade, outline, lift=False):
    ellipse(draw, cx - 9, cy - 7 + dy, cx + 9, cy + 7 + dy,
            fill=shade, outline=outline, width=0.8)
    ellipse(draw, cx - 8, cy - 6.5 + dy, cx + 8.5, cy + 4.5 + dy, fill=fill)
    # Toe separation keeps the paw readable against the cream belly.
    for offset in (-2.6, 2.6):
        draw.line([(sc(cx + offset), sc(cy + 0.5 + dy)),
                   (sc(cx + offset), sc(cy + 5 + dy))],
                  fill=outline, width=max(1, int(sc(0.8))))
    if lift:
        # Two short motion arcs beside a tapping paw.
        for offset in (-7, 1):
            draw.arc(box(cx + offset, cy - 13 + dy, cx + offset + 8, cy - 6 + dy),
                     start=200, end=340, fill=outline,
                     width=max(1, int(sc(0.9))))


def eye(draw, cx, cy, kind):
    if kind == "open":
        ellipse(draw, cx - 5, cy - 6.5, cx + 5, cy + 6.5,
                fill=PALETTE["eye"], outline=PALETTE["eye_dark"], width=0.9)
        ellipse(draw, cx - 1.9, cy - 4.6, cx + 1.9, cy + 4.6,
                fill=PALETTE["eye_dark"])
        ellipse(draw, cx - 3.4, cy - 4.8, cx - 1.2, cy - 2.6,
                fill=(255, 255, 255, 255))
    elif kind == "closed":
        draw.arc(box(cx - 5.5, cy - 3.5, cx + 5.5, cy + 4),
                 start=200, end=340, fill=PALETTE["eye_dark"],
                 width=max(1, int(sc(1.4))))
    elif kind == "happy":
        draw.arc(box(cx - 5.5, cy - 4, cx + 5.5, cy + 3),
                 start=200, end=340, fill=PALETTE["eye_dark"],
                 width=max(1, int(sc(1.6))))


def sparkle(draw, cx, cy, size):
    color = PALETTE["spark"]
    draw.polygon([(sc(cx), sc(cy - size)), (sc(cx + size * 0.35), sc(cy)),
                  (sc(cx), sc(cy + size)), (sc(cx - size * 0.35), sc(cy))],
                 fill=color)
    draw.polygon([(sc(cx - size), sc(cy)), (sc(cx), sc(cy - size * 0.35)),
                  (sc(cx + size), sc(cy)), (sc(cx), sc(cy + size * 0.35))],
                 fill=color)


def draw_cat(*, body_dy=0.0, head_dy=0.0, tail=0.0, eyes="open",
             mouth="smile", paw_l=0.0, paw_r=0.0, blush=0,
             zzz=0.0, spark=0, ear_dy=0.0):
    image = Image.new("RGBA", (CANVAS * SS, CANVAS * SS), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    fur = PALETTE["fur"]
    shade = PALETTE["fur_shade"]
    line = PALETTE["outline"]

    # Ground shadow stays put while the body breathes.
    ellipse(draw, 27, 109, 101, 123, fill=PALETTE["shadow"])

    # Tail: a thick quadratic curve whose tip swishes with `tail`.
    base = (86, 103 + body_dy)
    tip = (109, 86 + body_dy + tail * 10)
    control = (112, 101 + body_dy + tail * 4)
    points = quad(base, control, tip, 14)
    stroke(draw, points, line, 11.5)
    stroke(draw, points, fur, 9.5)
    ellipse(draw, 104, 82 + body_dy + tail * 10, 114, 92 + body_dy + tail * 10,
            fill=PALETTE["belly"])

    # Body and belly.
    ellipse(draw, 34, 64 + body_dy, 94, 118 + body_dy,
            fill=fur, outline=line, width=0.9)
    ellipse(draw, 45, 84 + body_dy, 83, 116 + body_dy, fill=PALETTE["belly"])

    # Hind paws (behind the front ones, slightly wider).
    ellipse(draw, 30, 105 + body_dy, 48, 117 + body_dy,
            fill=shade, outline=line, width=0.8)
    ellipse(draw, 80, 105 + body_dy, 98, 117 + body_dy,
            fill=shade, outline=line, width=0.8)

    # Front paws: negative dy lifts the paw for a typing tap.
    paw(draw, 50, 106, body_dy + paw_l, fur, shade, line, lift=paw_l < -1)
    paw(draw, 78, 106, body_dy + paw_r, fur, shade, line, lift=paw_r < -1)

    # Ears first, then the head covers their bases.
    head_cy = 55 + head_dy
    ear_dy = ear_dy
    left_ear = [(43, 40 + ear_dy), (37, 17 + ear_dy), (59, 32 + ear_dy)]
    right_ear = [(85, 40 + ear_dy), (91, 17 + ear_dy), (69, 32 + ear_dy)]
    for points, inner in (
        (left_ear, [(44, 37 + ear_dy), (41, 23 + ear_dy), (55, 32 + ear_dy)]),
        (right_ear, [(84, 37 + ear_dy), (87, 23 + ear_dy), (73, 32 + ear_dy)]),
    ):
        draw.polygon([(sc(x), sc(y)) for x, y in points], fill=line)
        inner_points = [(sc(x), sc(y)) for x, y in inner]
        draw.polygon(inner_points, fill=PALETTE["ear"])

    ellipse(draw, 38, head_cy - 26, 90, head_cy + 27,
            fill=fur, outline=line, width=0.9)
    # Forehead shading for a bit of volume.
    ellipse(draw, 46, head_cy - 24, 82, head_cy - 6,
            fill=(253, 244, 227, 255))

    # Leaf accessory on the right ear.
    leaf_x = 84
    leaf_y = 30 + ear_dy
    draw.polygon([(sc(leaf_x), sc(leaf_y)),
                  (sc(leaf_x + 9), sc(leaf_y - 10)),
                  (sc(leaf_x + 13), sc(leaf_y - 2)),
                  (sc(leaf_x + 5), sc(leaf_y + 5))],
                 fill=PALETTE["leaf"])
    draw.line([(sc(leaf_x + 1), sc(leaf_y + 1)),
               (sc(leaf_x + 10), sc(leaf_y - 6))],
              fill=PALETTE["leaf_dark"], width=max(1, int(sc(1))))
    ellipse(draw, leaf_x + 5, leaf_y - 7, leaf_x + 10, leaf_y - 2,
            fill=PALETTE["leaf_light"])

    # Eyes, muzzle, nose, mouth.
    eye(draw, 53, head_cy + 1, eyes)
    eye(draw, 75, head_cy + 1, eyes)
    ellipse(draw, 55, head_cy + 6, 73, head_cy + 17,
            fill=PALETTE["belly"])
    draw.polygon([(sc(61), sc(head_cy + 8)), (sc(67), sc(head_cy + 8)),
                  (sc(64), sc(head_cy + 12))], fill=PALETTE["nose"])
    if mouth == "smile":
        draw.arc(box(59.5, head_cy + 10, 64.5, head_cy + 16),
                 start=20 * 16, end=160 * 16, fill=PALETTE["mouth"],
                 width=max(1, int(sc(1.1))))
        draw.arc(box(63.5, head_cy + 10, 68.5, head_cy + 16),
                 start=20 * 16, end=160 * 16, fill=PALETTE["mouth"],
                 width=max(1, int(sc(1.1))))
    else:  # singing / talking
        ellipse(draw, 61, head_cy + 10, 67, head_cy + 16,
                fill=(120, 74, 74, 255))
        ellipse(draw, 62.5, head_cy + 13, 65.5, head_cy + 16,
                fill=(230, 140, 150, 255))

    # Whiskers.
    for side in (-1, 1):
        origin_x = 64 + side * 10
        for index in range(3):
            length = 12 - abs(index - 1) * 2
            draw.line([(sc(origin_x), sc(head_cy + 12 + index * 1.6)),
                       (sc(origin_x + side * length),
                        sc(head_cy + 8 + index * 4))],
                      fill=line, width=max(1, int(sc(0.8))))

    if blush:
        ellipse(draw, 44, head_cy + 8, 51, head_cy + 13,
                fill=PALETTE["blush"])
        ellipse(draw, 77, head_cy + 8, 84, head_cy + 13,
                fill=PALETTE["blush"])

    if zzz > 0:
        for index in range(3):
            size = 8 + index * 3
            x = 96 + index * 5
            y = 30 - (zzz * 14) % 20 - index * 9
            draw.text((sc(x), sc(y)), "Z", font=FONT,
                      fill=(120 + index * 30, 140 + index * 30, 158 + index * 30, 255))

    if spark:
        sparkle(draw, 100, 30, 5)
        sparkle(draw, 24, 46, 4)
        sparkle(draw, 100, 58, 3)

    return image.resize((CANVAS, CANVAS), Image.LANCZOS)


def build_frames():
    frames = {}
    phases = {}
    for index in range(COUNTS["idle"]):
        angle = 2 * math.pi * index / COUNTS["idle"]
        frames[("idle", index)] = draw_cat(
            body_dy=round(0.9 * math.sin(angle), 2),
            tail=0.25 * math.sin(angle + math.pi / 3),
            eyes="closed" if index in (7, 8) else "open",
            ear_dy=round(0.5 * math.sin(angle), 2),
        )

    for index in range(COUNTS["type"]):
        # One paw clearly lifted per half of the loop: a readable tap, not a
        # subtle sine the eye cannot follow at 85 ms per frame.
        step = index % 4
        lift = (8, 5, 2, 0)[step]
        left = -lift if index < 4 else 0
        right = -lift if index >= 4 else 0
        frames[("type", index)] = draw_cat(
            body_dy=round(-0.8 * lift / 8, 2),
            head_dy=round(-0.4 * lift / 8, 2),
            tail=0.15 * math.sin(2 * math.pi * index / COUNTS["type"]),
            paw_l=left, paw_r=right,
            eyes="open", mouth="talk" if index % 4 < 2 else "smile",
        )

    for index in range(COUNTS["commit"]):
        angle = 2 * math.pi * index / COUNTS["commit"]
        frames[("commit", index)] = draw_cat(
            body_dy=round(-1.2 * math.sin(angle / 2), 2),
            tail=0.55 * math.sin(angle),
            eyes="happy" if index >= 2 else "open",
            mouth="talk" if index < 4 else "smile",
            spark=1 if index in (1, 2, 3) else 0,
        )

    for index in range(COUNTS["happy"]):
        angle = 2 * math.pi * index / COUNTS["happy"]
        frames[("happy", index)] = draw_cat(
            body_dy=round(-1.8 * abs(math.sin(angle)), 2),
            head_dy=round(-0.8 * abs(math.sin(angle)), 2),
            tail=0.6 * math.sin(angle * 2),
            eyes="happy", blush=1,
            mouth="talk" if index % 4 == 0 else "smile",
            ear_dy=round(-1.2 * abs(math.sin(angle)), 2),
        )

    for index in range(COUNTS["sleep"]):
        frames[("sleep", index)] = draw_cat(
            body_dy=4.5, head_dy=2.0, tail=-0.1,
            eyes="closed", mouth="smile", ear_dy=1.4,
            zzz=1 + index / COUNTS["sleep"] * 2,
        )
    return frames, phases


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    # Remove stale frames so a state shrinking does not leave orphans behind.
    for old in OUT.glob("*.png"):
        old.unlink()
    frames, _ = build_frames()
    for (state, index), image in sorted(frames.items()):
        image.save(OUT / ("%s_%02d.png" % (state, index)))
    meta = {
        "name": "梧小喵",
        "canvas": CANVAS,
        "anchor": "bottom-center",
        "frame_ms": FRAME_MS,
        "frames": COUNTS,
    }
    (OUT / "meta.json").write_text(
        json.dumps(meta, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("已生成 %d 帧 -> %s" % (len(frames), OUT))


if __name__ == "__main__":
    main()
