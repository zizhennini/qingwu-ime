#!/usr/bin/python3
"""Headless tests for the qingwu-2027 key effects in qingwu-tray.

Covers the fx.sock protocol, cursor-rect placement, skin/style gating, the
particle lifetime/cap model and deterministic Cairo rendering. Skips (77) when
Gtk / AppIndicator / Cairo is unavailable, like tools/theme_follow_test.py.
"""
import importlib.machinery
import importlib.util
import json
import os
import socket
import sys
import tempfile
import types
from pathlib import Path

try:
    import cairo
except ImportError:
    print("skipped: python3-cairo is unavailable", file=sys.stderr)
    raise SystemExit(77)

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


def render_particles(tray, state):
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32,
                                 tray.FX_VIEW_WIDTH, tray.FX_VIEW_HEIGHT)
    cr = cairo.Context(surface)
    cr.set_operator(cairo.OPERATOR_SOURCE)
    cr.set_source_rgba(0, 0, 0, 0)
    cr.paint()
    cr.set_operator(cairo.OPERATOR_OVER)
    state.render(cr)
    surface.flush()
    return bytes(surface.get_data())


def alpha_stats(data):
    opaque = sum(1 for index in range(3, len(data), 4) if data[index] > 8)
    return opaque


def check_protocol(tray):
    parsed = tray.parse_fx_event("key 68 120 240 2 22")
    check(parsed == ("key", 0x68, (120, 240, 2, 22)),
          "key datagram parses keysym and cursor rect")
    parsed = tray.parse_fx_event("commit 120 240 2 22")
    check(parsed == ("commit", 0, (120, 240, 2, 22)),
          "commit datagram parses cursor rect")
    check(tray.parse_fx_event("key zz 1 2 3 4") is None,
          "malformed hex keysym is ignored")
    check(tray.parse_fx_event("commit 1 2") is None,
          "short commit datagram is ignored")
    check(tray.parse_fx_event("") is None, "empty line is ignored")

    original_fx = os.environ.get("QINGWU_FX_SOCKET")
    original_runtime = os.environ.get("XDG_RUNTIME_DIR")
    try:
        os.environ["QINGWU_FX_SOCKET"] = "/tmp/custom-fx.sock"
        check(tray.fx_socket_path() == Path("/tmp/custom-fx.sock"),
              "QINGWU_FX_SOCKET overrides the socket path")
        os.environ.pop("QINGWU_FX_SOCKET", None)
        os.environ["XDG_RUNTIME_DIR"] = "/run/user/test"
        check(tray.fx_socket_path() == Path("/run/user/test/qingwu/fx.sock"),
              "fx socket follows XDG_RUNTIME_DIR")
        os.environ.pop("XDG_RUNTIME_DIR", None)
        check(tray.fx_socket_path() is None,
              "no runtime directory means no fx socket")
    finally:
        if original_fx is not None:
            os.environ["QINGWU_FX_SOCKET"] = original_fx
        else:
            os.environ.pop("QINGWU_FX_SOCKET", None)
        if original_runtime is not None:
            os.environ["XDG_RUNTIME_DIR"] = original_runtime
        else:
            os.environ.pop("XDG_RUNTIME_DIR", None)


def check_geometry(tray):
    bounds = [(0, 0, 1920, 1080), (1920, 0, 1280, 1024)]
    check(tray.fx_rect_anchor((500, 400, 2, 20), bounds) == (501.0, 410.0),
          "cursor rect centre becomes the anchor")
    check(tray.fx_rect_anchor((325, 254, 0, 50), bounds) == (325.0, 279.0),
          "zero-width X11 caret rect anchors on the caret edge")
    check(tray.fx_rect_anchor((500, 400, 2, 0), bounds) == (501.0, 400.0),
          "zero-height cursor rect stays usable")
    check(tray.fx_rect_anchor((0, 0, 0, 0), bounds) is None,
          "empty cursor rect is rejected in favour of the fallback")
    check(tray.fx_rect_anchor((5000, 5000, 2, 20), bounds) is None,
          "off-screen cursor rect is rejected")
    check(tray.fx_rect_anchor((2000, 300, 2, 20), bounds) == (2001.0, 310.0),
          "secondary monitor coordinates are accepted")

    fallback = tray.fx_fallback_anchor((0, 0, 1920, 1080))
    check(fallback == (1820.0, 972.0),
          "fallback anchor sits near the workarea corner")

    win_x, win_y, local_x, local_y = tray.fx_place_window(
        960, 600, (0, 31, 1920, 1049))
    check((win_x, win_y) == (780, 395),
          "popup is centred around the caret anchor")
    check((local_x, local_y) == (180.0, 205.0),
          "local anchor stays at the designed position")
    check(31 <= win_y and win_y + tray.FX_VIEW_HEIGHT <= 1080,
          "popup stays inside the monitor workarea")

    win_x, win_y, local_x, local_y = tray.fx_place_window(
        1910, 20, (0, 31, 1920, 1049))
    check(win_x + tray.FX_VIEW_WIDTH <= 1920 and win_y >= 31,
          "popup is clamped at the right/top screen edges")
    check((local_x, local_y) != (180.0, 205.0),
          "local anchor shifts when the popup is clamped")

    win_x, win_y, _lx, _ly = tray.fx_place_window(
        -1200, 500, (-1280, 0, 1280, 1024))
    check(-1280 <= win_x and win_x + tray.FX_VIEW_WIDTH <= 0,
          "popup clamps onto a monitor left of the primary origin")


def check_display_geometry(tray):
    """The primary monitor is an object, not index 0, on multi-monitor desktops."""
    class Geometry:
        def __init__(self, x, y, width, height):
            self.x, self.y = x, y
            self.width, self.height = width, height

    class Monitor:
        def __init__(self, x, y, width, height, workarea):
            self._geometry = Geometry(x, y, width, height)
            self._workarea = workarea

        def get_geometry(self):
            return self._geometry

        def get_workarea(self):
            return self._workarea

    class Display:
        def __init__(self, monitors, primary):
            self._monitors = monitors
            self._primary = primary

        def get_n_monitors(self):
            return len(self._monitors)

        def get_monitor(self, index):
            return self._monitors[index]

        def get_primary_monitor(self):
            return self._primary

    m0 = Monitor(0, 0, 1920, 1080, (0, 0, 1920, 1050))
    m1 = Monitor(1920, 0, 1920, 1080, (1920, 30, 1920, 1050))
    display = Display([m0, m1], m1)
    original_gdk = tray.Gdk
    try:
        tray.Gdk = types.SimpleNamespace(
            Display=types.SimpleNamespace(get_default=lambda: display))
        overlay = object.__new__(tray.SkinFxOverlay)
        got_display, area, bounds = overlay._display_geometry()
        check(got_display is display and area == m1._workarea,
              "effect fallback uses the primary monitor object, not monitor 0")
        check(bounds == [(0, 0, 1920, 1080), (1920, 0, 1920, 1080)],
              "all monitor bounds are collected for caret validation")
    finally:
        tray.Gdk = original_gdk


def check_particle_model(tray):
    notes_only = tray.ThemeFxState("notes", seed=2027)
    notes_only.on_key((180.0, 205.0))
    kinds = [p["kind"] for p in notes_only.particles]
    check(kinds.count("note") == 1 and "ring" in kinds and
          "spark" not in kinds,
          "notes mode turns a key into a jumping note and soft ripple")
    notes_only.on_commit((180.0, 205.0))
    kinds = {p["kind"] for p in notes_only.particles}
    check("ring" in kinds and "spark" not in kinds,
          "notes mode commit adds notes/ring without fireworks")

    fireworks = tray.ThemeFxState("fireworks", seed=2027)
    fireworks.on_key((180.0, 205.0))
    check(any(p["kind"] == "spark" for p in fireworks.particles),
          "fireworks mode turns every key into a mini burst")
    check(not any(p["kind"] == "note" for p in fireworks.particles),
          "fireworks mode has no notes")
    before = len(fireworks.particles)
    fireworks.on_commit((180.0, 205.0))
    check(len(fireworks.particles) > before + 30,
          "commit fires a full firework burst")
    check(any(p["kind"] == "ring" for p in fireworks.particles)
          and any(p["kind"] == "flash" for p in fireworks.particles),
          "firework includes expanding rings and a flash")
    check(len(fireworks.particles) <= tray.FX_MAX_PARTICLES,
          "particle count stays under the cap")

    both = tray.ThemeFxState("both", seed=7)
    both.on_key((180.0, 205.0))
    check(sum(p["kind"] == "note" for p in both.particles) == 1 and
          any(p["kind"] == "ring" for p in both.particles),
          "both mode starts with a note on key")
    both.on_commit((180.0, 205.0))
    check(any(p["kind"] == "spark" for p in both.particles),
          "both mode fires a firework on commit")
    check(not any(p["kind"] == "note" for p in both.particles),
          "commit clears floating notes so notes and fireworks do not mix")

    off = tray.ThemeFxState("off", seed=7)
    off.on_key((180.0, 205.0))
    off.on_commit((180.0, 205.0))
    check(not off.particles, "off mode ignores key and commit events")

    spam = tray.ThemeFxState("both", seed=7)
    for _ in range(120):
        spam.on_key((180.0, 205.0))
        spam.on_commit((180.0, 205.0))
    check(0 < len(spam.particles) <= tray.FX_MAX_PARTICLES,
          "rapid typing trims old particles instead of growing forever")

    dying = tray.ThemeFxState("fireworks", seed=7)
    dying.on_commit((180.0, 205.0))
    for _ in range(80):
        dying.step(1 / 30)
    check(not dying.particles,
          "all particles expire after their lifetime")


def check_renderer(tray):
    state = tray.ThemeFxState("both", seed=2027)
    state.on_key((180.0, 195.0))
    state.on_commit((180.0, 195.0))
    for _ in range(8):
        state.step(1 / 60)
    data = render_particles(tray, state)
    covered = alpha_stats(data)
    check(covered > 200,
          "idle-after-event frame paints notes and fireworks")
    check(all(data[index] == 0 for index in range(3, 4 * 300, 4)),
          "background corners stay transparent")

    # Same seed + same events produce identical pixels (tests and previews are
    # deterministic); stepping changes the frame.
    twin = tray.ThemeFxState("both", seed=2027)
    twin.on_key((180.0, 195.0))
    twin.on_commit((180.0, 195.0))
    for _ in range(8):
        twin.step(1 / 60)
    check(render_particles(tray, twin) == data,
          "renderer output is deterministic for a fixed seed")
    state.step(0.20)
    check(render_particles(tray, state) != data,
          "animation advances the rendered frame")
    for _ in range(80):
        state.step(1 / 30)
    check(alpha_stats(render_particles(tray, state)) == 0,
          "expired state renders a fully transparent frame")

    # All styles render something without throwing; off stays empty.
    for style in ("notes", "fireworks"):
        styled = tray.ThemeFxState(style, seed=3)
        styled.on_key((180.0, 205.0))
        styled.on_commit((180.0, 205.0))
        styled.step(0.12)
        check(alpha_stats(render_particles(tray, styled)) > 100,
              "%s style draws visible particles" % style)
    off = tray.ThemeFxState("off", seed=3)
    check(alpha_stats(render_particles(tray, off)) == 0,
          "off style draws nothing")


def check_overlay_gating(tray):
    with tempfile.TemporaryDirectory(prefix="qingwu-fx-") as tmp:
        root = Path(tmp)
        original_config = tray.CONFIG
        tray.CONFIG = root / "config.json"
        try:
            class FakeBackend:
                def __init__(self, skin):
                    self.skin = skin

                def current_skin(self):
                    return self.skin

            def make_overlay(skin, style="both"):
                tray.CONFIG.write_text(json.dumps({
                    "theme_effect": style,
                    "theme_follow_system": False,
                }), encoding="utf-8")
                fx = object.__new__(tray.SkinFxOverlay)
                fx.tray = types.SimpleNamespace(backend=FakeBackend(skin))
                fx.state = tray.ThemeFxState(style)
                fx.active = False
                fx.hidden = []
                fx.hide = lambda: fx.hidden.append("hide")
                shown, painted, ticks = [], [], []
                fx._resolve_anchor = lambda rect: (180.0, 205.0)
                fx._show_at = lambda anchor: shown.append(anchor)
                fx._paint = lambda: painted.append(True)
                fx._ensure_tick = lambda: ticks.append(True)
                return fx, shown, painted, ticks

            fx, shown, painted, ticks = make_overlay("qingwu-2027")
            check(fx.refresh_active() is True,
                  "effects activate for qingwu-2027")
            check(fx.handle_line("key 68 10 20 2 22") is True,
                  "active key datagram is handled")
            check(any(p["kind"] == "note" for p in fx.state.particles),
                  "handled key spawns a note")
            check(shown == [(180.0, 205.0)] and painted and ticks,
                  "handled event presents and schedules the overlay")
            check(fx.handle_line("commit 10 20 2 22") is True,
                  "active commit datagram is handled")
            check(any(p["kind"] == "spark" for p in fx.state.particles),
                  "handled commit adds fireworks")
            check(fx.handle_line("bogus") is False,
                  "malformed datagram is ignored")

            fx, _shown, _painted, _ticks = make_overlay("qingwu")
            check(fx.refresh_active() is False,
                  "effects stay off for other skins")
            before = len(fx.state.particles)
            check(fx.handle_line("key 68 10 20 2 22") is False,
                  "events for other skins are ignored")
            check(len(fx.state.particles) == before,
                  "ignored events spawn no particles")

            fx, _shown, _painted, _ticks = make_overlay(
                "qingwu-2027", style="off")
            check(fx.refresh_active() is False,
                  "off setting disables effects on qingwu-2027")
            check(fx.handle_line("key 68 10 20 2 22") is False,
                  "events are ignored when effects are off")

            fx, _shown, _painted, _ticks = make_overlay(
                "qingwu-2027", style="notes")
            check(fx.refresh_active() is True,
                  "notes style activates for qingwu-2027")
            fx.handle_line("key 68 10 20 2 22")
            check(all(p["kind"] in ("note", "ring") for p in fx.state.particles)
                  and any(p["kind"] == "note" for p in fx.state.particles),
                  "notes style spawns notes only")

            # Style changes while active update existing state; disabling hides.
            tray.CONFIG.write_text(json.dumps({"theme_effect": "off"}),
                                   encoding="utf-8")
            check(fx.refresh_active() is False and fx.hidden,
                  "switching effects off hides the overlay")
            tray.CONFIG.write_text(json.dumps({"theme_effect": "invalid"}),
                                   encoding="utf-8")
            check(fx.refresh_active() is True and fx.state.style == "both",
                  "unknown style falls back to the default without crashing")
        finally:
            tray.CONFIG = original_config


def check_overlay_socket(tray):
    with tempfile.TemporaryDirectory(prefix="qingwu-fx-sock-") as tmp:
        root = Path(tmp)
        socket_path = root / "fx.sock"
        original_socket = os.environ.get("QINGWU_FX_SOCKET")
        original_config = tray.CONFIG
        os.environ["QINGWU_FX_SOCKET"] = str(socket_path)
        tray.CONFIG = root / "config.json"
        tray.CONFIG.write_text(json.dumps({"theme_effect": "both"}),
                               encoding="utf-8")
        try:
            class FakeBackend:
                def current_skin(self):
                    return "qingwu-2027"

            fx = object.__new__(tray.SkinFxOverlay)
            fx.tray = types.SimpleNamespace(backend=FakeBackend())
            fx.window = None
            fx.area = None
            fx.state = tray.ThemeFxState("both", seed=2027)
            fx.active = False
            fx.sock = None
            fx.sock_path = None
            fx.sock_inode = None
            fx.watch = None
            fx.timer_id = 0
            fx.last_tick = 0.0
            fx.local_anchor = (180.0, 205.0)
            fx.window_origin = (0, 0)
            shown, painted, ticks = [], [], []
            fx._resolve_anchor = lambda rect: (180.0, 205.0)
            fx._show_at = lambda anchor: shown.append(anchor)
            fx._paint = lambda: painted.append(True)
            fx._ensure_tick = lambda: ticks.append(True)
            fx._open_socket()
            check(socket_path.exists(), "fx.sock is bound by the tray overlay")
            sender = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
            try:
                sender.sendto(b"key 68 100 200 2 22\ncommit 100 200 2 22",
                              str(socket_path))
            finally:
                sender.close()
            check(fx._on_socket_readable(None, None) is True,
                  "datagram socket keeps watching after reading")
            check(not any(p["kind"] == "note" for p in fx.state.particles) and
                  any(p["kind"] == "spark" for p in fx.state.particles),
                  "commit in the same datagram replaces notes with fireworks")
            check(shown and painted and ticks,
                  "socket events present and schedule the overlay")
            fx._close_socket()
            check(not socket_path.exists(),
                  "closing the tray removes its fx.sock")
        finally:
            if original_socket is not None:
                os.environ["QINGWU_FX_SOCKET"] = original_socket
            else:
                os.environ.pop("QINGWU_FX_SOCKET", None)
            tray.CONFIG = original_config


def check_fx_process_launch(tray):
    """The tray hosts effects in a separate XWayland child, not its own window."""
    launches = []

    class FakeProcess:
        def __init__(self, command, env):
            self.pid = 424242
            self.command = command
            self.env = env
            self.returncode = None
            self.terminated = False
            launches.append(self)

        def poll(self):
            return self.returncode

        def terminate(self):
            self.terminated = True
            self.returncode = -15

        def wait(self, timeout=None):
            return self.returncode

    original_popen = tray.subprocess.Popen
    original_skin = tray.THEME_FX_SKIN_ID
    try:
        def fake_popen(command, **kwargs):
            return FakeProcess(command, kwargs.get("env", {}))

        tray.subprocess.Popen = fake_popen
        fx = object.__new__(tray.Tray)
        fx.fx_process = None
        fx._fx_spawned_at = 0.0
        fx.ensure_fx_process()
        check(len(launches) == 1,
              "tray launches a dedicated effects child process")
        child = launches[0]
        check(child.command[-1] == "--fx",
              "effects child runs the --fx subcommand")
        check(child.env.get("GDK_BACKEND") == "x11",
              "effects child forces the XWayland backend for exact placement")
        check(child.env.get("QINGWU_FX_PARENT_PID") == str(os.getpid()),
              "effects child can exit when its parent tray dies")
        fx.ensure_fx_process()
        check(len(launches) == 1,
              "a running effects child is not spawned twice")
        fx.stop_fx_process()
        check(child.terminated and fx.fx_process is None,
              "stopping the tray terminates the effects child")

        # Skin gating controls whether the child is running at all.
        class Backend:
            def __init__(self, skin):
                self.skin = skin

            def current_skin(self):
                return self.skin

        original_config = tray.CONFIG
        with tempfile.TemporaryDirectory(prefix="qingwu-fx-launch-") as tmp:
            tray.CONFIG = Path(tmp) / "config.json"
            tray.CONFIG.write_text(json.dumps({"theme_effect": "both"}),
                                   encoding="utf-8")
            try:
                fx.backend = Backend("qingwu-keycat")
                fx._fx_spawned_at = 0.0
                fx.refresh_skin_fx()
                check(len(launches) == 1 and fx.fx_process is None,
                      "non-2027 skins keep the effects child stopped")
                fx.backend.skin = "qingwu-2027"
                fx.refresh_skin_fx()
                check(len(launches) == 2 and fx.fx_process is not None,
                      "selecting qingwu-2027 starts the effects child on demand")
                fx.refresh_skin_fx()
                check(len(launches) == 2 and fx.fx_process is not None,
                      "staying on qingwu-2027 keeps one child running")
                tray.CONFIG.write_text(json.dumps({"theme_effect": "off"}),
                                       encoding="utf-8")
                fx.refresh_skin_fx()
                check(launches[-1].terminated and fx.fx_process is None,
                      "effect mode off stops the child even on qingwu-2027")
                tray.CONFIG.write_text(json.dumps({"theme_effect": "notes"}),
                                       encoding="utf-8")
                fx._fx_spawned_at = 0.0
                fx.refresh_skin_fx()
                check(len(launches) == 3 and fx.fx_process is not None,
                      "re-enabling the effect restarts the child")
                fx.backend.skin = "qingwu-keycat"
                fx.refresh_skin_fx()
                check(launches[-1].terminated and fx.fx_process is None,
                      "switching away stops the effects child")
            finally:
                tray.CONFIG = original_config
    finally:
        tray.subprocess.Popen = original_popen
        tray.THEME_FX_SKIN_ID = original_skin


def check_click_through(tray):
    calls = []

    class Widget:
        def input_shape_combine_region(self, region, x, y):
            calls.append((region, x, y))

    tray.SkinFxOverlay._make_click_through(Widget())
    check(len(calls) == 1 and calls[0][1:] == (0, 0),
          "overlay installs an empty input shape for click-through")


def main():
    if len(sys.argv) != 2:
        print("usage: %s QINGWU_TRAY" % sys.argv[0], file=sys.stderr)
        return 2
    try:
        tray = load_tray(Path(sys.argv[1]).resolve())
    except Exception as error:
        print("skipped: cannot import tray: %s" % error, file=sys.stderr)
        return 77

    check(tray.DEFAULTS.get("theme_effect") == "both",
          "tray defaults the 2027 effect to notes + commit fireworks")
    check(tray.THEME_EFFECT_VALUES == ("off", "notes", "fireworks", "both"),
          "tray exposes all four effect choices")
    check(tray.THEME_FX_SKIN_ID == "qingwu-2027",
          "effects are locked to the qingwu-2027 skin")

    check_protocol(tray)
    check_geometry(tray)
    check_display_geometry(tray)
    check_particle_model(tray)
    check_renderer(tray)
    check_overlay_gating(tray)
    check_overlay_socket(tray)
    check_fx_process_launch(tray)
    check_click_through(tray)

    if FAILURES:
        print("%d skin fx assertion(s) failed" % len(FAILURES), file=sys.stderr)
        return 1
    print("skin fx tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
