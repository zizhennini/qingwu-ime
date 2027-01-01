#!/usr/bin/python3
"""Regression tests for qingwu-pet: renderer binding, config, datagram socket.

The window needs a display, but the cat renderer is a headless Cairo surface and
the socket/state helpers are pure Python. Skipped (77) where Gtk/cairo are
unavailable, matching tools/theme_follow_test.py.
"""
import ctypes
import importlib.machinery
import importlib.util
import json
import os
import sys
import tempfile
from pathlib import Path

FAILURES = []


def check(condition, message):
    if not condition:
        FAILURES.append(message)
        print("FAIL: %s" % message, file=sys.stderr)


def load_pet(path):
    loader = importlib.machinery.SourceFileLoader("qingwu_pet", str(path))
    spec = importlib.util.spec_from_loader("qingwu_pet", loader)
    module = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module


def check_config(pet):
    defaults = {"x": None, "y": None, "scale": 1.0}
    with tempfile.TemporaryDirectory(prefix="qingwu-pet-") as tmp:
        path = Path(tmp) / "pet.json"
        check(pet.load_config(path) == defaults,
              "missing config falls back to defaults")
        saved = {"x": 12, "y": 34, "scale": 1.25}
        pet.save_config(saved, path)
        check(pet.load_config(path) == saved,
              "config round-trips position and scale")
        path.write_text('{"x": "bad", "y": 3, "scale": 2}', encoding="utf-8")
        check(pet.load_config(path) == defaults,
              "invalid values are ignored")
        path.write_text("not json", encoding="utf-8")
        check(pet.load_config(path) == defaults,
              "corrupt config falls back to defaults")


def check_renderer(pet, lib):
    cat = pet.Cat(lib)
    check(cat.width == 240 and cat.height == 240,
          "the viewport hugs the cat and keyboard (240x240)")

    size = cat.width
    buffer = ctypes.create_string_buffer(size * size * 4)
    cat.render(buffer, size, size)
    data = buffer.raw
    opaque = sum(1 for i in range(3, len(data), 4) if data[i])
    check(opaque > size * size // 8, "idle frame draws a visible cat")

    idle = data
    cat.key(ord("h"))
    for _ in range(3):
        cat.tick(1 / 30)
    cat.render(buffer, size, size)
    check(buffer.raw != idle, "a key press changes the rendered pose")

    before = buffer.raw
    cat.pointer(220.0, 40.0, 1 / 30)
    for _ in range(6):
        cat.tick(1 / 30)
    cat.render(buffer, size, size)
    check(buffer.raw != before, "the cat reacts to pointer movement")

    cat.commit()
    cat.pet()
    cat.tick(1 / 30)
    cat.render(buffer, size, size)
    check(True, "commit and pet events are accepted")


def check_keymap(lib):
    """Shifted punctuation and keypad keys must land on the same keycaps."""
    lib = ctypes.CDLL(str(lib))
    lib.qingwu_cat_keycap_label.restype = ctypes.c_char_p
    lib.qingwu_cat_keycap_label.argtypes = [ctypes.c_uint]

    def label(sym):
        return lib.qingwu_cat_keycap_label(sym).decode()

    check(label(0x21) == label(0x31) == "1",
          "shift+1 lands on the 1 key")
    check(label(0x40) == "2", "shift+2 lands on the 2 key")
    check(label(0x3a) == ";", "colon lands on the semicolon key")
    check(label(0x22) == "'", "double quote lands on the quote key")
    check(label(0x3f) == "/", "question mark lands on the slash key")
    check(label(0x5f) == "-", "underscore lands on the minus key")
    check(label(0x2b) == "=", "plus lands on the equal key")
    check(label(0x7e) == "~", "tilde lands on the grave key")
    check(label(0xffb2) == "2", "keypad 2 lands on the 2 key")
    check(label(0xffb0) == "0", "keypad 0 lands on the 0 key")
    check(label(0xffae) == ".", "keypad decimal lands on the period key")
    check(label(0x1008ff13) == "", "unknown keys have no keycap")


def check_frame_interval(pet):
    check(pet.frame_interval(0.0) == pet.FRAME_ACTIVE,
          "typing renders at the full frame rate")
    check(pet.frame_interval(0.9) == pet.FRAME_ACTIVE,
          "pointer movement keeps the full frame rate")
    check(pet.frame_interval(2.0) == pet.FRAME_WARM,
          "recent activity drops to the warm frame rate")
    check(pet.frame_interval(30.0) == pet.FRAME_IDLE,
          "long idle drops to the background frame rate")


def check_pointer_scaling(pet):
    check(pet.viewport_position((300.0, 150.0), 1.25) == (240.0, 120.0),
          "125% window pixels map back to the 240px viewport")
    check(pet.viewport_position((180.0, 90.0), 0.75) == (240.0, 120.0),
          "75% window pixels map back to the 240px viewport")


def check_pointer_shapes(pet):
    """GTK 3.24 returns (screen, x, y) while some bindings flag success too."""
    class Device:
        def __init__(self, value):
            self.value = value

        def get_position(self):
            return self.value

    screen = object()
    check(pet.pointer_position(Device((screen, 10, 20))) == (10, 20),
          "pointer_position accepts GTK 3.24's three-tuple")
    check(pet.pointer_position(Device((True, screen, 30, 40))) == (30, 40),
          "pointer_position accepts a leading success flag")
    check(pet.pointer_position(Device((False, screen, 50, 60))) is None,
          "pointer_position rejects an unsuccessful query")
    check(pet.pointer_position(Device(None)) is None,
          "pointer_position handles a missing position")


def check_socket_quit(pet):
    """A quit datagram closes the socket; the watcher must not touch it again."""
    events = []

    class FakeSock:
        def __init__(self):
            self.closed = False

        def recv(self, size):
            return b"quit"

        def close(self):
            self.closed = True

    watcher = pet.PetSocket(lambda sym: events.append("key"),
                            lambda: events.append("commit"),
                            lambda: None)

    def close_and_quit():
        events.append("quit")
        watcher.stop()

    watcher.on_quit = close_and_quit
    sock = FakeSock()
    watcher.sock = sock
    result = watcher._readable(0, 0)
    check(result is False, "the read watch stops after a quit datagram")
    check(sock.closed, "quit closes the datagram socket")
    check(events == ["quit"], "quit is dispatched exactly once")
    watcher.stop()
    check(watcher.sock is None, "stop is idempotent after quit")


def check_key_payload(pet):
    """The addon includes the keysym so the paw lands on the right keycap."""
    seen = []

    class FakeSock:
        def __init__(self):
            self.sent = False

        def recv(self, size):
            if self.sent:
                raise BlockingIOError()
            self.sent = True
            return b"key 68"

    watcher = pet.PetSocket(seen.append, lambda: None, lambda: None)
    watcher.sock = FakeSock()
    watcher._readable(0, 0)
    check(seen == [0x68], "the key datagram carries the X11 keysym")


def check_socket_unlink_race(pet):
    """A quitting predecessor must not delete the successor's socket path."""
    with tempfile.TemporaryDirectory(prefix="qingwu-pet-") as tmp:
        path = Path(tmp) / "pet.sock"
        path.write_bytes(b"")
        foreign = Path(tmp) / "other.sock"
        foreign.write_bytes(b"")

        stale = pet.PetSocket(lambda sym: None, lambda: None, lambda: None)
        stale.path = path
        stale._inode = foreign.stat().st_ino
        stale.stop()
        check(path.exists(), "stop keeps a socket owned by a newer instance")

        owner = pet.PetSocket(lambda sym: None, lambda: None, lambda: None)
        owner.path = path
        owner._inode = path.stat().st_ino
        owner.stop()
        check(not path.exists(), "stop removes the socket it created")


def check_pointer_bridge(pet):
    """GNOME Wayland bridge: pointer query, window offset, failure backoff."""
    class Result:
        def unpack(self):
            return (321, 654)

    class Bus:
        def __init__(self):
            self.calls = []

        def call_sync(self, *args):
            self.calls.append(args)
            return Result()

    bus = Bus()
    check(pet.pointer_bridge_position(bus) == (321.0, 654.0),
          "pointer bridge parses the global pointer coordinates")
    check(len(bus.calls) == 1 and
          bus.calls[0][0] == pet.POINTER_BUS_NAME and
          bus.calls[0][1] == pet.POINTER_OBJECT_PATH and
          bus.calls[0][2] == pet.POINTER_INTERFACE and
          bus.calls[0][3] == "GetPointer",
          "pointer bridge calls the extension's GetPointer method")

    class Window:
        def get_position(self):
            return (100, 50)

    app = object.__new__(pet.PetApp)
    app.window = Window()
    app._pointer_bus = bus
    app._pointer_bridge_failed_at = 0.0
    app._pointer_bridge_warned = False
    check(app.pointer() == (221.0, 604.0),
          "the pet converts the bridge's global pointer to window coordinates")

    class BrokenBus:
        def __init__(self):
            self.count = 0

        def call_sync(self, *args):
            self.count += 1
            raise RuntimeError("no bridge")

    broken = object.__new__(pet.PetApp)
    broken.window = Window()
    broken._pointer_bus = BrokenBus()
    broken._pointer_bridge_failed_at = 0.0
    broken._pointer_bridge_warned = False
    check(broken.pointer_bridge(now=10.0) is None,
          "a missing bridge falls back instead of raising")
    check(broken._pointer_bridge_failed_at == 10.0 + pet.POINTER_BRIDGE_RETRY,
          "bridge failure sets a retry deadline")
    check(broken.pointer_bridge(now=10.5) is None and
          broken._pointer_bus.count == 1,
          "bridge probing backs off between retries")


def check_extension_bundle(pet):
    root = (Path(pet.__file__).resolve().parent.parent / "data" /
            "gnome-shell-extension" / pet.POINTER_EXTENSION_UUID)
    check((root / "metadata.json").is_file(),
          "the GNOME pointer extension metadata is bundled")
    if (root / "metadata.json").is_file():
        metadata = json.loads(
            (root / "metadata.json").read_text(encoding="utf-8"))
        check(metadata.get("uuid") == pet.POINTER_EXTENSION_UUID,
              "extension metadata matches the pet's bridge UUID")
    for name in ("extension-legacy.js", "extension-modern.js"):
        path = root / name
        check(path.is_file(), "the GNOME pointer extension ships %s" % name)
        if path.is_file():
            source = path.read_text(encoding="utf-8")
            check("org.qingwu.Pointer" in source and "GetPointer" in source,
                  "%s exports the pointer bridge interface" % name)


def check_socket_path(pet):
    saved = {key: os.environ.get(key) for key in
             ("QINGWU_PET_SOCKET", "XDG_RUNTIME_DIR")}
    try:
        os.environ.pop("QINGWU_PET_SOCKET", None)
        os.environ["XDG_RUNTIME_DIR"] = "/run/user/test"
        check(pet.socket_path() == Path("/run/user/test/qingwu/pet.sock"),
              "socket lives under XDG_RUNTIME_DIR")
        os.environ["QINGWU_PET_SOCKET"] = "/tmp/custom.sock"
        check(pet.socket_path() == Path("/tmp/custom.sock"),
              "QINGWU_PET_SOCKET overrides the socket path")
        os.environ.pop("XDG_RUNTIME_DIR", None)
        os.environ.pop("QINGWU_PET_SOCKET", None)
        check(pet.socket_path() is None,
              "no runtime directory disables the socket")
    finally:
        for key, value in saved.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value


def main():
    if len(sys.argv) not in (2, 3):
        print("usage: %s QINGWU_PET [LIBQINGWU_PET_CAT]" % sys.argv[0],
              file=sys.stderr)
        return 2
    try:
        import cairo  # noqa: F401
        import gi
        gi.require_version("Gtk", "3.0")
        from gi.repository import Gtk  # noqa: F401
    except (ImportError, ValueError):
        return 77
    pet = load_pet(Path(sys.argv[1]).resolve())
    lib = Path(sys.argv[2] if len(sys.argv) == 3
               else pet.library_path()).resolve()
    check_config(pet)
    check_renderer(pet, lib)
    check_keymap(lib)
    check_frame_interval(pet)
    check_pointer_scaling(pet)
    check_pointer_shapes(pet)
    check_pointer_bridge(pet)
    check_extension_bundle(pet)
    check_socket_quit(pet)
    check_key_payload(pet)
    check_socket_unlink_race(pet)
    check_socket_path(pet)
    if FAILURES:
        print("%d failure(s)" % len(FAILURES), file=sys.stderr)
        return 1
    print("pet: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
