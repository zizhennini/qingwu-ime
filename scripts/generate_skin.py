#!/usr/bin/env python3
# 改编自 qingjian-team/qingjian 的 apps/linux/fcitx4/skin/generate.py；
# 本文件沿用其上游许可证 GPL-3.0-or-later（整体项目仍为 GPL-3.0-only，见 LICENSE）。
"""生成青梧输入法的 Fcitx4 classic-ui 皮肤：fcitx_skin.conf 与背景/图标图片。

Fcitx4 的候选窗由 classic-ui 绘制，皮肤从 /usr/share/fcitx/skin/<id>/fcitx_skin.conf 读。
本脚本改编自 qingjian-team/qingjian 仓库的 apps/linux/fcitx4/skin/generate.py。
早期五套皮肤沿用青简（qingjian）的调色板，候选窗、菜单、翻页箭头和托盘/主栏
图标全部由本脚本重绘；2026-12 起皮肤统一换成圆角玻璃面板 + 烘焙投影 +
主题色 1px 描边 + 实色胶囊高亮，不再引用青简、知意或其它上游的任何 PNG。
皮肤 id 统一加 qingwu- 前缀，避免与青简官方 qingjian-fcitx4 包的文件冲突。

生成产物直接提交在 data/skins/，构建期不需要运行本脚本。再生成需要
Python Pillow >= 8.2（rounded_rectangle）：

    python3 scripts/generate_skin.py

早期五套皮肤：简白（白底黑字）、深黑（黑底白字）、青简绿、青简橙、青简蓝。
2026-12 加入三套青梧专属主题：墨玉（暗色渐变的旗舰主题）、流光、竹影。
2026-12 又加入四套青梧专属主题：键猫（奶油橙，向 BongoCat 致意）、星港
（深蓝夜空）、苔原（苔绿琥珀）、樱雾（浅粉玫红）。2027 新岁加入「青梧新岁」
（朱漆正红、鎏金高亮）。候选窗的个性来自配色与高亮，不再往背景里塞图层：
9-patch 会把落在拉伸区里的纹样拖成糊痕。可只重建指定主题，避免无关 PNG 因
Pillow 版本差异产生噪声：

    python3 scripts/generate_skin.py qingwu-keycat qingwu-starport \\
        qingwu-moss qingwu-sakura qingwu-2027
"""
import math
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
    # 首候选胶囊的底色；字色由 pill_colors() 按对比度自动挑选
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
    # 首候选胶囊的底色；字色由 pill_colors() 按对比度自动挑选
    "fresh": (66, 100, 26),
    "cloud": (0, 145, 130),
    "accent": (96, 148, 52),
}

# ---- 青梧专属概念主题（2026-12 新增） ------------------------------
# 四套概念主题只保留配色，背景不再放会被 9-patch 拉花或被误认成旧图形的
# 装饰；键猫额外保留一枚原创 22px 猫头 logo，向 BongoCat 的「猫在打字」
# 概念致意，不使用其模型或美术资源。
KEYCAT = {
    "surface": (255, 247, 237),
    "text": (61, 42, 30),
    "gloss": (110, 80, 60),
    "faint": (134, 102, 80),
    # 首候选胶囊的底色；字色由 pill_colors() 按对比度自动挑选
    "fresh": (170, 58, 16),
    "cloud": (13, 110, 115),
    "accent": (234, 88, 12),
}
# 星港：深蓝夜空 + 霓虹青紫，夜色灵感来自 Tokyo Night。
STARPORT = {
    "surface": (23, 27, 46),
    "text": (224, 231, 255),
    "gloss": (174, 185, 224),
    "faint": (126, 139, 180),
    "fresh": (125, 207, 255),
    "cloud": (187, 154, 247),
    "accent": (122, 162, 247),
}
# 苔原：苔绿暗色 + 琥珀强调，暖绿灵感来自 Everforest。
MOSS = {
    "surface": (43, 51, 46),
    "text": (237, 232, 213),
    "gloss": (196, 192, 170),
    "faint": (158, 160, 138),
    "fresh": (224, 176, 96),
    "cloud": (127, 181, 168),
    "accent": (167, 192, 120),
}
# 樱雾：浅粉晨雾 + 玫红强调，柔和色感参考 Catppuccin / Rosé Pine。
SAKURA = {
    "surface": (255, 242, 246),
    "text": (74, 43, 58),
    "gloss": (120, 84, 101),
    "faint": (140, 102, 118),
    "fresh": (176, 52, 96),
    "cloud": (30, 122, 122),
    "accent": (194, 78, 120),
}
# 新岁：2027 年限定朱漆正红 + 鎏金高亮，云色取一点青玉；不堆装饰纹样，
# 只靠暖调中国红与金色拉开和墨玉、星港、苔原等暗色主题的差别。底色从
# 偏棕的暗褐红改成饱满的朱漆正红，金边与暖白字保持足够对比。
NEWYEAR = {
    "surface": (104, 22, 28),
    "text": (255, 244, 232),
    "gloss": (250, 212, 176),
    "faint": (224, 174, 154),
    "fresh": (250, 198, 96),
    "cloud": (142, 228, 208),
    "accent": (255, 210, 116),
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
                "author": "青梧输入法"}),
    ("qingwu-liuguang", "青梧流光", "青梧专属：淡青流光渐变、青绿强调",
     LIUGUANG, {"gradient": ((232, 250, 252), (222, 238, 252)),
                "arrow": LIUGUANG["accent"],
                "author": "青梧输入法"}),
    ("qingwu-zhuying", "青梧竹影", "青梧专属：暖白竹影渐变、竹青强调",
     ZHUYING, {"gradient": ((248, 250, 240), (229, 239, 215)),
               "arrow": ZHUYING["accent"],
               "author": "青梧输入法"}),
    # 四套概念主题：只保留配色差异；键猫多一枚猫头 logo。
    ("qingwu-keycat", "青梧键猫", "青梧专属：奶油橙、暖调高亮",
     KEYCAT, {"gradient": ((255, 251, 244), (255, 235, 214)),
              "arrow": (194, 65, 12),
              "logo": "cat",
              "author": "青梧输入法"}),
    ("qingwu-starport", "青梧星港", "青梧专属：深蓝夜空、霓虹高亮",
     STARPORT, {"gradient": ((28, 34, 58), (13, 16, 30)),
                "arrow": STARPORT["fresh"],
                "author": "青梧输入法"}),
    ("qingwu-moss", "青梧苔原", "青梧专属：苔绿暗色、琥珀高亮",
     MOSS, {"gradient": ((52, 62, 55), (27, 33, 29)),
            "arrow": MOSS["fresh"],
            "author": "青梧输入法"}),
    ("qingwu-sakura", "青梧樱雾", "青梧专属：浅粉晨雾、玫红高亮",
     SAKURA, {"gradient": ((255, 250, 252), (252, 231, 240)),
              "arrow": SAKURA["fresh"],
              "author": "青梧输入法"}),
    # 2027 年限定：朱漆正红到深绛红渐变，金边与鎏金首候选。
    ("qingwu-2027", "青梧新岁", "青梧专属：2027 新岁朱漆正红、鎏金高亮",
     NEWYEAR, {"gradient": ((156, 30, 34), (80, 16, 22)),
               "border": (212, 164, 88),
               "arrow": NEWYEAR["fresh"],
               "author": "青梧输入法"}),
)

SKIN_CONF = """[SkinInfo]
Name={name}
Version=1
Author={author}
Desc={desc}
ShadowPad={shadow_pad}
PanelRadius={panel_radius}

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
MarginLeft={corner}
MarginRight={corner}
MarginTop={corner}
MarginBottom={corner}
UseCustomTextIconColor=True
ActiveTextIconColor={accent}
InactiveTextIconColor={faint}

[SkinInputBar]
BackImg=input.png
MarginLeft={corner}
MarginRight={corner}
MarginTop={corner}
MarginBottom={corner}
CursorColor={fresh}
InputPos=0
OutputPos=0
BackArrow=prev.png
ForwardArrow=next.png
BackArrowX=18
BackArrowY=24
ForwardArrowX=10
ForwardArrowY=24

[SkinTrayIcon]
Active=active.png
Inactive=inactive.png

[SkinMenu]
BackImg=menu.png
MarginLeft={corner}
MarginRight={corner}
MarginTop={corner}
MarginBottom={corner}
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
    image is drawn here: a soft vertical shade, a theme-tinted hairline and
    chevron page arrows. That keeps the Qingjian colour identity while no PNG
    is a copy of the upstream (or Zhiyi) artwork.
    """
    return {
        "gradient": (shade(palette["surface"], 0.025),
                     shade(palette["surface"], -0.025)),
        "arrow": palette["faint"],
        "arrow_chevron": True,
        "author": "青梧输入法",
    }


# ---- 面板绘制 -------------------------------------------------------
# 现代候选窗的三件套：圆角、烘焙投影、主题色细描边。9-patch 只拉伸中间段，
# 四角与投影是固定像素，所以圆角和阴影都落在固定角区里，窗口再宽也不会
# 被拉扁；也正因如此，背景里不再放任何会被横向拉开的装饰图形。
# 投影留白：模糊半径 5 + 下移 2 的投影在 blur 后仍会拖出尾巴。留 12px 时
# 底部 alpha 还有 3/255、左右各 1/255，会被裁成硬边；实测 15px 才让四边
# alpha 全为 0。这个值同时决定 9-patch 固定角（+圆角半径）和 fcitx5 的
# ContentMargin 基础偏移。
SHADOW_PAD = 15
SHADOW_ALPHA = 96
SHADOW_BLUR = 5
SHADOW_OFFSET = 2
PANEL_RADIUS = 12


def border_for(palette, style=None):
    # 直接取主题强调色往底色里退 55%：比纯黑/纯白描边更有主题感，又不会
    # 变成廉价的彩色外框。个别节庆主题（如 2027 新岁）可在 style 里给出
    # 明确的描边色；alpha 保持 255，生成的 PNG 只有「面板实体」和
    # 「投影」两层透明度，fcitx5 主题才能靠 alpha 认出面板的真实边界。
    override = (style or {}).get("border")
    if override:
        return tuple(override) + (255,)
    return _mix(palette["accent"], palette["surface"], 0.55) + (255,)


def gradient(size, top, bottom, radius):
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
    return image


def surface_image(size, radius, palette, style):
    style = style or {}
    pad = SHADOW_PAD
    body_size = (size[0] - 2 * pad, size[1] - 2 * pad)
    bw, bh = body_size
    top, bottom = style.get("gradient", (shade(palette["surface"], 0.03),
                                        shade(palette["surface"], -0.03)))
    body = gradient(body_size, top, bottom, radius)

    # 顶部内侧高光：让上边缘有一点点厚度，像一块玻璃。必须叠一层再合成，
    # 直接 draw 会把半透明白色替换成灰色像素。
    light = 58 if luminance(palette["surface"]) > 0.5 else 26
    gloss = Image.new("RGBA", body_size, (0, 0, 0, 0))
    ImageDraw.Draw(gloss).line(
        (radius + 1, 1, bw - radius - 2, 1), fill=(255, 255, 255, light))
    body.alpha_composite(gloss)
    # 主题色描边画在最后一层，圆角边缘才干净
    ImageDraw.Draw(body).rounded_rectangle(
        (0, 0, bw - 1, bh - 1), radius=radius,
        outline=border_for(palette, style), width=1)

    # 烘焙投影：直接模糊一张下移的圆角实心遮罩，比画多层同心椭圆干净
    shadow_mask = Image.new("L", size, 0)
    solid = Image.new("L", body_size, 0)
    ImageDraw.Draw(solid).rounded_rectangle(
        (0, 0, bw - 1, bh - 1), radius=radius, fill=SHADOW_ALPHA)
    shadow_mask.paste(solid, (pad, pad + SHADOW_OFFSET))
    shadow_mask = shadow_mask.filter(ImageFilter.GaussianBlur(SHADOW_BLUR))
    canvas = Image.new("RGBA", size, (0, 0, 0, 0))
    canvas.putalpha(shadow_mask)
    canvas.alpha_composite(body, (pad, pad))
    return canvas


HIGHLIGHT_SIZE = (40, 26)


def _linear(channel):
    c = channel / 255
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def contrast_ratio(a, b):
    """WCAG 对比度，用来判断文字在胶囊底上是否还看得清。"""
    la = 0.2126 * _linear(a[0]) + 0.7152 * _linear(a[1]) + 0.0722 * _linear(a[2])
    lb = 0.2126 * _linear(b[0]) + 0.7152 * _linear(b[1]) + 0.0722 * _linear(b[2])
    high, low = max(la, lb), min(la, lb)
    return (high + 0.05) / (low + 0.05)


def pill_colors(palette, target=4.6):
    """首候选胶囊的底色与字色。

    胶囊取 FirstCandColor（fresh）——那本来就是「首候选」的颜色；如果它和
    面板正文/底色的对比度不够，就把胶囊往字色的反方向推，直到读得清为止。
    深色主题配深字、浅色主题配白字，和 Catppuccin / Mellow 的做法一致。
    """
    fill = palette["fresh"]
    dark = luminance(palette["surface"]) < 0.45
    options = (palette["surface"], (255, 255, 255), (0, 0, 0), palette["text"]) \
        if dark else ((255, 255, 255), (0, 0, 0), palette["text"])
    text = max(options, key=lambda color: contrast_ratio(color, fill))
    away = (255, 255, 255) if luminance(text) < 0.5 else (0, 0, 0)
    for step in range(0, 61):
        candidate = _mix(fill, away, step / 100)
        if contrast_ratio(text, candidate) >= target:
            return candidate, text
    return fill, text


def highlight_tile(palette, radius=8):
    """首候选的实色胶囊：和参考项目一样用饱和色块，选中项一眼就能找到。"""
    fill, _ = pill_colors(palette)
    edge = _mix(fill, (0, 0, 0), 0.18)
    image = Image.new("RGBA", HIGHLIGHT_SIZE, (0, 0, 0, 0))
    ImageDraw.Draw(image).rounded_rectangle(
        (0, 0, HIGHLIGHT_SIZE[0] - 1, HIGHLIGHT_SIZE[1] - 1), radius=radius,
        fill=fill + (255,), outline=edge + (255,), width=1)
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
    # 左右两个翻页按钮在 fcitx5 里是紧贴着的，所以箭头两侧必须留透明边，
    # 否则两个尖角会拼成一个菱形。
    pad = 3
    if chevron:
        # A thin chevron instead of Qingjian's filled triangle, so the page
        # buttons are visibly Qingwu's own drawing.
        if direction == "left":
            points = [(w - 1 - pad, pad), (pad, h // 2), (w - 1 - pad, h - 1 - pad)]
        else:
            points = [(pad, pad), (w - 1 - pad, h // 2), (pad, h - 1 - pad)]
        draw.line(points, fill=color, width=2, joint="curve")
    else:
        if direction == "left":
            points = [(w - 1 - pad, pad), (pad, h // 2), (w - 1 - pad, h - 1 - pad)]
        else:
            points = [(pad, pad), (w - 1 - pad, h // 2), (pad, h - 1 - pad)]
        draw.polygon(points, fill=color)
    return image


def build(skin_id, name, desc, palette, style=None, font_size=16):
    style = style or {}
    out = OUT / skin_id
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    surface_image((240, 132), PANEL_RADIUS, palette, style).save(out / "input.png")
    surface_image((240, 72), PANEL_RADIUS, palette, style).save(out / "bar.png")
    surface_image((240, 72), PANEL_RADIUS, palette, style).save(out / "menu.png")
    highlight_tile(palette).save(out / "highlight.png")
    tray_icon((22, 22), palette["text"]).save(out / "active.png")
    tray_icon((22, 22), palette["faint"]).save(out / "inactive.png")
    if style.get("logo") == "cat":
        cat_icon((22, 22), palette["accent"]).save(out / "logo.png")
    else:
        tray_icon((22, 22), palette["text"]).save(out / "logo.png")
    text_icon((24, 24), "中", palette["text"]).save(out / "cn.png")
    text_icon((24, 24), "EN", palette["faint"], 11).save(out / "en.png")
    arrow_color = style.get("arrow", palette["faint"])
    chevron = bool(style.get("arrow_chevron"))
    arrow((11, 16), "left", arrow_color, chevron).save(out / "prev.png")
    arrow((11, 16), "right", arrow_color, chevron).save(out / "next.png")

    values = {key: rgb(value) for key, value in palette.items()}
    # 菜单高亮：深色底用白字，浅色底用深字
    values["on_accent"] = "255 255 255" if luminance(palette["accent"]) < 0.6 else "40 40 40"
    # fcitx4 的 Margin* 同时是 9-patch 固定角和内容偏移。新 PNG 的圆角与
    # 投影都落在 SHADOW_PAD + PANEL_RADIUS 的固定角里，三块背景统一取这个值：
    # 拉伸区只剩面板中段，内容自然落在可见面板内 8~12px 处。
    values.update(name=name, desc=desc, font_size=font_size,
                  shadow_pad=SHADOW_PAD, panel_radius=PANEL_RADIUS,
                  corner=SHADOW_PAD + PANEL_RADIUS,
                  author=style.get("author", "青简"))
    (out / "fcitx_skin.conf").write_text(SKIN_CONF.format(**values), encoding="utf-8")


# ---- 青梧专属图标 ---------------------------------------------------
# 「青梧引凤」：青梧是凤凰栖息的梧桐，一枚凤羽就是它的信物。
# 透明底、没有底板：象牙白羽片 + 青绿羽轴 + 深青描边，亮色/暗色面板都立得住。
# 托盘沿用同一枚羽毛：激活时是青翠的羽毛，未激活时褪成青灰。
ICON_DIR = ROOT / "data" / "icons"
HICOLOR = ICON_DIR / "hicolor"
ICON_SIZES = (16, 22, 24, 32, 48, 64, 128, 256, 512)

# 羽片沿羽轴的五段渐变：根部近白，梢部转成青柠
VANE_ACTIVE = ((0.00, (252, 253, 244)), (0.42, (232, 245, 205)),
               (0.72, (184, 228, 132)), (0.90, (150, 212, 96)),
               (1.00, (128, 200, 86)))
VANE_IDLE = ((0.00, (247, 248, 244)), (0.42, (226, 231, 224)),
             (0.72, (196, 206, 196)), (0.90, (176, 190, 176)),
             (1.00, (160, 176, 162)))
# 16~32px 时羽片换成更实的青绿：这个尺寸下象牙白会糊成背景，只剩羽轴一条深线
VANE_COMPACT = ((0.00, (226, 242, 190)), (0.42, (196, 228, 140)),
                (0.72, (150, 208, 92)), (0.90, (112, 186, 70)),
                (1.00, (96, 176, 60)))
SPINE_ACTIVE = (24, 88, 54)
SPINE_IDLE = (96, 112, 102)
INK_ACTIVE = (14, 64, 40)
INK_IDLE = (74, 90, 82)

# 羽轴控制点、羽片包络、开叉位置，全部用 0..1 的归一化坐标
QUILL_P0 = (0.330, 0.860)
QUILL_P1 = (0.460, 0.720)
QUILL_P2 = (0.755, 0.085)
QUILL_ROOT = 0.26          # 羽片从羽轴的这一段开始长出来
QUILL_WIDTH = 0.162        # 羽片最宽处（相对画布）
QUILL_POW = 0.54
QUILL_NARROW = 0.64        # 窄侧羽片相对宽侧的比例
QUILL_QUILL = 0.075        # 露在羽片外面的裸羽管长度
QUILL_NOTCHES = ((0.460, 0.44, 0.018), (0.595, 0.58, 0.026),
                 (0.725, 0.55, 0.024))
QUILL_SPLITS = ((0.900, 0.30, 0.009), (0.955, 0.24, 0.007))


def _mix(a, b, k):
    return tuple(round(a[i] + (b[i] - a[i]) * k) for i in range(3))


def _ramp(stops, t):
    t = min(1.0, max(0.0, t))
    for i in range(len(stops) - 1):
        start, first = stops[i]
        stop, second = stops[i + 1]
        if start <= t <= stop:
            k = (t - start) / (stop - start) if stop > start else 0
            return _mix(first, second, k)
    return stops[-1][1]


def _bezier(t, s=1.0):
    x0, y0 = QUILL_P0
    x1, y1 = QUILL_P1
    x2, y2 = QUILL_P2
    u = 1 - t
    return ((u * u * x0 + 2 * u * t * x1 + t * t * x2) * s,
            (u * u * y0 + 2 * u * t * y1 + t * t * y2) * s)


def _tangent(t):
    x = 2 * (1 - t) * (QUILL_P1[0] - QUILL_P0[0]) + 2 * t * (QUILL_P2[0] - QUILL_P1[0])
    y = 2 * (1 - t) * (QUILL_P1[1] - QUILL_P0[1]) + 2 * t * (QUILL_P2[1] - QUILL_P1[1])
    n = math.hypot(x, y) or 1.0
    return x / n, y / n


def _normal(t):
    x, y = _tangent(t)
    return -y, x


def _envelope(t):
    """羽片宽度包络：根部窄、中段最宽、梢部收成尖。"""
    if t <= QUILL_ROOT or t >= 1.0:
        return 0.0
    k = (t - QUILL_ROOT) / (1 - QUILL_ROOT)
    return math.sin(math.pi * (0.11 + 0.89 * k)) ** QUILL_POW


def _vane_mask(s, width):
    mask = Image.new("L", (s, s), 0)
    draw = ImageDraw.Draw(mask)
    steps = 700
    broad, narrow = [], []
    for i in range(steps + 1):
        t = QUILL_ROOT + (1 - QUILL_ROOT) * i / steps
        cx, cy = _bezier(t, s)
        nx, ny = _normal(t)
        w = width * s * _envelope(t)
        broad.append((cx + nx * w, cy + ny * w))
        narrow.append((cx - nx * w * QUILL_NARROW, cy - ny * w * QUILL_NARROW))
    draw.polygon(broad + narrow[::-1], fill=255)
    for t, depth, span in QUILL_NOTCHES + QUILL_SPLITS:
        cx, cy = _bezier(t, s)
        nx, ny = _normal(t)
        tx, ty = _tangent(t)
        w = width * s * _envelope(t)
        edge = (cx + nx * w, cy + ny * w)
        back = _bezier(max(0.0, t - (0.040 if t < 0.87 else 0.016)), s)
        apex = (back[0] + nx * w * (1 - depth), back[1] + ny * w * (1 - depth))
        half = span * s
        draw.polygon([(edge[0] - tx * half, edge[1] - ty * half), apex,
                      (edge[0] + tx * half, edge[1] + ty * half)], fill=0)
    return mask


def _spine_mask(s, size):
    mask = Image.new("L", (s, s), 0)
    draw = ImageDraw.Draw(mask)
    # 小尺寸下按设备像素给一个下限，否则缩到 16px 时羽轴会整条消失
    half_base = max(0.0105, 0.8 / size) * s
    half_tip = max(0.0034, 0.3 / size) * s
    left, right = [], []
    for i in range(320):
        t = i / 319
        cx, cy = _bezier(t, s)
        nx, ny = _normal(t)
        half = (half_base + (half_tip - half_base) * t) * min(1.0, max(0.0, (0.995 - t) / 0.05))
        left.append((cx + nx * half, cy + ny * half))
        right.append((cx - nx * half, cy - ny * half))
    cx, cy = _bezier(0.0, s)
    tx, ty = _tangent(0.0)
    tip = (cx - tx * QUILL_QUILL * s, cy - ty * QUILL_QUILL * s)
    draw.polygon([tip] + left + right[::-1], fill=255)
    radius = max(0.0055 * s, 0.6)
    draw.ellipse((tip[0] - radius, tip[1] - radius,
                  tip[0] + radius, tip[1] + radius), fill=255)
    return mask


def _quill_body(s, vane, spine, size, width, detail=True):
    """羽片：两侧不同明度 + 斜向羽枝 + 一道柔光，最后叠上羽轴。"""
    vane_mask = _vane_mask(s, width)
    spine_mask = _spine_mask(s, size)

    body = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    draw = ImageDraw.Draw(body)
    step = max(2, int(0.006 * s))
    for i in range(360):
        t = i / 359
        cx, cy = _bezier(t, s)
        nx, ny = _normal(t)
        w = max(1.0, width * s * _envelope(t))
        color = _ramp(vane, t)
        light = tuple(min(255, round(v * 1.16)) for v in color)
        dark = tuple(min(255, round(v * 0.87)) for v in color)
        draw.line([(cx + nx * w * 1.3, cy + ny * w * 1.3),
                   (cx + nx * w * 0.02, cy + ny * w * 0.02)],
                  fill=light + (255,), width=step + 1)
        draw.line([(cx - nx * w * 0.02, cy - ny * w * 0.02),
                   (cx - nx * w * QUILL_NARROW * 1.3,
                    cy - ny * w * QUILL_NARROW * 1.3)],
                  fill=dark + (255,), width=step + 1)
    body.putalpha(ImageChops.multiply(body.getchannel("A"), vane_mask))

    if detail:
        seams = Image.new("RGBA", (s, s), (0, 0, 0, 0))
        seam_draw = ImageDraw.Draw(seams)
        count = 34
        for i in range(count):
            t = QUILL_ROOT + 0.03 + 0.86 * i / (count - 1)
            if t >= 0.99:
                continue
            cx, cy = _bezier(t, s)
            nx, ny = _normal(t)
            tx, ty = _tangent(t)
            w = width * s * _envelope(t)
            for side, scale in ((1, 1.0), (-1, QUILL_NARROW)):
                tip = (cx + side * nx * w * scale + tx * w * scale * 0.9,
                       cy + side * ny * w * scale + ty * w * scale * 0.9)
                seam_draw.line([(cx, cy), tip], fill=(16, 70, 42, 52),
                               width=max(2, int(0.0035 * s)))
        seams.putalpha(ImageChops.multiply(seams.getchannel("A"), vane_mask))
        body = Image.alpha_composite(body, seams)

    sheen = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    ImageDraw.Draw(sheen).polygon([(0, 0), (s, 0), (0, s)], fill=(255, 255, 255, 18))
    sheen = sheen.filter(ImageFilter.GaussianBlur(s * 0.18))
    sheen.putalpha(ImageChops.multiply(sheen.getchannel("A"), vane_mask))
    body = Image.alpha_composite(body, sheen)

    halo = Image.new("RGBA", (s, s), (16, 70, 42, 84))
    halo.putalpha(ImageChops.multiply(
        halo.getchannel("A"),
        spine_mask.filter(ImageFilter.MaxFilter(max(3, int(s * 0.004) * 2 + 1)))))
    body = Image.alpha_composite(body, halo)

    shaft = Image.new("RGBA", (s, s), spine + (255,))
    shaft.putalpha(spine_mask)
    return Image.alpha_composite(body, shaft), vane_mask, spine_mask


def qingwu_quill(size, active=True):
    """一枚凤羽：透明底、无底板，缩到 16px 仍保留羽轴和开叉。"""
    pixels = size[0]
    scale = 8 if pixels <= 64 else 4
    s = pixels * scale
    vane = VANE_ACTIVE if active else VANE_IDLE
    if pixels <= 32:
        vane = VANE_COMPACT if active else VANE_IDLE
    spine = SPINE_ACTIVE if active else SPINE_IDLE
    ink = INK_ACTIVE if active else INK_IDLE

    # 小尺寸下把羽片加宽一点，否则缩到 16px 只剩一条细线
    width = QUILL_WIDTH * (1.35 if pixels <= 32 else 1.14 if pixels <= 48 else 1.0)
    body, vane_mask, spine_mask = _quill_body(
        s, vane, spine, pixels, width, detail=pixels >= 48)
    shape = ImageChops.lighter(vane_mask, spine_mask)

    # 深青描边让浅色背景上也立得住；暗色背景下它会融进背景，不碍事
    ring = ImageChops.subtract(
        shape.filter(ImageFilter.MaxFilter(max(3, int(s * 0.006) * 2 + 1))), shape)
    strength = 110 if active else 84
    if pixels <= 32:
        strength = 70 if active else 56
    edge = Image.new("RGBA", (s, s), ink + (strength,))
    edge.putalpha(ImageChops.multiply(edge.getchannel("A"), ring))
    body = Image.alpha_composite(edge, body)

    # 按墨迹裁切再居中，保证每个尺寸都占满画布
    box = body.getchannel("A").getbbox()
    if box:
        body = body.crop(box)
    width, height = body.size
    side = int(max(width, height) * 1.10)
    canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    canvas.paste(body, ((side - width) // 2, (side - height) // 2), body)
    icon = canvas.resize(size, Image.LANCZOS)
    icon.putalpha(icon.getchannel("A").point(lambda value: 0 if value < 4 else value))
    return icon


def write_icons():
    ICON_DIR.mkdir(parents=True, exist_ok=True)
    qingwu_quill((64, 64), active=True).save(ICON_DIR / "qingwu-tray-cn.png")
    qingwu_quill((64, 64), active=False).save(ICON_DIR / "qingwu-tray-en.png")
    for pixels in ICON_SIZES:
        target = HICOLOR / f"{pixels}x{pixels}" / "apps"
        target.mkdir(parents=True, exist_ok=True)
        qingwu_quill((pixels, pixels)).save(target / "qingwu.png")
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
