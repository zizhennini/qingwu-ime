#!/usr/bin/python3
"""Regression tests for qingwu-pet: state machine, animation clock, config.

The window itself needs a display, but everything that decides what the cat
does is pure Python and runs headless. Skipped (77) where Gtk is unavailable,
matching tools/theme_follow_test.py.
"""
import importlib.machinery
import importlib.util
import json
import os
import sys
import tempfile
import time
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


class FakeClock:
    def __init__(self, start=1000.0):
        self.now = start

    def __call__(self):
        return self.now

    def advance(self, seconds):
        self.now += seconds
        return self.now


def check_state_machine(pet):
    clock = FakeClock()
    state = pet.PetState(clock=clock)
    check(state.update() == "idle", "starts idle")

    state.on_key()
    check(state.update() == "type", "a key starts the typing animation")
    clock.advance(1.3)
    check(state.update() == "idle", "typing falls back to idle")

    state.on_commit()
    check(state.update() == "commit", "commit plays before typing")
    clock.advance(0.71)
    check(state.update() == "idle", "commit returns to idle without keys")

    for _ in range(6):
        state.on_key()
        clock.advance(0.1)
    check(state.fast(), "six keys inside a second count as fast typing")
    clock.advance(1.1)
    check(not state.fast(), "fast typing expires")

    state.on_pet()
    check(state.update() == "happy", "petting wins over everything")
    clock.advance(1.7)
    check(state.update() == "idle", "petting ends")

    idle = pet.PetState(clock=FakeClock(500.0))
    idle.on_key(now=500.0)
    check(idle.update(now=500.0 + pet.SLEEP_AFTER + 0.1) == "sleep",
          "a long pause falls asleep")


def check_animator(pet):
    class State:
        def __init__(self):
            self.name = "idle"
            self.fast_value = False

        def update(self, now):
            return self.name

        def fast(self, now):
            return self.fast_value

    meta = {"frame_ms": {"idle": 100, "type": 100}, "frames": {"idle": 4, "type": 2}}
    animator = pet.Animator(State(), meta)
    check(animator.current(now=10.0) == ("idle", 0), "animator starts at frame 0")
    check(animator.current(now=10.25) == ("idle", 2),
          "animator advances by frame duration")
    check(animator.current(now=10.45) == ("idle", 0),
          "animator loops at the end of the state")
    animator.state.name = "type"
    check(animator.current(now=10.5) == ("type", 0),
          "state change restarts the frame index")


def check_config(pet):
    defaults = {"x": None, "y": None, "scale": 1.0, "skin": pet.DEFAULT_SKIN}
    with tempfile.TemporaryDirectory(prefix="qingwu-pet-") as tmp:
        path = Path(tmp) / "pet.json"
        check(pet.load_config(path) == defaults,
              "missing config falls back to defaults")
        saved = {"x": 12, "y": 34, "scale": 1.25, "skin": "wuxiaomiao"}
        pet.save_config(saved, path)
        check(pet.load_config(path) == saved,
              "config round-trips position, scale and skin")
        path.write_text('{"x": "bad", "y": 3, "scale": 2}', encoding="utf-8")
        loaded = pet.load_config(path)
        check(loaded == defaults,
              "invalid values are ignored")
        check(loaded["skin"] == pet.DEFAULT_SKIN,
              "a missing skin key falls back to the default skin")
        path.write_text("not json", encoding="utf-8")
        check(pet.load_config(path) == defaults,
              "corrupt config falls back to defaults")


def check_frames(pet):
    canvases = {"kurocat": 240, "wuxiaomiao": 128}
    for skin, _label in pet.SKINS:
        directory = pet.frames_dir(skin)
        check(directory.name == skin, "%s resolves to its own frame directory" % skin)
        meta = json.loads((directory / "meta.json").read_text(encoding="utf-8"))
        check(meta["canvas"] == canvases[skin],
              "%s uses a %d px canvas" % (skin, canvases[skin]))
        total = 0
        for name, count in meta["frames"].items():
            files = sorted(directory.glob("%s_*.png" % name))
            check(len(files) == count,
                  "%s/%s has %d frames (found %d)"
                  % (skin, name, count, len(files)))
            total += len(files)
        check(total >= 40, "%s ships a complete animation set" % skin)
        check(meta["frame_ms"]["type"] < meta["frame_ms"]["sleep"],
              "%s types faster than it sleeps" % skin)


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

    watcher = pet.PetSocket(lambda: events.append("key"),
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
    if len(sys.argv) != 2:
        print("usage: %s QINGWU_PET" % sys.argv[0], file=sys.stderr)
        return 2
    try:
        import gi
        gi.require_version("Gtk", "3.0")
        from gi.repository import Gtk  # noqa: F401
    except (ImportError, ValueError):
        return 77
    pet = load_pet(Path(sys.argv[1]).resolve())
    check_state_machine(pet)
    check_animator(pet)
    check_config(pet)
    check_frames(pet)
    check_socket_quit(pet)
    check_socket_path(pet)
    if FAILURES:
        print("%d failure(s)" % len(FAILURES), file=sys.stderr)
        return 1
    print("pet: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
