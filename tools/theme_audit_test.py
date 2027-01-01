#!/usr/bin/env python3
"""Audit the thirteen Qingwu Fcitx 4 skins and Fcitx 5 themes.

Checks that both collections stay in sync, scale with the desktop DPI, keep
9-patch margins tied to the baked shadow/corner geometry, carry Chinese names,
and keep Fcitx 5 text roles (normal text, preedit accent, selected pill text)
at WCAG AA contrast (>= 4.5) on their actual PNG surfaces. Read-only: theme
output is never regenerated here. Skips (77) when Pillow is unavailable.
"""
import configparser
import re
import sys
from pathlib import Path

FAILURES = []

EXPECTED_IDS = {
    "qingwu", "qingwu-keycat", "qingwu-liuguang", "qingwu-moss",
    "qingwu-qingjian", "qingwu-qingjian-blue", "qingwu-qingjian-dark",
    "qingwu-qingjian-light", "qingwu-qingjian-orange", "qingwu-sakura",
    "qingwu-starport", "qingwu-zhuying", "qingwu-2027",
}
CJK = re.compile(r"[\u4e00-\u9fff]")


def check(condition, message):
    if not condition:
        FAILURES.append(message)
        print("FAIL: %s" % message, file=sys.stderr)


def _linear(channel):
    c = channel / 255
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def luminance(color):
    return (0.2126 * _linear(color[0]) + 0.7152 * _linear(color[1])
            + 0.0722 * _linear(color[2]))


def contrast(a, b):
    high, low = max(luminance(a), luminance(b)), min(luminance(a), luminance(b))
    return (high + 0.05) / (low + 0.05)


def parse_color(value):
    value = value.strip()
    if value.startswith("#"):
        return tuple(int(value[i:i + 2], 16) for i in (1, 3, 5))
    return tuple(int(v) for v in value.split()[:3])


def text_ok(value, label):
    check(bool(value.strip()), "%s is not empty" % label)
    check(CJK.search(value) is not None, "%s is Chinese text" % label)
    check("\ufffd" not in value, "%s has no replacement character" % label)


def pill_corner(image):
    alpha = image.getchannel("A")
    row = [alpha.getpixel((x, 0)) for x in range(image.width)]
    for x, value in enumerate(row):
        if value >= 250:
            return x + 1
    return 0


def margins(section, label):
    values = [section.get("Left"), section.get("Right"),
              section.get("Top"), section.get("Bottom")]
    check(all(value is not None for value in values),
          "%s has all four margins" % label)
    parsed = [int(value) for value in values]
    check(len(set(parsed)) == 1, "%s margins are symmetric" % label)
    return parsed[0]


def read_conf(path, label):
    raw = path.read_bytes()
    check(not raw.startswith(b"\xef\xbb\xbf"), "%s is UTF-8 without BOM" % label)
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as error:
        check(False, "%s is valid UTF-8 (%s)" % (label, error))
        return None
    parser = configparser.ConfigParser(interpolation=None)
    try:
        parser.read_string(text)
    except configparser.Error as error:
        check(False, "%s parses as INI (%s)" % (label, error))
        return None
    return parser


def audit_fcitx5(root, skin_id, skin_info, Image):
    directory = root / "data" / "fcitx5-themes" / skin_id
    label = "fcitx5 %s" % skin_id
    conf = read_conf(directory / "theme.conf", label)
    if conf is None:
        return
    metadata = conf["Metadata"]
    check(metadata.get("ScaleWithDPI") == "True",
          "%s scales with DPI" % label)
    for key in ("Name[zh_CN]", "Description"):
        text_ok(metadata.get(key, ""), "%s Metadata %s" % (label, key))
    english_name = metadata.get("Name", "").strip()
    check(bool(english_name) and english_name.isascii(),
          "%s Metadata Name is non-empty ASCII" % label)
    check(metadata.get("Name[zh_CN]", "").startswith("青梧"),
          "%s Chinese name uses the Qingwu prefix" % label)
    check(metadata.get("Author", "").strip() != "",
          "%s has an author" % label)

    inset = skin_info.getint("ShadowPad", fallback=0)
    corner = inset + skin_info.getint("PanelRadius", fallback=12)
    content = inset + 8
    for name in ("background.png", "highlight.png", "menu.png", "prev.png",
                 "next.png"):
        check((directory / name).is_file(), "%s ships %s" % (label, name))
    background = Image.open(directory / "background.png").convert("RGBA")
    highlight = Image.open(directory / "highlight.png").convert("RGBA")
    menu_image = Image.open(directory / "menu.png").convert("RGBA")
    # 9-patch margins must leave a stretchable middle and match the skin geometry.
    bg_section = conf["InputPanel/Background/Margin"]
    check(margins(bg_section, label + " input background") == corner,
          "%s background margin equals shadow pad + panel radius" % label)
    check(background.width > 2 * corner and background.height > 2 * corner,
          "%s background PNG has a stretchable center" % label)
    menu_bg = conf["Menu/Background/Margin"]
    check(margins(menu_bg, label + " menu background") == corner,
          "%s menu margin equals shadow pad + panel radius" % label)
    check(menu_image.width > 2 * corner and menu_image.height > 2 * corner,
          "%s menu PNG has a stretchable center" % label)
    content_section = conf["InputPanel/ContentMargin"]
    check(margins(content_section, label + " input content") == content,
          "%s input content margin equals inset + 8" % label)
    menu_content = conf["Menu/ContentMargin"]
    check(margins(menu_content, label + " menu content") == content,
          "%s menu content margin equals inset + 8" % label)
    corner_pill = pill_corner(highlight)
    check(corner_pill > 0, "%s highlight pill has an opaque top row" % label)
    for section in ("InputPanel/Highlight/Margin", "Menu/Highlight/Margin"):
        check(margins(conf[section], label + " " + section) == corner_pill,
              "%s %s equals the pill corner" % (label, section))
    check(highlight.width > 2 * corner_pill
          and highlight.height > 2 * corner_pill,
          "%s highlight PNG has a stretchable center" % label)

    panel = background.getpixel((background.width // 2,
                                 background.height // 2))[:3]
    menu_surface = menu_image.getpixel((menu_image.width // 2,
                                        menu_image.height // 2))[:3]
    pill = highlight.getpixel((highlight.width // 2,
                               highlight.height // 2))[:3]
    panel_conf = conf["InputPanel"]
    menu_conf = conf["Menu"]
    normal = parse_color(panel_conf["NormalColor"])
    preedit = parse_color(panel_conf["HighlightColor"])
    selected = parse_color(panel_conf["HighlightCandidateColor"])
    check(contrast(normal, panel) >= 4.5,
          "%s normal text contrast %.2f >= 4.5" %
          (label, contrast(normal, panel)))
    check(contrast(preedit, panel) >= 4.5,
          "%s preedit contrast %.2f >= 4.5" %
          (label, contrast(preedit, panel)))
    check(contrast(selected, pill) >= 4.5,
          "%s selected candidate contrast %.2f >= 4.5" %
          (label, contrast(selected, pill)))
    check(parse_color(menu_conf["NormalColor"]) == normal,
          "%s menu normal color matches the panel" % label)
    check(contrast(parse_color(menu_conf["NormalColor"]), menu_surface) >= 4.5,
          "%s menu text contrast %.2f >= 4.5" %
          (label, contrast(parse_color(menu_conf["NormalColor"]), menu_surface)))
    check(parse_color(menu_conf["HighlightCandidateColor"]) == selected,
          "%s menu selected color matches the pill text" % label)
    check(panel_conf.get("HighlightBackgroundColor", "").endswith("00"),
          "%s preedit background stays transparent" % label)


def audit_fcitx4(root, skin_id, Image):
    directory = root / "data" / "skins" / skin_id
    label = "skin %s" % skin_id
    conf = read_conf(directory / "fcitx_skin.conf", label)
    if conf is None:
        return
    info = conf["SkinInfo"]
    font = conf["SkinFont"]
    text_ok(info.get("Name", ""), label + " Name")
    text_ok(info.get("Desc", ""), label + " Desc")
    check(info.get("Name", "").startswith("青梧"),
          "%s name uses the Qingwu prefix" % label)
    check(font.get("RespectDPI") == "True", "%s respects DPI" % label)
    corner = (info.getint("ShadowPad", fallback=0)
              + info.getint("PanelRadius", fallback=12))
    for section, key in (("SkinMainBar", "Margin"),
                         ("SkinInputBar", "Margin"),
                         ("SkinMenu", "Margin")):
        conf_section = conf[section]
        values = [conf_section.get(key + side) for side in
                  ("Left", "Right", "Top", "Bottom")]
        check(all(value is not None for value in values),
              "%s %s has all margins" % (label, section))
        parsed = [int(value) for value in values]
        check(parsed == [corner] * 4,
              "%s %s margins equal shadow pad + panel radius" % (label, section))
    for name in ("input.png", "highlight.png", "menu.png", "prev.png",
                 "next.png", "bar.png", "logo.png", "cn.png", "en.png",
                 "active.png", "inactive.png"):
        check((directory / name).is_file(), "%s ships %s" % (label, name))
    background = Image.open(directory / "input.png").convert("RGBA")
    check(background.width > 2 * corner and background.height > 2 * corner,
          "%s input PNG has a stretchable center" % label)
    panel = background.getpixel((background.width // 2,
                                 background.height // 2))[:3]
    for key in ("InputColor", "TipColor"):
        color = parse_color(font[key])
        check(contrast(color, panel) >= 4.5,
              "%s %s contrast %.2f >= 4.5" %
              (label, key, contrast(color, panel)))


def main():
    root = Path(sys.argv[1] if len(sys.argv) > 1 else
                Path(__file__).resolve().parent.parent).resolve()
    try:
        from PIL import Image
    except ImportError as error:
        print("skipped: Pillow unavailable: %s" % error, file=sys.stderr)
        return 77

    skins = {p.name for p in (root / "data" / "skins").iterdir()
             if (p / "fcitx_skin.conf").is_file()}
    themes = {p.name for p in (root / "data" / "fcitx5-themes").iterdir()
              if (p / "theme.conf").is_file()}
    check(skins == EXPECTED_IDS,
          "Fcitx4 skins match the 13 expected ids (got %s)" % sorted(skins))
    check(themes == skins,
          "Fcitx5 themes mirror the Fcitx4 skins")
    for skin_id in sorted(skins & themes):
        skin_conf = read_conf(root / "data" / "skins" / skin_id /
                              "fcitx_skin.conf", "skin %s" % skin_id)
        if skin_conf is None:
            continue
        audit_fcitx4(root, skin_id, Image)
        audit_fcitx5(root, skin_id, skin_conf["SkinInfo"], Image)

    if FAILURES:
        print("%d theme audit assertion(s) failed" % len(FAILURES),
              file=sys.stderr)
        return 1
    print("theme audit tests passed (%d themes)" % len(skins))
    return 0


if __name__ == "__main__":
    sys.exit(main())
