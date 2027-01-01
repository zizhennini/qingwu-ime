#!/usr/bin/env python3
"""Convert the committed Fcitx4 Qingwu skins into Fcitx5 themes.

Reads data/skins/<id>/fcitx_skin.conf (colours, margins) plus the PNGs the same
skin directory already ships, and emits data/fcitx5-themes/<id>/theme.conf with
the assets. Committed to git like the fcitx4 skins, so building needs no Pillow.
Run from the repo root:

    python3 scripts/generate_fcitx5_themes.py

The Fcitx5 theme format maps like this:
  - skin input.png   -> [InputPanel/Background] Image=background.png
  - skin highlight.png -> [InputPanel/Highlight] and [Menu/Highlight]
    Image=highlight.png (a solid pill behind the highlighted candidate; the
    theme's own image is used because fcitx5 5.0.14 supports Image there and
    the shipped default theme already relies on it)
  - skin prev/next.png -> page buttons, menu.png -> [Menu/Background]
  - [SkinInfo] ShadowPad / PanelRadius record the transparent shadow border
    baked around each PNG, so 9-patch margins and ContentMargin are derived
    from the geometry instead of guessed from anti-aliased pixels.

Text colours are derived, not hand-tuned: the selected candidate gets whichever
of {panel text, panel surface, white, black} reads best on the pill, the
preedit uses the theme accent pushed toward black/white only when its contrast
on the panel is below 4.5, and the menu inherits the same pair. That keeps all
the shipped themes legible without a lookup table.

Copyright: GPL-3.0-only, part of the Qingwu IME Linux port.
"""
import configparser
import shutil
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SKIN_DIR = ROOT / "data" / "skins"
OUT_DIR = ROOT / "data" / "fcitx5-themes"

WHITE = (255, 255, 255)
BLACK = (0, 0, 0)

EN_NAMES = {
    "qingwu-qingjian": "Qingwu Qingjian Green",
    "qingwu-qingjian-light": "Qingwu Qingjian Light",
    "qingwu-qingjian-dark": "Qingwu Qingjian Dark",
    "qingwu-qingjian-orange": "Qingwu Qingjian Orange",
    "qingwu-qingjian-blue": "Qingwu Qingjian Blue",
    "qingwu": "Qingwu Ink Jade",
    "qingwu-liuguang": "Qingwu Flowing Light",
    "qingwu-zhuying": "Qingwu Bamboo Shade",
    "qingwu-keycat": "Qingwu Keycat",
    "qingwu-starport": "Qingwu Starport",
    "qingwu-moss": "Qingwu Moss",
    "qingwu-sakura": "Qingwu Sakura",
    "qingwu-2027": "Qingwu New Year 2027",
}


def rgb_to_hex(value: str) -> str:
    r, g, b = (int(v) for v in value.split()[:3])
    return "#{:02x}{:02x}{:02x}".format(r, g, b)


def rgba_hex(color, alpha: int) -> str:
    return "{}{:02x}".format(rgb_to_hex("%d %d %d" % color), alpha)


def parse_color(value: str):
    """fcitx4 skins store colours as "r g b", fcitx5 as "#rrggbb"; accept both."""
    value = value.strip()
    if value.startswith("#"):
        return tuple(int(value[i:i + 2], 16) for i in (1, 3, 5))
    return tuple(int(v) for v in value.split()[:3])


def _linear(channel: int) -> float:
    c = channel / 255
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def luminance(color) -> float:
    return (0.2126 * _linear(color[0]) + 0.7152 * _linear(color[1])
            + 0.0722 * _linear(color[2]))


def contrast(a, b) -> float:
    high, low = max(luminance(a), luminance(b)), min(luminance(a), luminance(b))
    return (high + 0.05) / (low + 0.05)


def mix(a, b, k):
    return tuple(round(a[i] + (b[i] - a[i]) * k) for i in range(3))


def readable(color, background, target=4.5):
    """Keep `color`, or push it toward black/white until it reads on `background`."""
    if contrast(color, background) >= target:
        return color
    toward = WHITE if luminance(background) < 0.5 else BLACK
    for step in range(1, 21):
        candidate = mix(color, toward, step / 20)
        if contrast(candidate, background) >= target:
            return candidate
    return toward


def best_text(options, background, target=4.6):
    """First theme colour that reads on `background`; white/black as last resort."""
    for color in options:
        if contrast(color, background) >= target:
            return color
    return max(options, key=lambda option: contrast(option, background))


def pill_corner(image):
    """Size of the capsule's rounded corner in the source PNG.

    The tile is drawn with hard edges (no anti-aliasing), so the first opaque
    pixel on the top row is where the arc ends; adding it back gives a corner
    that is copied 1:1 by the 9-patch instead of being stretched.
    """
    alpha = image.getchannel("A").point(lambda v: 255 if v >= 250 else 0)
    row = [alpha.getpixel((x, 0)) for x in range(image.width)]
    return row.index(255) + 1


def convert(skin_id: str) -> None:
    skin = SKIN_DIR / skin_id
    conf = configparser.ConfigParser()
    conf.read(skin / "fcitx_skin.conf", encoding="utf-8")
    info, font, menu = conf["SkinInfo"], conf["SkinFont"], conf["SkinMenu"]
    main_bar = conf["SkinMainBar"]

    out = OUT_DIR / skin_id
    out.mkdir(parents=True, exist_ok=True)
    for name, dest in (("input.png", "background.png"),
                       ("highlight.png", "highlight.png"),
                       ("prev.png", "prev.png"), ("next.png", "next.png"),
                       ("menu.png", "menu.png")):
        shutil.copy(skin / name, out / dest)

    background = Image.open(out / "background.png").convert("RGBA")
    highlight = Image.open(out / "highlight.png").convert("RGBA")
    menu_image = Image.open(out / "menu.png").convert("RGBA")
    # The skins bake a soft shadow into a transparent border; the conf records
    # that padding so ContentMargin can still measure from the visible panel.
    inset = info.getint("ShadowPad", fallback=0)
    corner = inset + info.getint("PanelRadius", fallback=12)
    corner_pill = pill_corner(highlight)

    surface = background.getpixel((background.width // 2,
                                   background.height // 2))[:3]
    menu_surface = menu_image.getpixel((menu_image.width // 2,
                                        menu_image.height // 2))[:3]
    pill = highlight.getpixel((highlight.width // 2,
                               highlight.height // 2))[:3]

    normal = readable(parse_color(font["InputColor"]), surface)
    # The skin's main-bar accent is the accent colour shared with the icons.
    accent = parse_color(main_bar["ActiveTextIconColor"])
    # 拼音串用主题强调色；对比度不够就把它加深/提亮，而不是换成灰色。
    preedit = readable(accent, surface, 4.5)
    dark = luminance(surface) < 0.45
    ink = surface if dark else normal
    selected = best_text((ink, normal, surface, WHITE, BLACK), pill)
    # fcitx5 paints this as a pango background right behind the syllable being
    # converted. Any opaque value shows as a rectangle on the gradient panel, so
    # opt out with a fully transparent colour; the accent text is the cue.
    preedit_bg = rgba_hex(surface, 0)
    separator = readable(parse_color(menu.get("LineColor", fallback="130 130 130")),
                         menu_surface, 2.2)

    desc = info.get("Desc", fallback="")
    content = (inset + 8, inset + 8, inset + 8, inset + 8)
    # Same breathing room as the candidate panel: 8px visible padding.
    menu_content = (inset + 8, inset + 8, inset + 8, inset + 8)

    theme = f"""[Metadata]
Name[zh_CN]={info['Name']}
Name={EN_NAMES[skin_id]}
Version=1
Author={info.get('Author', fallback='Qingwu IME Linux port contributors')}
Description={desc}
ScaleWithDPI=True

[InputPanel]
Font=Sans 13
NormalColor={rgb_to_hex('%d %d %d' % normal)}
HighlightColor={rgb_to_hex('%d %d %d' % preedit)}
HighlightCandidateColor={rgb_to_hex('%d %d %d' % selected)}
HighlightBackgroundColor={preedit_bg}
Spacing=4

[InputPanel/Background]
Image=background.png

[InputPanel/Background/Margin]
Left={corner}
Right={corner}
Top={corner}
Bottom={corner}

[InputPanel/Highlight]
Image=highlight.png

[InputPanel/Highlight/Margin]
Left={corner_pill}
Right={corner_pill}
Top={corner_pill}
Bottom={corner_pill}

[InputPanel/ContentMargin]
Left={content[0]}
Right={content[1]}
Top={content[2]}
Bottom={content[3]}

[InputPanel/TextMargin]
Left=8
Right=8
Top=6
Bottom=6

[InputPanel/PrevPage]
Image=prev.png

# 箭头 PNG 已在两侧留出 3px 透明边，点击区用完整 11x16；再配 ClickMargin
# 会把输入窗口的点击热区缩小到看不清（旧值 5/5/4/4 只剩 1x8）。
[InputPanel/NextPage]
Image=next.png

[Menu]
NormalColor={rgb_to_hex('%d %d %d' % normal)}
HighlightCandidateColor={rgb_to_hex('%d %d %d' % selected)}
Spacing=3

[Menu/Background]
Image=menu.png

[Menu/Background/Margin]
Left={corner}
Right={corner}
Top={corner}
Bottom={corner}

[Menu/ContentMargin]
Left={menu_content[0]}
Right={menu_content[1]}
Top={menu_content[2]}
Bottom={menu_content[3]}

[Menu/TextMargin]
Left=8
Right=8
Top=6
Bottom=6

[Menu/Highlight]
Image=highlight.png

[Menu/Highlight/Margin]
Left={corner_pill}
Right={corner_pill}
Top={corner_pill}
Bottom={corner_pill}

[Menu/Separator]
Color={rgb_to_hex('%d %d %d' % separator)}
"""
    (out / "theme.conf").write_text(theme, encoding="utf-8")
    print(f"  {skin_id}: surface=#{'%02x%02x%02x' % surface} "
          f"pill=#{'%02x%02x%02x' % pill} selected=#{'%02x%02x%02x' % selected} "
          f"preedit=#{'%02x%02x%02x' % preedit} inset={inset} corner={corner}")


def main() -> int:
    ids = sorted(p.name for p in SKIN_DIR.iterdir()
                 if (p / "fcitx_skin.conf").is_file())
    if not ids:
        print("no skins found", file=sys.stderr)
        return 1
    for skin_id in ids:
        convert(skin_id)
    print(f"themes written to {OUT_DIR}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
