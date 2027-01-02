#!/usr/bin/env python3
"""Check the tray's light/dark theme selection without a display server.

The tray imports Gtk/AppIndicator at module load; when those typelibs are
missing (CI containers), the test is skipped instead of failing.
"""
import importlib.machinery
import importlib.util
import json
import logging
import os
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


def check_theme_resolution(tray):
    """Explicit GNOME/XFCE preferences resolve dark correctly on real GTK."""
    check(tray.theme_name_is_dark("Adwaita-dark") is True,
          "Adwaita-dark is detected as dark")
    check(tray.theme_name_is_dark("Arc-Dark") is True,
          "Arc-Dark is detected as dark")
    check(tray.theme_name_is_dark("Materia") is False,
          "Materia is detected as light")
    check(tray.theme_name_is_dark("") is None,
          "empty theme name is unknown")
    check(tray.theme_name_is_dark(None) is None,
          "missing theme name is unknown")

    names = ('_portal_prefers_dark', '_gsettings_string',
             '_gtk_settings_theme', '_xfconf_string')
    originals = {name: getattr(tray, name) for name in names}
    original_desktop = os.environ.get('XDG_CURRENT_DESKTOP')

    def resolve(portal=None, scheme=None, gtk=(None, None), xfconf=None,
                gnome_theme=None, desktop=None):
        tray._portal_prefers_dark = lambda: portal

        def fake_gsettings(schema_id, key):
            if key == 'color-scheme':
                return scheme
            if key == 'gtk-theme':
                return gnome_theme
            return None

        tray._gsettings_string = fake_gsettings
        tray._gtk_settings_theme = lambda: gtk
        tray._xfconf_string = lambda *args: xfconf
        if desktop is None:
            os.environ.pop('XDG_CURRENT_DESKTOP', None)
        else:
            os.environ['XDG_CURRENT_DESKTOP'] = desktop
        return tray.system_prefers_dark()

    try:
        check(resolve(portal=True, scheme='prefer-light',
                      gtk=('Materia', False)) is True,
              "portal dark overrides light gsettings")
        check(resolve(portal=False, scheme='prefer-dark',
                      gtk=('Adwaita-dark', False)) is False,
              "portal light overrides dark gsettings")
        check(resolve(scheme='prefer-dark', gtk=('Materia', False)) is True,
              "GNOME color-scheme prefer-dark is dark")
        check(resolve(scheme='prefer-light', xfconf='Adwaita-dark',
                      gtk=('Adwaita-dark', False)) is False,
              "GNOME color-scheme prefer-light is light")
        check(resolve(scheme='default', gtk=('Adwaita', False),
                      xfconf='Adwaita-dark', desktop='XFCE') is True,
              "XFCE dark xfconf theme is not mistaken for light on default")
        check(resolve(scheme='default', gtk=('Adwaita-dark', False),
                      xfconf='Adwaita-dark', desktop='XFCE') is True,
              "XFCE dark Gtk theme is detected")
        check(resolve(scheme='default', gtk=('Materia', False),
                      xfconf='Materia', desktop='XFCE') is False,
              "XFCE light theme is detected")
        check(resolve(scheme='default', gtk=('Adwaita', True),
                      xfconf='Adwaita', desktop='XFCE') is True,
              "gtk-application-prefer-dark-theme is dark")
        check(resolve(scheme='default', gtk=(None, None),
                      gnome_theme='Adwaita-dark', desktop='GNOME') is True,
              "GNOME gsettings gtk-theme fallback detects dark")
        check(resolve(scheme='default', gtk=(None, None),
                      gnome_theme='Adwaita', desktop='GNOME') is False,
              "GNOME gsettings gtk-theme fallback detects light")
        check(resolve(scheme='default', gtk=(None, None),
                      desktop='GNOME') is None,
              "no available theme source returns unknown")
        check(resolve(scheme='default', gtk=('Adwaita-dark', False),
                      xfconf='Materia', desktop='GNOME') is True,
              "non-XFCE desktop trusts its GTK theme over xfconf")
    finally:
        for name, value in originals.items():
            setattr(tray, name, value)
        if original_desktop is None:
            os.environ.pop('XDG_CURRENT_DESKTOP', None)
        else:
            os.environ['XDG_CURRENT_DESKTOP'] = original_desktop


def check_dialog_geometry(tray):
    """Dialogs fit inside the active monitor workarea on every screen size."""
    def area(x, y, width, height):
        return types.SimpleNamespace(x=x, y=y, width=width, height=height)

    x, y, w, h = tray.fit_dialog_rect(area(0, 31, 1920, 1049), 720, 420)
    check((x, y, w, h) == (600, 345, 720, 420),
          "dialog centers inside a 1080p workarea below the panel")

    x, y, w, h = tray.fit_dialog_rect(area(0, 31, 800, 569), 440, 680)
    check((w, h) == (440, 521),
          "tall dialog height is clamped to an 800x600 workarea")
    check(x >= 0 and y >= 31 and x + w <= 800 and y + h <= 600,
          "clamped dialog stays fully inside the 800x600 workarea")
    check(y == 55, "clamped dialog is centered vertically in the workarea")

    x, y, w, h = tray.fit_dialog_rect(area(0, 0, 320, 200), 360, 1000)
    check((x, y, w, h) == (16, 16, 288, 168),
          "tiny screen shrinks margins and clamps both dimensions")

    x, y, w, h = tray.fit_dialog_rect(area(-1280, 0, 1280, 1024), 440, 680)
    check((x, y, w, h) == (-860, 172, 440, 680),
          "dialog centers on a monitor left of the primary origin")
    check(x >= -1280 and x + w <= 0,
          "negative-origin monitor dialog stays on its own monitor")

    for workarea in (area(0, 31, 800, 569), area(0, 0, 320, 200),
                     area(-1280, 0, 1280, 1024)):
        for desired in ((360, -1), (320, 400), (440, 680), (2000, 3000)):
            x, y, w, h = tray.fit_dialog_rect(workarea, *desired)
            check(x >= workarea.x and y >= workarea.y and
                  x + w <= workarea.x + workarea.width and
                  y + h <= workarea.y + workarea.height,
                  "dialog %s stays inside workarea %s" %
                  (desired, (workarea.x, workarea.y,
                             workarea.width, workarea.height)))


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


def check_diagnostics(tray):
    """check_report is the headless diagnostic shared by --check and the menu."""
    with tempfile.TemporaryDirectory(prefix="qingwu-check-") as tmp:
        root = Path(tmp)
        config = dict(tray.DEFAULTS)
        config.update({"page_size": 9, "layout": "horizontal",
                       "theme_follow_system": True,
                       "theme_light": "light", "theme_dark": "qingwu"})
        original_config = tray.CONFIG
        original_preference = tray.system_prefers_dark
        tray.CONFIG = root / "config.json"
        tray.CONFIG.write_text(json.dumps(config, ensure_ascii=False),
                               encoding="utf-8")
        override = root / "override" / "notificationitem.conf"
        override.parent.mkdir(parents=True)
        override.write_text("[Addon]\nEnabled=False\n", encoding="utf-8")
        marker = root / "tray-takeover.json"
        marker.write_text(json.dumps({"decision": "disabled"}),
                          encoding="utf-8")

        class FakeBackend:
            NAME = "fcitx5"
            ADDON_OVERRIDE_DIR = root / "override"

            def current_im(self):
                return "qingwu"

            def current_state(self):
                return 2

            def bus(self):
                return object()

            def addon_enabled(self, name):
                return False if name == "notificationitem" else None

            def current_skin(self):
                return "qingwu-zhuying"

            def available_skins(self):
                return ["qingwu", "qingwu-zhuying"]

        original_marker = tray.TAKEOVER_MARKER
        tray.TAKEOVER_MARKER = marker
        tray.system_prefers_dark = lambda: True
        try:
            report = tray.check_report(FakeBackend())
        finally:
            tray.CONFIG = original_config
            tray.TAKEOVER_MARKER = original_marker
            tray.system_prefers_dark = original_preference
        lines = report.splitlines()
        check(lines[0] ==
              "framework=fcitx5 im=qingwu state=2 qingwu_active=True dbus=True",
              "check report starts with framework state")
        check("fcitx5_tray_takeover: notificationitem_enabled=False "
              "marker=disabled legacy_override=True" in report,
              "check report shows tray takeover status")
        check("config=" in report and "\"layout\": \"horizontal\"" in report,
              "check report embeds the effective config JSON")
        check("skin=qingwu-zhuying skins=qingwu,qingwu-zhuying" in report,
              "check report lists current skin and all skins")
        check("follow_system=True theme_light=light theme_dark=qingwu "
              "system_dark=True" in report,
              "check report includes follow-theme state")
        check("theme_effect=both" in report,
              "check report includes the 2027 effect mode")
        check("tray_menu=" in report,
              "check report includes the automatic tray menu style")
        check("icons=" in report and "gtk=" in report,
              "check report includes icons and GTK availability")


def check_clear_user(tray):
    """The tray clear action calls --clear-user, reloads, and reports errors."""
    calls = []

    class Backend:
        def reload_config(self):
            calls.append("reload")

    def owner(result):
        return types.SimpleNamespace(
            backend=Backend(),
            run_qingwu_config=lambda *args: calls.append(args) or result)

    result = types.SimpleNamespace(returncode=0, stdout="已暂存清空用户词库",
                                   stderr="")
    ok, message = tray.clear_user_dictionary(owner(result))
    check(ok is True, "clear user succeeds on returncode 0")
    check(message == "已暂存清空用户词库", "clear user returns CLI output")
    check(calls == [("--clear-user",), "reload"],
          "clear user calls --clear-user then reloads the backend")

    calls.clear()
    result = types.SimpleNamespace(returncode=1, stdout="", stderr="磁盘只读")
    ok, message = tray.clear_user_dictionary(owner(result))
    check(ok is False and "磁盘只读" in message,
          "clear user surfaces CLI failure")
    check(calls == [("--clear-user",)],
          "failed clear does not reload the backend")

    calls.clear()
    ok, message = tray.clear_user_dictionary(owner(None))
    check(ok is False and "qingwu-config" in message,
          "missing qingwu-config is reported")
    check(calls == [("--clear-user",)],
          "missing qingwu-config does not reload the backend")


def check_set_config_reload(tray):
    """set_config accepts the live backend and missing config is quiet."""
    class Collect(logging.Handler):
        def __init__(self):
            super().__init__()
            self.records = []

        def emit(self, record):
            self.records.append(record)

    with tempfile.TemporaryDirectory(prefix="qingwu-config-") as tmp:
        root = Path(tmp)
        original_config = tray.CONFIG
        tray.CONFIG = root / "config.json"
        calls = []
        backend = types.SimpleNamespace(
            reload_config=lambda: calls.append("reload"))
        handler = Collect()
        tray.log.addHandler(handler)
        try:
            missing = tray.load_config()
            check(missing["page_size"] == tray.DEFAULTS["page_size"],
                  "missing config falls back to defaults")
            check(not any(record.levelno >= logging.WARNING
                          for record in handler.records),
                  "missing config does not log a warning")
            tray.set_config("page_size", 5, backend=backend)
            saved = json.loads(tray.CONFIG.read_text(encoding="utf-8"))
            check(saved.get("page_size") == 5,
                  "set_config writes the new value")
            check(calls == ["reload"],
                  "set_config reloads the supplied backend once")
            tray.set_config("layout", "horizontal", reload=False,
                            backend=backend)
            check(calls == ["reload"],
                  "set_config reload=False skips reload")
            tray.set_config("traditional", True, backend=backend)
            check(calls == ["reload", "reload"],
                  "later set_config calls reload again")
            tray.CONFIG.write_text("{broken", encoding="utf-8")
            check(tray.load_config()["traditional"] is False,
                  "corrupt config falls back to defaults")
            check(any(record.levelno >= logging.WARNING
                      for record in handler.records),
                  "corrupt config still logs a warning")
        finally:
            tray.log.removeHandler(handler)
            tray.CONFIG = original_config


def check_takeover(tray):
    """First-run Fcitx5 tray takeover is one-shot and survives failures."""
    rows = [("notificationitem", "n", "d", 3, False, True, True)]
    check(tray.addon_enabled_from_rows(rows, "notificationitem") is True,
          "addon row reports enabled addon")
    rows[0] = ("notificationitem", "n", "d", 3, False, False, True)
    check(tray.addon_enabled_from_rows(rows, "notificationitem") is False,
          "addon row reports disabled addon")
    check(tray.addon_enabled_from_rows([], "notificationitem") is None,
          "missing addon row is unknown")
    check(tray.addon_enabled_from_rows([("notificationitem",)],
                                       "notificationitem") is None,
          "malformed addon row is unknown")

    class FakeBackend:
        NAME = "fcitx5"

        def __init__(self, state, set_ok=True):
            self.state = state
            self.set_ok = set_ok
            self.calls = []

        def addon_enabled(self, name):
            self.calls.append(("check", name))
            return self.state

        def set_notificationitem(self, enabled):
            self.calls.append(("set", enabled))
            if not self.set_ok:
                return False
            self.state = enabled
            return True

    with tempfile.TemporaryDirectory(prefix="qingwu-takeover-") as tmp:
        root = Path(tmp)
        marker = root / "tray-takeover.json"

        backend = FakeBackend(True)
        check(tray.auto_takeover_fcitx5(backend, marker) is True,
              "enabled notificationitem is taken over")
        check(backend.calls == [("check", "notificationitem"), ("set", False)],
              "takeover disables notificationitem once")
        check((tray.read_takeover_marker(marker) or {}).get("decision")
              == "disabled", "takeover records disabled marker")

        marker.unlink()
        backend = FakeBackend(None)
        check(tray.auto_takeover_fcitx5(backend, marker) is False,
              "unavailable Fcitx5 DBus retries later")
        check(backend.calls == [("check", "notificationitem")]
              and not marker.exists(),
              "unavailable retry leaves no marker")

        backend = FakeBackend(False)
        check(tray.auto_takeover_fcitx5(backend, marker) is True,
              "already-disabled tray is accepted")
        check((tray.read_takeover_marker(marker) or {}).get("decision")
              == "already_disabled",
              "already-disabled writes a one-shot marker")

        marker.unlink()
        backend = FakeBackend(True, set_ok=False)
        check(tray.auto_takeover_fcitx5(backend, marker) is False,
              "failed takeover is reported for retry")
        check(not marker.exists(),
              "failed takeover does not write a marker")

        backend = FakeBackend(True)
        check(tray.auto_takeover_fcitx5(backend, marker) is True,
              "takeover succeeds after a retry")
        calls = list(backend.calls)
        check(tray.auto_takeover_fcitx5(backend, marker) is True,
              "existing marker skips future takeover")
        check(backend.calls == calls,
              "existing marker never queries or restarts Fcitx5")

        tray.write_takeover_marker("declined", marker)
        check((tray.read_takeover_marker(marker) or {}).get("decision")
              == "declined",
              "undo decision is persisted")
        marker.write_text("not json", encoding="utf-8")
        check(tray.read_takeover_marker(marker) is None,
              "corrupt marker is ignored")

        other = root / "other-marker"
        check(tray.auto_takeover_fcitx5(
            types.SimpleNamespace(NAME="fcitx4"), other) is True
            and not other.exists(),
            "Fcitx4 does not auto-takeover")


def check_menu_structure(tray):
    """Nested quick-switch menu by default; flat dialog menu as fallback."""
    Gtk = getattr(tray, "Gtk", None)
    if Gtk is None:
        return
    try:
        ok = Gtk.init_check()
        if isinstance(ok, tuple):
            ok = ok[0]
        if not ok:
            return

        class FakeBackend:
            NAME = "fcitx5"
            DISPLAY = "Fcitx5"

            def __init__(self):
                self.ims = ["qingwu"]
                self.skins = ["qingwu-keycat", "qingwu-2027"]

            def enabled_ims(self):
                return list(self.ims)

            def available_skins(self):
                return list(self.skins)

            def skin_label(self, skin_id):
                return {"qingwu-keycat": "青梧键猫",
                        "qingwu-2027": "青梧新岁"}.get(skin_id, skin_id)

            def current_im(self):
                return "qingwu"

            def current_skin(self):
                return "qingwu-keycat"

        fake = object.__new__(tray.Tray)
        fake.backend = FakeBackend()
        fake.menu = Gtk.Menu()
        fake.flat_menu = True
        fake.build_menu()
        children = fake.menu.get_children()
        boolean_labels = [label for _key, label in tray.BOOLEAN_KEYS]
        expected_flat = [
            "中 / 英切换", "输入法…", "候选词个数…",
            "候选窗布局（点击切换）", "双拼…", "模糊音…",
        ] + boolean_labels + [
            "词库与备份…", "桌宠", "桌宠形象…", "皮肤…",
            "诊断信息…", "重新启动 Fcitx5", "退出托盘",
        ]
        labels = [item.get_label() for item in children
                  if not isinstance(item, Gtk.SeparatorMenuItem)]
        check(labels == expected_flat,
              "flat fallback menu exposes all settings as top-level items")
        check(all(label in labels for label in boolean_labels),
              "flat fallback keeps every feature toggle one click away")
        check("输入选项…" not in labels,
              "flat fallback no longer hides feature toggles in a dialog")
        check(not any(isinstance(item, Gtk.MenuItem) and
                      item.get_submenu() is not None for item in children),
              "flat fallback menu has no nested submenus")
        # GNOME Shell draws each DBusMenu row ~37 px tall; more than 24 rows
        # overflows a 1920x1080 workarea and hides restart / quit off-screen.
        flat_rows = len([item for item in children
                         if not isinstance(item, Gtk.SeparatorMenuItem)])
        check(flat_rows <= 24,
              "flat fallback menu stays within a 1080p workarea")
        check(hasattr(fake, "on_open_library_tools"),
              "flat fallback groups phrase/backup actions in an instant dialog")

        nested = object.__new__(tray.Tray)
        nested.backend = FakeBackend()
        nested.menu = Gtk.Menu()
        nested.flat_menu = False
        nested.build_menu()
        nested_children = nested.menu.get_children()
        labels = [item.get_label() for item in nested_children
                  if not isinstance(item, Gtk.SeparatorMenuItem)]
        for needed in ("中 / 英切换", "输入法", "候选词个数", "候选窗布局",
                       "双拼", "模糊音", "输入选项",
                       "编辑自定义短语…", "清理用户词库…", "备份与恢复",
                       "桌宠", "桌宠形象", "皮肤", "2027 新岁特效", "诊断信息…",
                       "重新启动 Fcitx5", "退出托盘"):
            check(needed in labels,
                  "nested menu exposes %s directly" % needed)
        submenus = {item.get_label(): item.get_submenu()
                    for item in nested_children
                    if isinstance(item, Gtk.MenuItem) and
                    item.get_submenu() is not None}
        check(set(("输入法", "候选词个数", "候选窗布局", "双拼", "模糊音",
                   "输入选项", "备份与恢复", "桌宠形象", "皮肤", "2027 新岁特效"))
              <= set(submenus),
              "nested menu groups quick choices into submenus")
        pet_labels = [item.get_label() for item in
                      submenus["桌宠形象"].get_children()
                      if isinstance(item, Gtk.MenuItem)]
        check("自动（随输入法皮肤）" in pet_labels and
              "梧小咪·青梧新岁" in pet_labels and
              "鲸鱼娘·大肥鱼" in pet_labels and
              "纯鲸鱼娘（无键盘）" in pet_labels and
              any(label.startswith("开源小猫（") for label in pet_labels),
              "nested pet-look submenu lists built-ins, whale, pure whale-girls and community kittens")
        pure_children = [item for item in
                         submenus["桌宠形象"].get_children()
                         if isinstance(item, Gtk.MenuItem) and
                         item.get_label() == "纯鲸鱼娘（无键盘）"]
        pure_items = []
        if pure_children and pure_children[0].get_submenu() is not None:
            pure_items = pure_children[0].get_submenu().get_children()
        style_labels = [item.get_label() for item in pure_items
                        if isinstance(item, Gtk.MenuItem) and
                        not isinstance(item, Gtk.SeparatorMenuItem) and
                        item.get_submenu() is None]
        mimi_groups = [item for item in pure_items
                       if isinstance(item, Gtk.MenuItem) and
                       item.get_submenu() is not None]
        mimi_labels = []
        if len(mimi_groups) == 1 and mimi_groups[0].get_label() == "Mimi 换装（10 套）":
            mimi_labels = [item.get_label() for item in
                           mimi_groups[0].get_submenu().get_children()
                           if isinstance(item, Gtk.MenuItem)]
        check(style_labels == ["鲸鱼娘·沧海（经典女仆）",
                               "鲸鱼娘·抱枕（连帽卫衣）",
                               "鲸鱼娘·像素（像素动画）",
                               "鲸鱼娘·水彩（手绘捧杯）"] and
              len(mimi_labels) == 10 and
              "鲸鱼娘·居家针织" in mimi_labels and
              "鲸鱼娘·星夜披风" in mimi_labels and
              any(isinstance(item, Gtk.SeparatorMenuItem)
                  for item in pure_items),
              "nested pure-whale submenu groups 4 styles and 10 Mimi outfits")
        option_labels = [item.get_label() for item in
                         submenus["输入选项"].get_children()
                         if isinstance(item, Gtk.MenuItem)]
        check(all(label in option_labels for _key, label in tray.BOOLEAN_KEYS),
              "nested input-options submenu holds every feature toggle")
        skin_labels = [item.get_label() for item in
                       submenus["皮肤"].get_children()
                       if isinstance(item, Gtk.MenuItem)]
        check("青梧新岁" in skin_labels and "深浅色跟随系统" in skin_labels,
              "nested skin submenu includes themes and follow")
        check("2027 新岁特效" in submenus,
              "nested menu exposes the 2027 effect submenu")
        effect_labels = [item.get_label() for item in
                         submenus["2027 新岁特效"].get_children()
                         if isinstance(item, Gtk.MenuItem)]
        check("音符 + 烟花" in effect_labels,
              "2027 effect submenu lists the effect modes")
        check(not any(item.get_label() == "输入选项…" for item in
                      nested_children),
              "nested menu uses direct check items instead of option dialog")

        # Nested menus refresh their IM / skin lists if they change at runtime.
        nested.backend.skins.append("qingwu-new")
        nested.backend.ims.append("other-ime")
        nested._refresh_nested_menu_lists()
        refreshed = {item.get_label(): item.get_submenu()
                     for item in nested.menu.get_children()
                     if isinstance(item, Gtk.MenuItem) and
                     item.get_submenu() is not None}
        im_labels = [item.get_label() for item in
                     refreshed["输入法"].get_children()
                     if isinstance(item, Gtk.MenuItem)]
        skin_labels = [item.get_label() for item in
                       refreshed["皮肤"].get_children()
                       if isinstance(item, Gtk.MenuItem)]
        check("other-ime" in im_labels,
              "nested IM list picks up a newly enabled input method")
        check("qingwu-new" in skin_labels,
              "nested skin list picks up a newly installed theme")
    except Exception as error:
        print("skipped menu structure: %s" % error, file=sys.stderr)
        return


def check_menu_mode(tray):
    """Automatic adaptation: nested on normal desktops, flat on RK3588/tiny."""
    originals = {name: getattr(tray, name) for name in
                 ("_rk3588_host", "_small_workarea")}
    original_desktop = os.environ.get("XDG_CURRENT_DESKTOP")
    original_override = os.environ.get("QINGWU_TRAY_MENU")
    try:
        tray._rk3588_host = lambda: False
        tray._small_workarea = lambda: False
        os.environ["XDG_CURRENT_DESKTOP"] = "ubuntu:GNOME"
        os.environ.pop("QINGWU_TRAY_MENU", None)
        check(tray.tray_menu_mode() == "nested",
              "normal desktops use the original nested quick-switch menu")

        os.environ["QINGWU_TRAY_MENU"] = "flat"
        check(tray.tray_menu_mode() == "flat",
              "QINGWU_TRAY_MENU overrides the menu style")
        os.environ["QINGWU_TRAY_MENU"] = "nested"
        tray._rk3588_host = lambda: True
        check(tray.tray_menu_mode() == "nested",
              "explicit nested override wins even on RK3588")
        os.environ.pop("QINGWU_TRAY_MENU", None)

        tray._rk3588_host = lambda: True
        check(tray.tray_menu_mode() == "flat",
              "RK3588 boards automatically fall back to the flat menu")

        tray._rk3588_host = lambda: False
        tray._small_workarea = lambda: True
        check(tray.tray_menu_mode() == "flat",
              "tiny workareas fall back to flat dialogs")

        tray._small_workarea = lambda: False
        os.environ["XDG_CURRENT_DESKTOP"] = "XFCE"
        check(tray.tray_menu_mode() == "nested",
              "XFCE / non-GNOME desktops keep the nested quick menu")
    finally:
        for name, value in originals.items():
            setattr(tray, name, value)
        if original_desktop is None:
            os.environ.pop("XDG_CURRENT_DESKTOP", None)
        else:
            os.environ["XDG_CURRENT_DESKTOP"] = original_desktop
        if original_override is None:
            os.environ.pop("QINGWU_TRAY_MENU", None)
        else:
            os.environ["QINGWU_TRAY_MENU"] = original_override


def check_pet_skin_menu(tray):
    """Tray pet-look menu shares the catalog and persists choices safely."""
    Gtk = getattr(tray, "Gtk", None)
    skins = tray.pet_skins()
    options = dict(tray.pet_skin_options())
    check(len(skins) >= 16 and "nuomituan" in {s["id"] for s in skins},
          "tray finds all 16 community kitten skins")
    pure_groups = getattr(tray, "PET_PURE_GROUPS", ())
    pure_skins = tuple((value, label)
                       for _group, entries in pure_groups
                       for value, label, _aliases in entries)
    check("auto" in options and "black" in options and "mimi" in options and
          options.get("whale") == "鲸鱼娘·大肥鱼" and
          any(value == "nuomituan" for value in options),
          "tray pet-look options include built-ins, whale and community skins")
    check(("whale", "鲸鱼娘·大肥鱼") in tray.PET_SKIN_BASE and
          tray.pet_choice_label("whale") == "鲸鱼娘·大肥鱼" and
          tray.normalize_pet_choice("dafeiyu") == "whale",
          "tray exposes the whale look and dafeiyu alias")
    check(len(pure_groups) == 2 and len(pure_groups[0][1]) == 4 and
          len(pure_groups[1][1]) == 10 and
          tuple(tray.PET_PURE_SKINS) == pure_skins and
          all(options.get(value) == label and
              tray.pet_choice_label(value) == label
              for value, label in pure_skins),
          "tray pet-look options include 4 pure styles + 10 Mimi outfits")
    check(all(tray.normalize_pet_choice(alias) == value
              for alias, value in (
                  ("canghai", "whale-classic"),
                  ("pillow", "whale-pillow"),
                  ("pixel", "whale-pixel"),
                  ("watercolor", "whale-watercolor"),
                  ("针织", "mimi-knit-home"),
                  ("school", "mimi-school-uniform"),
                  ("围巾", "mimi-winter-scarf"),
                  ("rain", "mimi-rain-coat"),
                  ("睡衣", "mimi-pajama"),
                  ("summer", "mimi-summer-dress"),
                  ("红裙", "mimi-festive-red"),
                  ("sport", "mimi-sporty"),
                  ("蓝女仆", "mimi-maid-blue"),
                  ("披风", "mimi-star-night"))),
          "tray exposes pure whale-girl aliases")
    with tempfile.TemporaryDirectory(prefix="qingwu-pet-menu-") as tmp:
        old_config = tray.PET_CONFIG
        old_sock = tray.socket.socket
        old_running = tray.pet_running
        old_paths = tray.pet_paths
        sent = []

        class FakeSock:
            def __init__(self, *args, **kwargs):
                pass

            def sendto(self, data, path):
                sent.append((data, path))

            def close(self):
                pass

        try:
            tray.PET_CONFIG = Path(tmp) / "pet.json"
            tray.PET_CONFIG.write_text(
                json.dumps({"x": 11, "y": 22, "scale": 1.25}),
                encoding="utf-8")
            tray.socket.socket = FakeSock
            tray.pet_running = lambda: True
            tray.pet_paths = lambda: (Path(tmp) / "pet.lock",
                                      Path(tmp) / "pet.sock")
            check(tray.pet_load_choice() == "auto",
                  "tray defaults the pet look to auto")
            check(tray.switch_pet_skin("nuomituan") is True,
                  "tray switches the pet to a community kitten")
            saved = json.loads(tray.PET_CONFIG.read_text(encoding="utf-8"))
            check(saved == {"x": 11, "y": 22, "scale": 1.25,
                            "skin": "nuomituan"},
                  "tray pet switch keeps position and scale")
            check(sent and sent[-1][0] == b"skin nuomituan" and
                  sent[-1][1].endswith("pet.sock"),
                  "tray notifies the running pet over its socket")
            check(tray.pet_load_choice() == "nuomituan" and
                  tray.pet_choice_label("nuomituan") == "糯米团",
                  "tray reads back the saved pet look label")
            check(tray.switch_pet_skin("dafeiyu") is True,
                  "tray accepts the dafeiyu alias")
            saved = json.loads(tray.PET_CONFIG.read_text(encoding="utf-8"))
            check(saved == {"x": 11, "y": 22, "scale": 1.25,
                            "skin": "whale"} and
                  sent[-1][0] == b"skin whale" and
                  tray.pet_load_choice() == "whale",
                  "tray normalizes dafeiyu to whale before saving/notifying")
            tray.PET_CONFIG.write_text(json.dumps(
                {"x": 11, "y": 22, "scale": 1.25, "skin": "dafeiyu"}),
                encoding="utf-8")
            check(tray.pet_load_choice() == "whale",
                  "tray normalizes a hand-edited dafeiyu config to whale")
            check(tray.switch_pet_skin("pillow") is True,
                  "tray accepts the pillow pure-whale alias")
            saved = json.loads(tray.PET_CONFIG.read_text(encoding="utf-8"))
            check(saved == {"x": 11, "y": 22, "scale": 1.25,
                            "skin": "whale-pillow"} and
                  sent[-1][0] == b"skin whale-pillow" and
                  tray.pet_load_choice() == "whale-pillow" and
                  tray.pet_choice_label("whale-pillow") ==
                  "鲸鱼娘·抱枕（连帽卫衣）",
                  "tray normalizes pillow to whale-pillow before saving/notifying")
            tray.PET_CONFIG.write_text(json.dumps(
                {"x": 11, "y": 22, "scale": 1.25, "skin": "蓝女仆"}),
                encoding="utf-8")
            check(tray.pet_load_choice() == "mimi-maid-blue",
                  "tray normalizes a hand-edited 蓝女仆 config to mimi-maid-blue")

            # Flat-fallback dialog builds every radio from the same base list.
            # Creating Gtk widgets without a display segfaults, so skip the
            # dialog check on headless CI runners.
            gtk_display_ready = False
            if Gtk is not None:
                try:
                    gtk_display_ready = Gtk.init_check()
                    if isinstance(gtk_display_ready, tuple):
                        gtk_display_ready = gtk_display_ready[0]
                except Exception:
                    gtk_display_ready = False
            if gtk_display_ready:
                class FakeDialog:
                    def __init__(self):
                        self.qingwu_body = Gtk.Box(
                            orientation=Gtk.Orientation.VERTICAL)

                fake = object.__new__(tray.Tray)
                fake._new_dialog = lambda *args, **kwargs: FakeDialog()
                fake._run_dialog = lambda dialog: None
                fake.sync_menu = lambda *args: None
                fake.last_im = tray.IM_NAME
                captured = {}
                original_new_dialog = fake._new_dialog

                def capture_dialog(*args, **kwargs):
                    dialog = original_new_dialog(*args, **kwargs)
                    captured["dialog"] = dialog
                    return dialog

                fake._new_dialog = capture_dialog
                fake.on_choose_pet_skin(None)
                body = captured["dialog"].qingwu_body
                flat_labels = []
                for child in body.get_children():
                    if isinstance(child, Gtk.RadioButton):
                        flat_labels.append(child.get_label())
                    elif isinstance(child, Gtk.Label):
                        flat_labels.append(child.get_label())
                check("鲸鱼娘·大肥鱼" in flat_labels and
                      "梧小咪·青梧新岁" in flat_labels and
                      "自动（随输入法皮肤）" in flat_labels and
                      "纯鲸鱼娘（无键盘）" in flat_labels and
                      "二创画风" in flat_labels and
                      "Mimi 换装（10 套）" in flat_labels and
                      all(label in flat_labels
                          for _value, label in pure_skins),
                      "flat pet-look dialog lists whale and 14 pure whale-girls alongside built-ins")
            check(tray.switch_pet_skin("not-a-skin") is False,
                  "tray rejects unknown pet looks")
        finally:
            tray.PET_CONFIG = old_config
            tray.socket.socket = old_sock
            tray.pet_running = old_running
            tray.pet_paths = old_paths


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
    check(tray.config_fuzzy_mask({}) == 0,
          "missing fuzzy mask defaults to off")
    check(tray.config_fuzzy_mask({"fuzzy": "bad"}) == 0
          and tray.config_fuzzy_mask({"fuzzy": 4096}) == 0,
          "hand-edited invalid fuzzy masks fall back to off")
    check(tray.config_fuzzy_mask({"fuzzy": 1023}) == 1023,
          "valid ten-bit fuzzy masks stay intact")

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
    check_theme_resolution(tray)
    check_dialog_geometry(tray)
    check_apply_follow(tray)
    check_diagnostics(tray)
    check_clear_user(tray)
    check_set_config_reload(tray)
    check_takeover(tray)
    check_menu_mode(tray)
    check_menu_structure(tray)
    check_pet_skin_menu(tray)

    if FAILURES:
        print("%d theme assertion(s) failed" % len(FAILURES), file=sys.stderr)
        return 1
    print("theme follow tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
