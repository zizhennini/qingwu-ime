#!/usr/bin/env python3
# 改编自 qingjian-team/qingjian 的 apps/linux/fcitx4/skin/generate.py；
# 本文件沿用其上游许可证 GPL-3.0-or-later（整体项目仍为 GPL-3.0-only，见 LICENSE）。
"""生成青梧输入法的 Fcitx4 classic-ui 皮肤：fcitx_skin.conf 与背景/图标图片。

Fcitx4 的候选窗由 classic-ui 绘制，皮肤从 /usr/share/fcitx/skin/<id>/fcitx_skin.conf 读。
候选窗的配色、字号、边距取自青简（qingjian）输入法的 theme.json 默认主题：本脚本
移植自 qingjian-team/qingjian 仓库的 apps/linux/fcitx4/skin/generate.py，5 套调色板
与模板与其逐字段一致；唯一的刻意差异是托盘/主栏图标改画「青」字（原脚本引用
qingjian 仓库的美术资源 assets/icon/fcitx4.png）。皮肤 id 统一加 qingwu- 前缀：
若系统里装有青简官方的 qingjian-fcitx4 包，/usr/share/fcitx/skin/qingjian*
已归它所有，同名会在 dpkg 安装时报文件冲突。

生成产物直接提交在 data/skins/，构建期不需要运行本脚本。再生成需要
Python Pillow >= 8.2（rounded_rectangle）：

    python3 scripts/generate_skin.py

五套皮肤：简白（白底黑字）、深黑（黑底白字）、青简绿、青简橙、青简蓝。
前两套与青简渲染器的浅色/深色一致；后三套把 accent 铺成背景，绿/橙/蓝能一眼分辨。
2026-12 又加入三套青梧专属主题：墨玉（暗色渐变的旗舰主题）、流光、竹影。
可只重建指定主题，避免无关 PNG 因 Pillow 版本差异产生噪声：

    python3 scripts/generate_skin.py qingwu qingwu-liuguang qingwu-zhuying
"""
import shutil
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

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
MarginTop=8
MarginBottom=8
CursorColor={fresh}
InputPos=0
OutputPos=0
BackArrow=prev.png
ForwardArrow=next.png
BackArrowX=10
BackArrowY=12
ForwardArrowX=6
ForwardArrowY=12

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


def surface_image(size, radius, palette, style):
    border = border_for(palette)
    if style and style.get("gradient"):
        image = gradient(size, style["gradient"][0], style["gradient"][1],
                         radius, border)
    else:
        image = rounded(size, palette["surface"] + (255,), radius, border)
    line = (style or {}).get("accent_line")
    if line:
        draw = ImageDraw.Draw(image)
        draw.line(
            (radius + 2, 1, size[0] - radius - 3, 1),
            fill=line + (200,), width=1
        )
    return image


def tray_icon(size, color):
    # 原脚本把青简的竹简图标染成单色；移植版改用「青」字图标，不引用
    # qingjian 仓库的美术资源。字体不可用时与 text_icon 一样退到内置位图字体。
    return text_icon(size, "青", color)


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


def arrow(size, direction, color):
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    w, h = size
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

    surface_image((200, 100), 12, palette, style).save(out / "input.png")
    surface_image((200, 40), 10, palette, style).save(out / "bar.png")
    surface_image((200, 40), 10, palette, style).save(out / "menu.png")
    tray_icon((22, 22), palette["text"]).save(out / "active.png")
    tray_icon((22, 22), palette["faint"]).save(out / "inactive.png")
    tray_icon((22, 22), palette["text"]).save(out / "logo.png")
    text_icon((24, 24), "中", palette["text"]).save(out / "cn.png")
    text_icon((24, 24), "EN", palette["faint"], 11).save(out / "en.png")
    arrow_color = (style or {}).get("arrow", palette["faint"])
    arrow((6, 12), "left", arrow_color).save(out / "prev.png")
    arrow((6, 12), "right", arrow_color).save(out / "next.png")

    values = {key: rgb(value) for key, value in palette.items()}
    # 菜单高亮：深色底用白字，浅色底用深字
    values["on_accent"] = "255 255 255" if luminance(palette["accent"]) < 0.6 else "40 40 40"
    values.update(name=name, desc=desc, font_size=font_size,
                  author=(style or {}).get("author", "青简"))
    (out / "fcitx_skin.conf").write_text(SKIN_CONF.format(**values), encoding="utf-8")


def tray_badge(size, text, fill, glyph_color, font_ratio=0.62):
    """状态栏徽章：实心圆角底 + 居中字，整块亮色在黑面板上最醒目。"""
    image = Image.new("RGBA", size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((0, 0, size[0] - 1, size[1] - 1),
                           radius=max(4, size[0] // 5), fill=fill)
    font = None
    for path in [
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    ]:
        if Path(path).is_file():
            try:
                font = ImageFont.truetype(path, int(size[1] * font_ratio))
                break
            except OSError:
                continue
    if font is None:
        font = ImageFont.load_default()
    box = draw.textbbox((0, 0), text, font=font)
    draw.text(((size[0] - (box[2] - box[0])) / 2 - box[0],
               (size[1] - (box[3] - box[1])) / 2 - box[1] - size[1] * 0.03),
              text, font=font, fill=glyph_color)
    return image


def main():
    wanted = set(sys.argv[1:])
    for item in SKINS:
        skin_id, name, desc, palette = item[:4]
        style = item[4] if len(item) > 4 else None
        if wanted and skin_id not in wanted:
            continue
        build(skin_id, name, desc, palette, style)
        print(skin_id, name, "->", len(list((OUT / skin_id).iterdir())), "个文件")
    icons = OUT.parent / "icons"
    icons.mkdir(parents=True, exist_ok=True)
    # qingwu-tray 的状态图标：中 = 亮绿实心徽章 + 深色「青」（黑色状态栏上
    # 整块醒目），英文 = 暗灰绿徽章 + 浅字（空闲态）
    tray_badge((24, 24), "青", (139, 216, 84), (24, 34, 14)).save(
        icons / "qingwu-tray-cn.png")
    tray_badge((24, 24), "EN", (96, 104, 92), (222, 230, 216), font_ratio=0.48).save(
        icons / "qingwu-tray-en.png")
    print("qingwu-tray icons ->", sorted(p.name for p in icons.iterdir()))


if __name__ == "__main__":
    main()
