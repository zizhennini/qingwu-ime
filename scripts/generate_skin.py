#!/usr/bin/env python3
# 改编自 qingjian-team/qingjian 的 apps/linux/fcitx4/skin/generate.py；
# 本文件沿用其上游许可证 GPL-3.0-or-later（整体项目仍为 GPL-3.0-only，见 LICENSE）。
"""生成青梧输入法的 Fcitx4 classic-ui 皮肤：fcitx_skin.conf 与背景/图标图片。

Fcitx4 的候选窗由 classic-ui 绘制，皮肤从 /usr/share/fcitx/skin/<id>/fcitx_skin.conf 读。
本脚本改编自 qingjian-team/qingjian 仓库的 apps/linux/fcitx4/skin/generate.py。
早期五套皮肤沿用青简（qingjian）的调色板、字号与边距，但候选窗、菜单、翻页
箭头和托盘/主栏图标全部由本脚本重绘（柔和竖向渐变、主题色细线与折角箭头），
不再引用青简、知意或其它上游的任何 PNG。皮肤 id 统一加 qingwu- 前缀，避免与
青简官方 qingjian-fcitx4 包的文件冲突。

生成产物直接提交在 data/skins/，构建期不需要运行本脚本。再生成需要
Python Pillow >= 8.2（rounded_rectangle）：

    python3 scripts/generate_skin.py

早期五套皮肤：简白（白底黑字）、深黑（黑底白字）、青简绿、青简橙、青简蓝。
2026-12 加入三套青梧专属主题：墨玉（暗色渐变的旗舰主题）、流光、竹影。
2026-12 又加入四套带图形元素的青梧专属主题：键猫（键帽/猫爪，向 BongoCat
致意）、星港（夜空星点与天际线）、苔原（苔绿与蕨叶）、樱雾（浅粉与花瓣）。
所有图形均由 Pillow 原创绘制，不引用第三方主题或 BongoCat 模型素材。
可只重建指定主题，避免无关 PNG 因 Pillow 版本差异产生噪声：

    python3 scripts/generate_skin.py qingwu-keycat qingwu-starport \\
        qingwu-moss qingwu-sakura
"""
import random
import shutil
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = ROOT / "data" / "skins"

# 简白 / 深黑：与 qingjian crates/qingjian-render/themes/qingjian/theme.json 的
# surface、text 对齐
LIGHT = {
    "surface": (255, 255, 255),
    "text": (40, 40, 40),
    "gloss": (90, 90, 90),
    "faint": (130, 130, 130),
    "fresh": (255, 141, 40),
    "cloud": (0, 195, 208),
    "accent": (148, 190, 82),
}
DARK = {
    "surface": (30, 30, 30),
    "text": (235, 235, 235),
    "gloss": (200, 200, 200),
    "faint": (140, 140, 140),
    "fresh": (255, 146, 48),
    "cloud": (0, 210, 224),
    "accent": (51, 111, 51),
}
# 青简绿：原主题的 accent #94be52 铺成淡绿底，文字转深绿
GREEN = {
    "surface": (238, 245, 226),
    "text": (34, 51, 15),
    "gloss": (74, 97, 43),
    "faint": (122, 143, 96),
    "fresh": (224, 106, 10),
    "cloud": (0, 145, 130),
    "accent": (123, 168, 62),
}
# 青简橙：暖橙底，首候选加深成橙红
ORANGE = {
    "surface": (255, 244, 232),
    "text": (74, 43, 16),
    "gloss": (122, 82, 43),
    "faint": (168, 128, 90),
    "fresh": (240, 96, 16),
    "cloud": (0, 145, 150),
    "accent": (226, 122, 44),
}
# 青简蓝：晴蓝底，首候选与强调都用蓝
BLUE = {
    "surface": (238, 245, 255),
    "text": (22, 50, 79),
    "gloss": (58, 88, 120),
    "faint": (120, 150, 180),
    "fresh": (22, 119, 255),
    "cloud": (0, 150, 190),
    "accent": (47, 111, 237),
}

# ---- 青梧专属配色（2026-12 新增） --------------------------------------
# 墨玉：深墨青底 + 玉色强调，专为青梧设计的暗色主题。
INK_JADE = {
    "surface": (24, 37, 38),
    "text": (226, 239, 233),
    "gloss": (158, 190, 178),
    "faint": (112, 145, 133),
    "fresh": (99, 226, 173),
    "cloud": (126, 198, 231),
    "accent": (79, 191, 148),
}
# 流光：淡青到淡蓝的浅色渐变，强调色取青绿。
LIUGUANG = {
    "surface": (237, 248, 250),
    "text": (22, 54, 61),
    "gloss": (60, 98, 106),
    "faint": (128, 163, 170),
    # 首候选在 #cdeeea 高亮底上需 ≥4.5:1，收深一档
    "fresh": (0, 109, 100),
    "cloud": (32, 120, 190),
    "accent": (0, 168, 150),
}
# 竹影：暖白到浅竹绿的浅色渐变，强调色取竹青。
ZHUYING = {
    "surface": (243, 247, 234),
    "text": (42, 61, 33),
    "gloss": (85, 108, 66),
    "faint": (140, 158, 118),
    # 首候选在 #deebc6 高亮底上需 ≥4.5:1，收深一档
    "fresh": (66, 100, 26),
    "cloud": (0, 145, 130),
    "accent": (96, 148, 52),
}

# ---- 青梧专属图形主题（2026-12 新增） --------------------------------
# 键猫：暖奶油底 + 键盘键帽顶栏 + 猫爪。向 BongoCat 的「猫在打字」
# 概念致意，但图形全部由本脚本原创绘制，不使用其模型或美术资源。
KEYCAT = {
    "surface": (255, 247, 237),
    "text": (61, 42, 30),
    "gloss": (110, 80, 60),
    "faint": (134, 102, 80),
    # 首候选在 #ffe7ce 高亮底上需 ≥4.5:1
    "fresh": (170, 58, 16),
    "cloud": (13, 110, 115),
    "accent": (234, 88, 12),
}
# 星港：深蓝夜空 + 霓虹青紫 + 城市天际线，夜色灵感来自 Tokyo Night。
STARPORT = {
    "surface": (23, 27, 46),
    "text": (224, 231, 255),
    "gloss": (174, 185, 224),
    "faint": (126, 139, 180),
    "fresh": (125, 207, 255),
    "cloud": (187, 154, 247),
    "accent": (122, 162, 247),
}
# 苔原：苔绿暗色 + 琥珀强调 + 蕨叶，暖绿灵感来自 Everforest。
MOSS = {
    "surface": (43, 51, 46),
    "text": (237, 232, 213),
    "gloss": (196, 192, 170),
    "faint": (158, 160, 138),
    "fresh": (224, 176, 96),
    "cloud": (127, 181, 168),
    "accent": (167, 192, 120),
}
# 樱雾：浅粉晨雾 + 樱花花瓣 + 玫红强调，柔和色感参考 Catppuccin / Rosé Pine。
SAKURA = {
    "surface": (255, 242, 246),
    "text": (74, 43, 58),
    "gloss": (120, 84, 101),
    "faint": (140, 102, 118),
    "fresh": (176, 52, 96),
    "cloud": (30, 122, 122),
    "accent": (194, 78, 120),
}

SKINS = (
    # id, 中文名, 描述, 调色板, 可选样式（渐变起止色 / 箭头颜色）
    ("qingwu-qingjian-light", "青梧简白", "白底黑字（青简浅色配色）", LIGHT),
    ("qingwu-qingjian-dark", "青梧深黑", "黑底白字（青简深色配色）", DARK),
    ("qingwu-qingjian", "青梧青简绿", "青简绿：淡绿底、深绿字", GREEN),
    ("qingwu-qingjian-orange", "青梧青简橙", "暖橙底、深棕字", ORANGE),
    ("qingwu-qingjian-blue", "青梧青简蓝", "晴蓝底、深蓝字", BLUE),
    # 青梧专属：旗舰暗色主题用墨青到墨黑的渐变，其余两套用浅色渐变。
    ("qingwu", "青梧墨玉", "青梧专属：墨青渐变底、玉色首候选",
     INK_JADE, {"gradient": ((38, 57, 57), (16, 26, 28)),
                "arrow": INK_JADE["fresh"],
                "accent_line": INK_JADE["fresh"],
                "author": "青梧输入法"}),
    ("qingwu-liuguang", "青梧流光", "青梧专属：淡青流光渐变、青绿强调",
     LIUGUANG, {"gradient": ((232, 250, 252), (222, 238, 252)),
                "arrow": LIUGUANG["accent"],
                "accent_line": LIUGUANG["accent"],
                "author": "青梧输入法"}),
    ("qingwu-zhuying", "青梧竹影", "青梧专属：暖白竹影渐变、竹青强调",
     ZHUYING, {"gradient": ((248, 250, 240), (229, 239, 215)),
               "arrow": ZHUYING["accent"],
               "accent_line": ZHUYING["accent"],
               "author": "青梧输入法"}),
    # 四套带原创图形的主题：键帽/猫爪、星点/天际线、蕨叶、花瓣。
    ("qingwu-keycat", "青梧键猫", "青梧专属：奶油底、键帽顶栏与猫爪",
     KEYCAT, {"width": 800, "margin_y": 16, "arrow_y": 20,
              "gradient": ((255, 251, 244), (255, 235, 214)),
              "arrow": (194, 65, 12),
              "accent_line": (249, 168, 92),
              "top_keys": ((249, 115, 22), (245, 158, 11), (13, 148, 136),
                           (251, 146, 60), (217, 119, 6)),
              "paws": (234, 88, 12, 64),
              "logo": "cat",
              "author": "青梧输入法"}),
    ("qingwu-starport", "青梧星港", "青梧专属：深蓝夜空、霓虹星点与天际线",
     STARPORT, {"width": 800, "margin_y": 16, "arrow_y": 20,
                "gradient": ((28, 34, 58), (13, 16, 30)),
                "arrow": STARPORT["fresh"],
                "accent_line": STARPORT["fresh"],
                "accent_line2": STARPORT["cloud"],
                "stars": ((125, 207, 255, 92), (187, 154, 247, 78),
                          (224, 231, 255, 64)),
                "skyline": (8, 11, 22, 110),
                "author": "青梧输入法"}),
    ("qingwu-moss", "青梧苔原", "青梧专属：苔绿暗色、琥珀强调与蕨叶",
     MOSS, {"width": 800, "margin_y": 16, "arrow_y": 20,
            "gradient": ((52, 62, 55), (27, 33, 29)),
            "arrow": MOSS["fresh"],
            "accent_line": MOSS["accent"],
            "top_dashes": (224, 176, 96, 150),
            "leaves": (127, 181, 168, 86),
            "author": "青梧输入法"}),
    ("qingwu-sakura", "青梧樱雾", "青梧专属：浅粉晨雾、花瓣与玫红强调",
     SAKURA, {"width": 800, "margin_y": 16, "arrow_y": 20,
              "gradient": ((255, 250, 252), (252, 231, 240)),
              "arrow": SAKURA["fresh"],
              "accent_line": SAKURA["accent"],
              "petals": (219, 112, 147, 80),
              "author": "青梧输入法"}),
)

SKIN_CONF = """[SkinInfo]
Name={name}
Version=1
Author={author}
Desc={desc}

[SkinFont]
FontSize={font_size}
MenuFontSize=13
RespectDPI=True
TipColor={gloss}
InputColor={text}
IndexColor={faint}
FirstCandColor={fresh}
UserPhraseColor={cloud}
CodeColor={text}
OtherColor={text}
ActiveMenuColor={on_accent}
InactiveMenuColor={gloss}

[SkinMainBar]
BackImg=bar.png
Logo=logo.png
Eng=en.png
Active=cn.png
MarginLeft=4
MarginRight=4
MarginTop=4
MarginBottom=4
UseCustomTextIconColor=True
ActiveTextIconColor={accent}
InactiveTextIconColor={faint}

[SkinInputBar]
BackImg=input.png
MarginLeft=12
MarginRight=12
MarginTop={margin_top}
MarginBottom={margin_bottom}
CursorColor={fresh}
InputPos=0
OutputPos=0
BackArrow=prev.png
ForwardArrow=next.png
BackArrowX=10
BackArrowY={arrow_y}
ForwardArrowX=6
ForwardArrowY={arrow_y}

[SkinTrayIcon]
Active=active.png
Inactive=inactive.png

[SkinMenu]
BackImg=menu.png
MarginLeft=8
MarginRight=8
MarginTop=6
MarginBottom=6
ActiveColor={accent}
LineColor={faint}

[SkinKeyboard]
KeyColor={accent}
"""


def rgb(color):
    return " ".join(str(c) for c in color)


def luminance(color):
    r, g, b = (c / 255 for c in color[:3])
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def shade(color, amount):
    """Lighten (amount > 0) or darken a colour without leaving 0..255."""
    return tuple(max(0, min(255, round(c + 255 * amount))) for c in color[:3])


def qingjian_style(palette):
    """Artwork for the five Qingjian-palette skins.

    The palettes and the fcitx_skin.conf template follow Qingjian, but every
    image is drawn here: a soft vertical shade, an accent hairline and chevron
    page arrows. That keeps the Qingjian colour identity while no PNG is a copy
    of the upstream (or Zhiyi) artwork.
    """
    return {
        "gradient": (shade(palette["surface"], 0.025),
                     shade(palette["surface"], -0.025)),
        "arrow": palette["faint"],
        "accent_line": (palette["accent"] if luminance(palette["surface"]) > 0.5
                        else palette["faint"]),
        "arrow_chevron": True,
        "author": "青梧输入法",
    }


def border_for(palette):
    # 浅底用淡黑边，深底用淡白边
    return (0, 0, 0, 26) if luminance(palette["surface"]) > 0.5 else (255, 255, 255, 34)


def rounded(size, fill, radius, border=None):
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle(
        (0, 0, size[0] - 1, size[1] - 1), radius=radius, fill=fill, outline=border, width=1
    )
    return image


def gradient(size, top, bottom, radius, border=None):
    """Vertical gradient clipped to a rounded rectangle (9-patch friendly)."""
    width, height = size
    strip = Image.new("RGB", (1, height))
    pixels = strip.load()
    for y in range(height):
        t = y / (height - 1) if height > 1 else 0.0
        pixels[0, y] = tuple(
            round(top[i] + (bottom[i] - top[i]) * t) for i in range(3)
        )
    body = strip.resize(size)
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        (0, 0, width - 1, height - 1), radius=radius, fill=255
    )
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    image.paste(body, (0, 0), mask)
    if border is not None:
        ImageDraw.Draw(image).rounded_rectangle(
            (0, 0, width - 1, height - 1), radius=radius, outline=border, width=1
        )
    return image


# ---- 原创图形元素 ----------------------------------------------------
# 图形主题使用 800x100 的背景源图：9-patch 只横向缩放中段，图形宽度与间距
# 按比例轻微变化，键帽、猫爪、星点、花瓣不会被拉成难以辨认的细长条。

def _key_row(draw, size, colors, y=4, height=9, width=15, gap=4):
    """Top edge: a row of keycaps in the theme's accent colors."""
    x, index = 3, 0
    while x < size[0] - 2:
        w = width + (5 if index % 4 == 3 else 0)
        draw.rounded_rectangle(
            (x, y, x + w - 1, y + height - 1), radius=3,
            fill=colors[index % len(colors)] + (225,)
        )
        draw.line((x + 2, y + 1, x + w - 3, y + 1),
                  fill=(255, 255, 255, 70), width=1)
        x += w + gap
        index += 1


def _paw_row(draw, size, color, y):
    """Repeated paws along the bottom edge; a wide source keeps them round."""
    for cx in range(16, size[0] - 10, 44):
        draw.ellipse((cx - 4, y, cx + 4, y + 6), fill=color)
        for dx in (-5, 0, 5):
            draw.ellipse((cx + dx - 2, y - 4, cx + dx + 2, y), fill=color)


def _stars(draw, size, colors, count=None):
    """Stars along the top edge; a wide source image keeps them point-like."""
    rng = random.Random(7)
    count = count or max(8, size[0] // 28)
    for index in range(count):
        x = rng.randint(4, size[0] - 4)
        y = rng.randint(3, 13)
        r = 1 if index % 4 else 2
        draw.ellipse((x - r, y - r, x + r, y + r),
                     fill=colors[index % len(colors)])


def _skyline(draw, size, color):
    rng = random.Random(11)
    x, floor = 0, size[1] - 1
    while x < size[0]:
        w = rng.randint(7, 16)
        h = rng.randint(5, 13)
        draw.rectangle((x, floor - h, x + w - 1, floor), fill=color)
        if rng.random() < 0.45:
            draw.rectangle((x + 2, floor - h - 3, x + 3, floor - h - 1),
                           fill=color)
        x += w + rng.randint(1, 4)


def _dashes(draw, size, color, y=6):
    x = 6
    while x < size[0] - 8:
        draw.rounded_rectangle((x, y, x + 10, y + 2), radius=1, fill=color)
        x += 16


def _leaves(draw, size, color):
    """Small fern sprigs inside the top-right and bottom-left corners."""
    for ox, oy, dx, dy in ((size[0] - 2, 1, -1, 1),
                           (2, size[1] - 2, 1, -1)):
        draw.line((ox, oy, ox + dx * 12, oy + dy * 12), fill=color, width=1)
        for i in range(1, 4):
            x, y = ox + dx * i * 3, oy + dy * i * 3
            draw.ellipse((x - 2, y - 1, x + 2, y + 1), fill=color)


def _petals(draw, size, color, count=None):
    """Petals along the top and bottom edges; wide source keeps their shape."""
    rng = random.Random(3)
    count = count or max(8, size[0] // 42)
    for index in range(count):
        x = rng.randint(5, size[0] - 5)
        y = rng.randint(4, 13) if index % 2 else rng.randint(size[1] - 13,
                                                            size[1] - 4)
        r = rng.choice((3, 4))
        draw.ellipse((x - r, y - 1, x + r, y + 1), fill=color)


def _accent_line(image, size, radius, style):
    line = (style or {}).get("accent_line")
    if not line:
        return
    draw = ImageDraw.Draw(image)
    x0, x1 = radius + 2, size[0] - radius - 3
    second = (style or {}).get("accent_line2")
    if second:
        mid = (x0 + x1) // 2
        draw.line((x0, 1, mid, 1), fill=line + (210,), width=1)
        draw.line((mid + 1, 1, x1, 1), fill=second + (210,), width=1)
    else:
        draw.line((x0, 1, x1, 1), fill=line + (200,), width=1)


def surface_image(size, radius, palette, style, kind="input"):
    border = border_for(palette)
    if style and style.get("gradient"):
        image = gradient(size, style["gradient"][0], style["gradient"][1],
                         radius, border)
    else:
        image = rounded(size, palette["surface"] + (255,), radius, border)

    decor = kind == "input" and any(
        (style or {}).get(key) for key in
        ("top_keys", "top_dashes", "stars", "skyline", "leaves", "petals",
         "paws"))

    # 键帽顶栏本身就占满顶边，不再叠加一条强调线。
    if not (decor and style.get("top_keys")):
        _accent_line(image, size, radius, style or {})

    if decor:
        layer = Image.new("RGBA", size, (0, 0, 0, 0))
        draw = ImageDraw.Draw(layer)
        if style.get("top_keys"):
            _key_row(draw, size, style["top_keys"])
        if style.get("top_dashes"):
            _dashes(draw, size, style["top_dashes"])
        if style.get("stars"):
            _stars(draw, size, style["stars"])
        if style.get("skyline"):
            _skyline(draw, size, style["skyline"])
        if style.get("leaves"):
            _leaves(draw, size, style["leaves"])
        if style.get("petals"):
            _petals(draw, size, style["petals"])
        if style.get("paws"):
            _paw_row(draw, size, style["paws"], size[1] - 13)
        mask = Image.new("L", size, 0)
        ImageDraw.Draw(mask).rounded_rectangle(
            (0, 0, size[0] - 1, size[1] - 1), radius=radius, fill=255
        )
        layer.putalpha(ImageChops.multiply(layer.getchannel("A"), mask))
        image.alpha_composite(layer)
        if border is not None:
            ImageDraw.Draw(image).rounded_rectangle(
                (0, 0, size[0] - 1, size[1] - 1), radius=radius,
                outline=border, width=1
            )
    return image


def tray_icon(size, color):
    # 原脚本把青简的竹简图标染成单色；移植版改用「青」字图标，不引用
    # qingjian 仓库的美术资源。字体不可用时与 text_icon 一样退到内置位图字体。
    return text_icon(size, "青", color)


def cat_icon(size, color, eye_color=(255, 255, 255, 235)):
    """主栏 logo：猫头剪影。键猫主题专用，向 BongoCat 致意。"""
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    w, h = size
    draw.polygon(
        ((w * 0.17, h * 0.40), (w * 0.26, h * 0.08), (w * 0.49, h * 0.27)),
        fill=color)
    draw.polygon(
        ((w * 0.83, h * 0.40), (w * 0.74, h * 0.08), (w * 0.51, h * 0.27)),
        fill=color)
    draw.ellipse((w * 0.10, h * 0.22, w * 0.90, h * 0.95), fill=color)
    for cx in (w * 0.36, w * 0.64):
        draw.ellipse((cx - w * 0.055, h * 0.50,
                      cx + w * 0.055, h * 0.61), fill=eye_color)
    draw.polygon(
        ((w * 0.44, h * 0.70), (w * 0.56, h * 0.70), (w * 0.50, h * 0.78)),
        fill=eye_color)
    return image


def text_icon(size, text, color, font_size=None, stroke_width=0, stroke_fill=None):
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    fonts = [
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    ]
    font = None
    for path in fonts:
        if Path(path).is_file():
            try:
                font = ImageFont.truetype(path, font_size or int(size[1] * 0.78))
                break
            except OSError:
                continue
    if font is None:
        font = ImageFont.load_default()
    box = draw.textbbox((0, 0), text, font=font)
    draw.text(
        ((size[0] - (box[2] - box[0])) / 2 - box[0], (size[1] - (box[3] - box[1])) / 2 - box[1]),
        text,
        font=font,
        fill=color,
        stroke_width=stroke_width,
        stroke_fill=stroke_fill,
    )
    return image


def arrow(size, direction, color, chevron=False):
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    w, h = size
    if chevron:
        # A thin chevron instead of Qingjian's filled triangle, so the page
        # buttons are visibly Qingwu's own drawing.
        if direction == "left":
            points = [(w - 2, 1), (1, h // 2), (w - 2, h - 2)]
        else:
            points = [(1, 1), (w - 2, h // 2), (1, h - 2)]
        draw.line(points, fill=color, width=2, joint="curve")
    else:
        if direction == "left":
            points = [(w - 1, 0), (0, h // 2), (w - 1, h - 1)]
        else:
            points = [(0, 0), (w - 1, h // 2), (0, h - 1)]
        draw.polygon(points, fill=color)
    return image


def build(skin_id, name, desc, palette, style=None, font_size=16):
    out = OUT / skin_id
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    input_size = ((style or {}).get("width", 200), 100)
    surface_image(input_size, 12, palette, style).save(out / "input.png")
    surface_image((200, 40), 10, palette, style, "bar").save(out / "bar.png")
    surface_image((200, 40), 10, palette, style, "menu").save(out / "menu.png")
    tray_icon((22, 22), palette["text"]).save(out / "active.png")
    tray_icon((22, 22), palette["faint"]).save(out / "inactive.png")
    if (style or {}).get("logo") == "cat":
        cat_icon((22, 22), palette["accent"]).save(out / "logo.png")
    else:
        tray_icon((22, 22), palette["text"]).save(out / "logo.png")
    text_icon((24, 24), "中", palette["text"]).save(out / "cn.png")
    text_icon((24, 24), "EN", palette["faint"], 11).save(out / "en.png")
    arrow_color = (style or {}).get("arrow", palette["faint"])
    chevron = bool((style or {}).get("arrow_chevron"))
    arrow((6, 12), "left", arrow_color, chevron).save(out / "prev.png")
    arrow((6, 12), "right", arrow_color, chevron).save(out / "next.png")

    values = {key: rgb(value) for key, value in palette.items()}
    # 菜单高亮：深色底用白字，浅色底用深字
    values["on_accent"] = "255 255 255" if luminance(palette["accent"]) < 0.6 else "40 40 40"
    values.update(name=name, desc=desc, font_size=font_size,
                  author=(style or {}).get("author", "青简"),
                  margin_top=(style or {}).get("margin_y", 8),
                  margin_bottom=(style or {}).get("margin_y", 8),
                  arrow_y=(style or {}).get("arrow_y", 12))
    (out / "fcitx_skin.conf").write_text(SKIN_CONF.format(**values), encoding="utf-8")


# ---- 青梧专属图标 ---------------------------------------------------
# 与官网 / README 的「青」字圆角徽标同一套视觉：左上青柠→右下松绿的渐变、
# 深绿字、顶部一道柔和的高光。托盘图标沿用同一枚徽标：中文态是青绿
# 「青」，英文态换成青灰「EN」，不再引用任何上游或青简的 PNG。
ICON_DIR = ROOT / "data" / "icons"
HICOLOR = ICON_DIR / "hicolor"
ICON_SIZES = (16, 22, 24, 32, 48, 64, 128, 256, 512)

TILE_GREEN = ((163, 230, 53), (34, 197, 94), (15, 118, 60))
TILE_SLATE = ((203, 213, 225), (148, 163, 184), (71, 85, 105))
INK_GREEN = (5, 46, 22)
INK_SLATE = (15, 23, 42)
TILE_RADIUS = 0.24
TILE_MARGIN = 0.018


def _icon_font(pixels):
    fonts = [
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Black.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
    ]
    for path in fonts:
        if Path(path).is_file():
            try:
                return ImageFont.truetype(path, pixels)
            except OSError:
                continue
    return ImageFont.load_default()


def _diagonal_body(size, colors):
    """对角三段渐变：左上青柠、中段翠绿、右下松绿。"""
    step = 256
    small = Image.new("RGB", (step, step))
    pixels = small.load()
    first, mid, last = colors
    for y in range(step):
        for x in range(step):
            t = (x + y) / (2 * (step - 1))
            if t < 0.55:
                k = t / 0.55
                a, b = first, mid
            else:
                k = (t - 0.55) / 0.45
                a, b = mid, last
            pixels[x, y] = tuple(round(a[i] + (b[i] - a[i]) * k)
                                 for i in range(3))
    return small.resize(size, Image.BICUBIC)


def _fit_font(text, s, max_w, max_h):
    """二分找最大的字号，让字形墨迹恰好落在 max_w × max_h 内。"""
    probe = ImageDraw.Draw(Image.new("L", (1, 1)))
    lo, hi = 1, s
    while lo < hi:
        mid = (lo + hi + 1) // 2
        box = probe.textbbox((0, 0), text, font=_icon_font(mid))
        if box[2] - box[0] <= max_w and box[3] - box[1] <= max_h:
            lo = mid
        else:
            hi = mid - 1
    return _icon_font(lo)


def qingwu_tile(size, text, colors, ink):
    """青梧的圆角方徽标：渐变底 + 顶部高光 + 居中的「青」/「EN」。"""
    scale = 16 if size[0] <= 64 else 8
    s = size[0] * scale
    edge = s * TILE_MARGIN
    box = (edge, edge, s - edge, s - edge)
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle(
        box, radius=(s - 2 * edge) * TILE_RADIUS, fill=255)

    # 画布保持不透明，最后再单独缩放蒙版当 alpha：避免透明像素把边
    # 缩出灰白毛边（直接缩放 RGBA 时常见的 halo）。
    image = _diagonal_body((s, s), colors).convert("RGBA")

    # 顶部内高光：官网徽标里那一道 inset 白色柔光
    gloss = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(gloss).rounded_rectangle(
        (edge + s * 0.03, edge + s * 0.02,
         s - edge - s * 0.03, edge + s * 0.075),
        radius=s * 0.03, fill=(255, 255, 255, 88))
    gloss = gloss.filter(ImageFilter.GaussianBlur(s * 0.014))
    image = Image.alpha_composite(image, gloss)

    font = _fit_font(text, s, s * 0.58, s * 0.60)
    draw = ImageDraw.Draw(image)
    ink_box = draw.textbbox((0, 0), text, font=font)
    x = (s - (ink_box[2] - ink_box[0])) / 2 - ink_box[0]
    y = s * 0.5 - (ink_box[3] - ink_box[1]) / 2 - ink_box[1]
    draw.text((x, y), text, font=font, fill=ink + (255,))

    icon = image.resize(size, Image.LANCZOS)
    alpha = mask.resize(size, Image.LANCZOS)
    icon.putalpha(alpha.point(lambda value: 0 if value < 6 else value))
    return icon


def write_icons():
    ICON_DIR.mkdir(parents=True, exist_ok=True)
    qingwu_tile((64, 64), "青", TILE_GREEN, INK_GREEN).save(
        ICON_DIR / "qingwu-tray-cn.png")
    qingwu_tile((64, 64), "EN", TILE_SLATE, INK_SLATE).save(
        ICON_DIR / "qingwu-tray-en.png")
    for pixels in ICON_SIZES:
        target = HICOLOR / f"{pixels}x{pixels}" / "apps"
        target.mkdir(parents=True, exist_ok=True)
        qingwu_tile((pixels, pixels), "青", TILE_GREEN, INK_GREEN).save(
            target / "qingwu.png")
    print("qingwu icons ->", sorted(
        str(p.relative_to(ICON_DIR)) for p in ICON_DIR.rglob("*.png")))

def main():
    wanted = set(sys.argv[1:])
    # --icons-only: 只重画托盘/启动器图标，不动已有皮肤 PNG
    if "--icons-only" in wanted:
        write_icons()
        return
    for item in SKINS:
        skin_id, name, desc, palette = item[:4]
        style = item[4] if len(item) > 4 else None
        if wanted and skin_id not in wanted:
            continue
        if style is None:
            style = qingjian_style(palette)
        build(skin_id, name, desc, palette, style)
        print(skin_id, name, "->", len(list((OUT / skin_id).iterdir())), "个文件")
    write_icons()


if __name__ == "__main__":
    main()
