#!/usr/bin/env python3
"""Check the tray's light/dark theme selection without a display server.

The tray imports Gtk/AppIndicator at module load; when those typelibs are
missing (CI containers), the test is skipped instead of failing.
"""
import importlib.machinery
import importlib.util
import json
import sys
import tempfile
import types
from pathlib import Path

FAILURES = []


def check(condition, message):
    if not condition:
        FAILURES.append(message)
        print("FAIL: %s" % message, file=sys.stderr)


def load_tray(path):
    loader = importlib.machinery.SourceFileLoader("qingwu_tray", str(path))
    spec = importlib.util.spec_from_loader("qingwu_tray", loader)
    module = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module


def write_theme(directory, skin_id, filename, name):
    skin = directory / skin_id
    skin.mkdir(parents=True)
    (skin / filename).write_text(
        "Name=%s\n" % name if filename == "theme.conf"
        else "[Skin]\nName=%s\n" % name, encoding="utf-8")


def check_skin_write(tray, backend_class, filename):
    """set_skin keeps other keys and replaces the theme on this backend."""
    with tempfile.TemporaryDirectory(prefix="qingwu-theme-") as tmp:
        root = Path(tmp)
        themes = root / "themes"
        write_theme(themes, "default", filename, "Default")
        write_theme(themes, "qingwu", filename, "Qingwu Ink Jade")
        backend = backend_class()
        backend.SKIN_DIRS = (themes,)
        backend.CLASSIC_UI = root / "ui.conf"
        key = "Theme" if backend.NAME == "fcitx5" else "SkinType"
        backend.CLASSIC_UI.write_text(
            "%s=default\nFont=\"Noto Sans CJK SC\"\n" % key, encoding="utf-8")
        backend.dbus_try = lambda *args: True
        check(backend.current_skin() == "default",
              "%s reads the current theme" % backend.NAME)
        backend.set_skin("qingwu")
        written = backend.CLASSIC_UI.read_text(encoding="utf-8")
        check("%s=qingwu" % key in written,
              "%s writes the followed theme" % backend.NAME)
        check("Font=" in written,
              "%s keeps unrelated classic-ui keys" % backend.NAME)
        check(backend.current_skin() == "qingwu",
              "%s reads back the new theme" % backend.NAME)
        backend.set_skin("missing")
        check(backend.current_skin() == "qingwu",
              "%s ignores an unknown theme" % backend.NAME)


def check_apply_follow(tray):
    """Tray polling applies the mapped skin only when the preference is known."""
    with tempfile.TemporaryDirectory(prefix="qingwu-follow-") as tmp:
        root = Path(tmp)
        themes = root / "themes"
        write_theme(themes, "default", "theme.conf", "Default")
        write_theme(themes, "qingwu", "theme.conf", "Dark")
        write_theme(themes, "light", "theme.conf", "Light")
        backend = tray.Fcitx5Backend()
        backend.SKIN_DIRS = (themes,)
        backend.CLASSIC_UI = root / "classicui.conf"
        backend.CLASSIC_UI.write_text("Theme=default\n", encoding="utf-8")
        backend.dbus_try = lambda *args: True
        fake = types.SimpleNamespace(backend=backend)
        config = dict(tray.DEFAULTS)
        config.update({"theme_follow_system": True, "theme_light": "light",
                       "theme_dark": "qingwu"})
        original_config = tray.CONFIG
        original_preference = tray.system_prefers_dark
        tray.CONFIG = root / "config.json"
        tray.CONFIG.write_text(json.dumps(config), encoding="utf-8")
        try:
            tray.system_prefers_dark = lambda: None
            tray.Tray.apply_follow_theme(fake)
            check(backend.current_skin() == "default",
                  "unknown preference keeps the current skin")
            tray.system_prefers_dark = lambda: True
            tray.Tray.apply_follow_theme(fake)
            check(backend.current_skin() == "qingwu",
                  "dark preference applies theme_dark")
            tray.system_prefers_dark = lambda: False
            tray.Tray.apply_follow_theme(fake)
            check(backend.current_skin() == "light",
                  "light preference applies theme_light")
            config["theme_light"] = "missing"
            tray.CONFIG.write_text(json.dumps(config),
                                   encoding="utf-8")
            tray.Tray.apply_follow_theme(fake)
            check(backend.current_skin() == "light",
                  "missing mapped skin keeps the current skin")
            config["theme_follow_system"] = False
            config["theme_light"] = "light"
            tray.CONFIG.write_text(json.dumps(config),
                                   encoding="utf-8")
            tray.system_prefers_dark = lambda: True
            tray.Tray.apply_follow_theme(fake)
            check(backend.current_skin() == "light",
                  "disabled follow never switches")
        finally:
            tray.CONFIG = original_config
            tray.system_prefers_dark = original_preference


def main():
    if len(sys.argv) != 2:
        print("usage: %s QINGWU_TRAY" % sys.argv[0], file=sys.stderr)
        return 2
    try:
        tray = load_tray(Path(sys.argv[1]).resolve())
    except Exception as error:  # missing gi/AppIndicator or no GTK typelib
        print("skipped: cannot import tray: %s" % error, file=sys.stderr)
        return 77

    check(tray.DEFAULTS.get("traditional") is False,
          "tray defaults traditional output to off")
    check(("traditional", "繁体中文") in tray.BOOLEAN_KEYS,
          "tray exposes the traditional Chinese toggle")

    config = dict(tray.DEFAULTS)
    check(tray.follow_theme(config, True) is None,
          "follow disabled ignores dark preference")
    config["theme_follow_system"] = True
    check(tray.follow_theme(config, None) is None,
          "unknown system preference leaves the skin alone")
    check(tray.follow_theme(config, False) == "qingwu-zhuying",
          "light preference uses theme_light")
    check(tray.follow_theme(config, True) == "qingwu",
          "dark preference uses theme_dark")

    config["theme_dark"] = "  qingwu-qingjian-dark  "
    check(tray.follow_theme(config, True) == "qingwu-qingjian-dark",
          "mapped skin id is trimmed")
    config["theme_light"] = "   "
    check(tray.follow_theme(config, False) is None,
          "blank mapping is ignored")
    config["theme_light"] = None
    check(tray.follow_theme(config, False) is None,
          "non-string mapping is ignored")

    preference = tray.system_prefers_dark()
    check(preference in (True, False, None),
          "system preference is bool or unknown")

    check_skin_write(tray, tray.Fcitx5Backend, "theme.conf")
    check_skin_write(tray, tray.Fcitx4Backend, "fcitx_skin.conf")
    check_apply_follow(tray)

    if FAILURES:
        print("%d theme assertion(s) failed" % len(FAILURES), file=sys.stderr)
        return 1
    print("theme follow tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
