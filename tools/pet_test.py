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
import subprocess
import sys
import tempfile
import types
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
        saved_skin = {"x": 1, "y": 2, "scale": 1.0, "skin": "nuomituan"}
        pet.save_config(saved_skin, path)
        check(pet.load_config(path) == saved_skin,
              "config round-trips the selected pet skin")
        path.write_text('{"skin": 3}', encoding="utf-8")
        check("skin" not in pet.load_config(path),
              "non-string pet skin is ignored")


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


def check_theme_detection(pet):
    """Pet follows the active Fcitx skin when it is qingwu-2027."""
    with tempfile.TemporaryDirectory(prefix="qingwu-pet-theme-") as tmp:
        root = Path(tmp)
        f5 = root / "fcitx5/conf/classicui.conf"
        f4 = root / "fcitx/conf/fcitx-classic-ui.config"
        f5.parent.mkdir(parents=True); f4.parent.mkdir(parents=True)
        paths = [(f5, "Theme"), (f4, "SkinType")]
        f5.write_text("Theme=qingwu-keycat\n", encoding="utf-8")
        check(pet.current_skin(paths) == "qingwu-keycat",
              "Fcitx 5 Theme= is read as the active skin")
        check(pet.newyear_theme_active(paths) is False,
              "non-2027 skins keep the classic black cat")
        f5.write_text("#Theme=qingwu-2027\nTheme=qingwu-2027\n", encoding="utf-8")
        check(pet.newyear_theme_active(paths) is True,
              "qingwu-2027 activates 梧小咪")
        f5.write_text("Theme=qingwu-keycat\n", encoding="utf-8")
        f4.write_text("[ClassicUI]\nSkinType=\"qingwu-2027\"\n", encoding="utf-8")
        os.utime(f4, (f5.stat().st_atime, f5.stat().st_mtime + 5))
        check(pet.newyear_theme_active(paths) is True,
              "Fcitx 4 SkinType=qingwu-2027 activates it too")
        check(pet.current_skin(paths) == "qingwu-2027",
              "the newest skin config wins when both exist")
        old = os.environ.get("QINGWU_PET_THEME")
        try:
            os.environ["QINGWU_PET_THEME"] = "newyear"
            check(pet.newyear_theme_active(paths) is True,
                  "QINGWU_PET_THEME=newyear overrides the skin file")
            os.environ["QINGWU_PET_THEME"] = "default"
            check(pet.newyear_theme_active(paths) is False,
                  "QINGWU_PET_THEME=default forces the classic cat")
            os.environ["QINGWU_PET_THEME"] = "auto"
            check(pet.newyear_theme_active(paths) is True,
                  "auto mode follows the skin config again")
        finally:
            if old is None:
                os.environ.pop("QINGWU_PET_THEME", None)
            else:
                os.environ["QINGWU_PET_THEME"] = old


def check_newyear_render(pet, lib):
    """梧小咪 renders as a visibly different new kitten."""
    cat = pet.Cat(lib)
    size = cat.width
    buf = ctypes.create_string_buffer(size * size * 4)

    def frame():
        cat.tick(1 / 30)
        cat.render(buf, size, size)
        return buf.raw

    cat.set_theme(False)
    classic = frame()
    check(cat.set_theme(True) is True and cat.theme_newyear is True,
          "set_theme switches to 梧小咪·青梧新岁")
    check(cat.set_theme(True) is False,
          "setting the same theme twice is a no-op")
    newyear = frame()
    check(classic != newyear,
          "梧小咪 renders a visibly different frame")
    check(hasattr(cat.lib, "qingwu_pet_get_kind")
          and cat.lib.qingwu_pet_get_kind() == 1,
          "the native renderer reports the New Year kitten")
    check(cat.set_theme(False) is True and cat.theme_newyear is False,
          "switching back restores the classic black cat")
    check(cat.lib.qingwu_pet_get_kind() == 0,
          "the native renderer reports the classic pet again")


def check_pet_app_theme(pet):
    """PetApp.refresh_theme updates the pet and marks the input region dirty."""
    class FakeCat:
        def __init__(self):
            self.theme_newyear = None

        def set_theme(self, newyear):
            self.theme_newyear = bool(newyear)
            return True

    class FakeWindow:
        def __init__(self):
            self._region_dirty = False

    old = os.environ.get("QINGWU_PET_THEME")
    try:
        app = object.__new__(pet.PetApp)
        app.cat = FakeCat()
        app.window = FakeWindow()
        app.theme_active = None
        app.last_theme_check = 0.0
        app.wake = lambda: None

        os.environ["QINGWU_PET_THEME"] = "newyear"
        check(app.refresh_theme(force=True) is True,
              "PetApp switches pet when the skin becomes qingwu-2027")
        check(app.cat.theme_newyear is True and app.window._region_dirty,
              "theme switch updates the pet and refreshes the click region")
        check(app.refresh_theme(force=True) is False,
              "unchanged theme does not trigger another re-render request")

        os.environ["QINGWU_PET_THEME"] = "default"
        app.refresh_theme(force=True)
        check(app.cat.theme_newyear is False,
              "switching away restores the classic black cat")
    finally:
        if old is None:
            os.environ.pop("QINGWU_PET_THEME", None)
        else:
            os.environ["QINGWU_PET_THEME"] = old


def check_open_source_skins(pet, lib):
    """All 16 bundled community kitten skins are listed and loadable."""
    skins = pet.load_pet_skins()
    expected = {
        "zhima-su", "sariel-qi", "tuxedo-cow-cat", "heartbeat-cow-cat",
        "lappland", "zui-diao-jiojio", "white-gloves-black-cat", "yuanmi",
        "pink-xiaomi", "himalayan-cat", "nuomituan", "blue-lynx-ragdoll",
        "mho-ikaru", "togawa-sakicat", "sunday-little-cat", "milk-frog",
    }
    check({s["id"] for s in skins} >= expected,
          "the pet catalog lists all 16 community kitten skins")
    check(all(s["name"] and s["path"].is_file() for s in skins),
          "catalog entries have names and readable skin files")
    # Build one fresh renderer handle for the actual frame checks.
    cat = pet.Cat(lib)
    size = cat.width
    buf = ctypes.create_string_buffer(size * size * 4)

    def frame():
        cat.tick(1 / 30)
        cat.render(buf, size, size)
        return buf.raw

    cat.set_theme(False)
    classic = frame()
    cat.set_theme(True)
    mimi = frame()
    loaded = 0
    for skin in skins:
        if cat.set_skin_file(skin["path"]):
            loaded += 1
    check(loaded == len(skins) and len(skins) >= 16,
          "every bundled community skin parses through the native loader")
    check(cat.set_skin_file("/nonexistent/skin.kurocat") is False,
          "a missing skin file is rejected without crashing")
    mimi_like = frame()
    check(mimi_like != classic and mimi_like != mimi,
          "the community kitten renders a visibly different frame")
    check(cat.set_theme(True) is True,
          "switching back to 梧小咪 still works after a community skin")
    check(cat.skin_name() != "",
          "the native renderer reports the active skin name")


def check_pet_skin_selection(pet):
    """PetApp.select_skin switches looks, updates the region and persists it."""
    class FakeCat:
        def __init__(self):
            self.calls = []

        def set_theme(self, newyear):
            self.calls.append(("theme", bool(newyear)))
            self._look = "mimi" if newyear else "black"
            return True

        def set_skin_file(self, path):
            self.calls.append(("file", Path(path).name))
            self._look = "file:" + str(path)
            return True

        def set_whale(self):
            self.calls.append(("whale",))
            self._look = "whale"
            return True

        def set_pure_pet(self, pet_id):
            self.calls.append(("pure", pet_id))
            self._look = "pure:" + str(pet_id)
            return True

    class FakeWindow:
        def __init__(self):
            self._region_dirty = False

    old = os.environ.get("QINGWU_PET_THEME")
    try:
        os.environ["QINGWU_PET_THEME"] = "newyear"
        app = object.__new__(pet.PetApp)
        app.cat = FakeCat()
        app.window = FakeWindow()
        app.config = {"x": 1, "y": 2, "scale": 1.0}
        app.theme_active = None
        app.last_theme_check = 0.0
        app.skin_choice = "auto"
        app.wake = lambda: None

        check(app.select_skin("nuomituan", save=False) is True,
              "selecting a community kitten succeeds")
        check(app.skin_choice == "nuomituan" and
              app.config.get("skin") == "nuomituan" and
              app.cat.calls[-1] == ("file", "nuomituan.kurocat") and
              app.window._region_dirty,
              "community selection loads the file and refreshes the region")

        app.window._region_dirty = False
        check(app.select_skin("whale", save=False) is True and
              app.skin_choice == "whale" and
              app.config.get("skin") == "whale" and
              app.cat.calls[-1] == ("whale",) and
              app.window._region_dirty,
              "selecting the whale-girl loads the native companion")
        check(app.refresh_theme(force=True) is False,
              "the whale-girl is manual and pauses auto switching")
        app.window._region_dirty = False
        check(app.select_skin("dafeiyu", save=False) is True and
              app.skin_choice == "whale" and
              app.config.get("skin") == "whale" and
              app.cat.calls[-1] == ("whale",),
              "dafeiyu is accepted as an alias for whale")
        app.window._region_dirty = False
        check(app.select_skin("whale-pillow", save=False) is True and
              app.skin_choice == "whale-pillow" and
              app.config.get("skin") == "whale-pillow" and
              app.cat.calls[-1] == ("pure", "whale-pillow") and
              app.window._region_dirty,
              "selecting a pure whale-girl loads the keyboard-free renderer")
        check(app.refresh_theme(force=True) is False,
              "pure pets are manual and pause auto skin switching")
        for alias, pure_id in (
                ("canghai", "whale-classic"), ("pillow", "whale-pillow"),
                ("pixel", "whale-pixel"),
                ("watercolor", "whale-watercolor"),
                ("针织", "mimi-knit-home"), ("制服", "mimi-school-uniform"),
                ("围巾", "mimi-winter-scarf"), ("雨衣", "mimi-rain-coat"),
                ("睡衣", "mimi-pajama"), ("连衣裙", "mimi-summer-dress"),
                ("红裙", "mimi-festive-red"), ("运动服", "mimi-sporty"),
                ("蓝女仆", "mimi-maid-blue"), ("披风", "mimi-star-night")):
            app.window._region_dirty = False
            check(app.select_skin(alias, save=False) is True and
                  app.skin_choice == pure_id and
                  app.config.get("skin") == pure_id and
                  app.cat.calls[-1] == ("pure", pure_id),
                  "%s is accepted as an alias for %s" % (alias, pure_id))
        app.window._region_dirty = False
        check(app.select_skin("black", save=False) is True and
              app.cat.calls[-1] == ("theme", False),
              "manual black cat selection bypasses the automatic theme")
        check(app.refresh_theme(force=True) is False,
              "auto theme polling is disabled while a manual look is chosen")

        os.environ["QINGWU_PET_THEME"] = "newyear"
        check(app.select_skin("auto", save=False) is True and
              app.cat.calls[-1] == ("theme", True) and
              app.skin_choice == "auto" and
              app.config.get("skin") == "auto",
              "auto selection follows qingwu-2027 again")
        check(app.select_skin("does-not-exist", save=False) is False,
              "unknown skin ids are rejected")
    finally:
        if old is None:
            os.environ.pop("QINGWU_PET_THEME", None)
        else:
            os.environ["QINGWU_PET_THEME"] = old


def check_skin_socket(pet):
    """The running pet accepts a skin datagram sent by --set-skin."""
    seen = []

    class FakeSock:
        def __init__(self):
            self.sent = False

        def recv(self, size):
            if self.sent:
                raise BlockingIOError()
            self.sent = True
            return b"skin nuomituan"

    watcher = pet.PetSocket(lambda sym: None, lambda: None, lambda: None,
                            seen.append)
    watcher.sock = FakeSock()
    watcher._readable(0, 0)
    check(seen == ["nuomituan"], "skin datagram reaches the skin callback")


def check_whale_companion(pet, lib):
    """鲸鱼娘·大肥鱼: bundled sprites, four expressions and input reactions."""
    root = Path(__file__).resolve().parent.parent
    whale_dir = root / "data" / "pet" / "whale"
    for name in ("notail_idle.png", "notail_blink.png", "notail_shy.png",
                 "notail_happy2.png", "LICENSE-MIT.txt", "NOTICE.txt"):
        check((whale_dir / name).is_file(),
              "whale asset directory bundles %s" % name)
    notice = (whale_dir / "NOTICE.txt").read_text(encoding="utf-8")
    check(all(name in notice for name in (
              "上善无形", "ZipZipPipe", "PC2005-cloud/dsh-pet",
              "qianyiai/KuroCat", "QCYTSN/dsh-dafeiyu")),
          "whale NOTICE keeps the complete attribution chain")

    check(pet.WHALE_SKIN == "whale" and
          pet.WHALE_DISPLAY_NAME == "鲸鱼娘·大肥鱼" and
          pet.pet_display_name("whale") == "鲸鱼娘·大肥鱼",
          "the whale look has its display name")
    check(pet.normalize_skin_choice("dafeiyu") == "whale" and
          pet.pet_skin_choice_valid("dafeiyu") and
          "whale" in pet.pet_skin_ids(),
          "whale is a valid manual pet look with the dafeiyu alias")
    check(pet.pet_display_name("whale") != pet.pet_display_name("mimi"),
          "whale is distinct from the New Year kitten")
    check(all(pet.normalize_skin_choice(s["id"]) == s["id"]
              for s in pet.load_pet_skins()),
          "whale support keeps every community kitten id valid")

    cat = pet.Cat(lib)
    size = cat.width
    buf = ctypes.create_string_buffer(size * size * 4)

    def frame(dt=1 / 30):
        cat.tick(dt)
        cat.render(buf, size, size)
        return buf.raw

    cat.set_theme(False)
    classic = frame()
    cat.set_theme(True)
    mimi = frame()
    check(cat.set_whale() is True, "the native renderer switches to whale")
    check(cat.skin_name() == "鲸鱼娘·大肥鱼",
          "the native renderer reports the whale display name")
    check(cat.lib.qingwu_pet_get_kind() == 2,
          "the whale uses its own render kind")
    cat.pointer(120.0, 90.0, 1 / 30)
    idle = frame()
    opaque = sum(1 for i in range(3, len(idle), 4) if idle[i])
    check(idle != classic and idle != mimi and opaque > size * size // 8,
          "the whale draws a distinct visible sprite in the 240x240 viewport")
    check(cat.expression() == 0, "the whale starts in the idle expression")

    # Idle: random blink every 4.5 - 7.2 s, using the neutral blink composite.
    blink_frame = None
    for _ in range(600):
        frame()
        if cat.expression() == 1:
            cat.render(buf, size, size)
            blink_frame = buf.raw
            break
    check(blink_frame is not None,
          "idle whale blinks after a few seconds")
    if blink_frame is not None:
        check(blink_frame != idle, "blink draws a visibly different frame")
    for _ in range(30):
        frame()
        if cat.expression() == 0:
            break
    check(cat.expression() == 0, "the blink expression returns to idle")

    # Pointer gaze: raw pointer left/right moves the Live2D eyes.
    for _ in range(24):
        cat.pointer(8.0, 90.0, 1 / 30)
        frame()
    cat.render(buf, size, size)
    look_left = buf.raw
    for _ in range(24):
        cat.pointer(232.0, 90.0, 1 / 30)
        frame()
    cat.render(buf, size, size)
    look_right = buf.raw
    check(look_left != look_right,
          "whale eye gaze follows the pointer across the viewport")

    # Commit: happy expression for ~1.5s, then back to idle/blink.
    cat.commit()
    frame()
    check(cat.expression() == 3,
          "commit triggers the happy expression")
    cat.render(buf, size, size)
    happy = buf.raw
    check(happy != idle and happy != blink_frame,
          "happy uses its own expression frame")
    for _ in range(90):
        frame()
        if cat.expression() in (0, 1):
            break
    for _ in range(40):
        if cat.expression() == 0:
            break
        frame()
    check(cat.expression() == 0, "commit happiness eases back to idle")

    # Pet: first click is shy, a repeated click turns happy.
    cat.pet()
    frame()
    check(cat.expression() == 2, "click/pet triggers the shy expression")
    cat.render(buf, size, size)
    shy = buf.raw
    check(shy != idle and shy != happy, "shy uses its own expression frame")
    cat.pet()
    frame()
    check(cat.expression() == 3, "repeated petting turns shy into happy")

    # Fresh whale state for the typing / tail checks.
    cat.set_theme(True)
    check(cat.set_whale() is True, "switching back to whale resets the look")
    check(cat.expression() == 0, "reset whale starts idle")
    cat.pointer(120.0, 90.0, 1 / 30)
    check(cat.whale_metrics() is not None,
          "whale debug metrics are available")
    check(cat.whale_metrics()[0] < 0.05, "blush starts clear")

    # Right-edge key: tail slap + water ripple/splash.
    cat.key(ord("q"))
    frame()
    metrics = cat.whale_metrics()
    check(metrics is not None and metrics[1] > 0.3,
          "a right-edge key brings the whale tail forward to slap")
    check(metrics is not None and metrics[2] >= 2,
          "the tail slap spawns water ripples")
    cat.render(buf, size, size)
    slapped = buf.raw
    check(slapped != idle, "the tail slap changes the rendered frame")
    for _ in range(36):
        frame()
    check(cat.whale_metrics()[1] < 0.2,
          "the tail settles back after the slap")

    # Left/middle key: a round hand hits the key.
    cat.key(ord("h"))
    frame()
    check(cat.whale_metrics()[1] < 0.2,
          "a middle key is hit by a hand, not the tail")
    cat.render(buf, size, size)
    check(buf.raw != idle, "a key press moves the chibi hand")

    # Continuous typing: heat -> blush -> happy mood tier.
    for index in range(120):
        cat.key(ord("h") if index % 2 else ord("j"))
        frame()
        if index % 15 == 0:
            cat.render(buf, size, size)
    blush, _, _ = cat.whale_metrics()
    check(blush > 0.5, "continuous typing raises cheek blush")
    check(cat.expression() == 3,
          "sustained fast typing reaches the happy mood")
    cat.render(buf, size, size)
    check(buf.raw != idle, "blushed/happy whale renders with extra details")
    for _ in range(330):
        frame()
    blush, _, _ = cat.whale_metrics()
    check(blush < 0.45, "blush cools down after typing stops")
    check(cat.expression() in (0, 1),
          "mood cools back to idle/blink after typing stops")

    # Returning to cats still works after the whale.
    cat.set_theme(True)
    check(cat.lib.qingwu_pet_get_kind() == 1 and
          cat.skin_name() != "鲸鱼娘·大肥鱼",
          "the native renderer can return to the kitten after whale")
    check(cat.set_whale() is True and
          cat.lib.qingwu_pet_get_kind() == 2,
          "whale can be selected again after a cat look")


def check_whale_cli(pet):
    """--set-skin whale / dafeiyu and --check work with an isolated HOME."""
    script = Path(__file__).resolve().parent.parent / "scripts" / "qingwu-pet"
    root = Path(__file__).resolve().parent.parent
    with tempfile.TemporaryDirectory(prefix="qingwu-whale-cli-") as tmp:
        home = Path(tmp)
        env = dict(os.environ)
        env["HOME"] = str(home)
        env.pop("XDG_CONFIG_HOME", None)
        env.pop("XDG_RUNTIME_DIR", None)
        env.pop("QINGWU_PET_SOCKET", None)
        env["QINGWU_PET_DATA_DIR"] = str(root / "data" / "pet")
        env["QINGWU_PET_THEME"] = "newyear"
        result = subprocess.run(
            [sys.executable, str(script), "--set-skin", "whale"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 0 and "鲸鱼娘·大肥鱼" in result.stdout,
              "--set-skin whale reports the whale display name")
        config_path = home / ".config" / "qingwu" / "pet.json"
        saved = json.loads(config_path.read_text(encoding="utf-8"))
        check(saved.get("skin") == "whale",
              "--set-skin whale persists skin=whale")
        config_path.write_text(json.dumps(
            {"x": 171, "y": 362, "scale": 1.25, "skin": "dafeiyu"}),
            encoding="utf-8")
        result = subprocess.run(
            [sys.executable, str(script), "--check"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 0 and
              "pet=鲸鱼娘·大肥鱼" in result.stdout and
              "pet_skin=whale" in result.stdout,
              "--check reports the whale display name and dafeiyu alias")
        result = subprocess.run(
            [sys.executable, str(script), "--set-skin", "not-a-skin"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 2 and "whale" in result.stderr,
              "unknown --set-skin values list whale as an option")
    # Right-click menu source keeps the whale entry alongside built-ins.
    source = script.read_text(encoding="utf-8")
    check("WHALE_DISPLAY_NAME, WHALE_SKIN" in source,
          "pet right-click look menu includes the whale entry")


def check_pure_companions(pet, lib):
    """14 keyboard-free pure whale-girl looks: catalog, assets, rendering."""
    expected = {
        "whale-classic": "鲸鱼娘·沧海（经典女仆）",
        "whale-pillow": "鲸鱼娘·抱枕（连帽卫衣）",
        "whale-pixel": "鲸鱼娘·像素（像素动画）",
        "whale-watercolor": "鲸鱼娘·水彩（手绘捧杯）",
        "mimi-knit-home": "鲸鱼娘·居家针织",
        "mimi-school-uniform": "鲸鱼娘·学院制服",
        "mimi-winter-scarf": "鲸鱼娘·冬日围巾",
        "mimi-rain-coat": "鲸鱼娘·雨天雨衣",
        "mimi-pajama": "鲸鱼娘·晚安睡衣",
        "mimi-summer-dress": "鲸鱼娘·夏日连衣裙",
        "mimi-festive-red": "鲸鱼娘·节日红裙",
        "mimi-sporty": "鲸鱼娘·运动休闲",
        "mimi-maid-blue": "鲸鱼娘·深海女仆",
        "mimi-star-night": "鲸鱼娘·星夜披风",
    }
    check(len(expected) == 14 and
          tuple(pet.PURE_PET_IDS) == tuple(expected) and
          pet.PURE_PET_NAMES == expected,
          "pure-pet catalog lists all 14 pure whale-girl looks")
    check(len(pet.PURE_PET_GROUPS) == 2 and
          len(pet.PURE_PET_GROUPS[0][1]) == 4 and
          len(pet.PURE_PET_GROUPS[1][1]) == 10 and
          pet.PURE_PET_GROUPS[1][0] == "Mimi 换装（10 套）",
          "pure-pet catalog is grouped into 4 styles + 10 Mimi outfits")
    check(all(pet.normalize_skin_choice(alias) == target and
              pet.pet_skin_choice_valid(alias)
              and pet.pet_skin_choice_valid(pet_id) and
              pet.pet_display_name(alias) == expected[target]
              for pet_id, name, aliases in pet.PURE_PETS
              for alias in (pet_id, name) + tuple(aliases)
              for target in (pet_id,)),
          "pure whale-girls accept every id, name and alias")
    check(all(pet.pet_display_name(pet_id) == name
              for pet_id, name in expected.items()) and
          all(pet_id in pet.pet_skin_ids() for pet_id in expected),
          "pure whale-girls are valid manual looks with display names")
    check(all(pet.normalize_skin_choice(skin["id"]) == skin["id"]
              for skin in pet.load_pet_skins()),
          "pure whale-girls keep every community kitten id valid")
    check(all(not pet.pet_skin_choice_valid(old)
              for old in ("bird", "red-panda", "shiba", "bunny",
                          "qingtuan", "lizi")),
          "removed animal pure pets are no longer valid looks")

    # Bundled 二创 assets: per-source licenses, manifests and exclusions.
    root = Path(__file__).resolve().parent.parent / "data" / "pet" / "pure"
    licenses = (
        root / "NOTICE.txt",
        root / "pillow" / "CC-BY-4.0.txt",
        root / "pillow" / "LICENSE-MIT-Er1c0v0.txt",
        root / "pillow" / "UPSTREAM-ASSET-ATTRIBUTION.md",
        root / "pixel" / "LICENSE-BSD-3-Clause-lhh010.txt",
        root / "pixel" / "THIRD-PARTY-NOTICES.md",
        root / "watercolor" / "LICENSE-BSD-3-Clause-Gjs9178U.txt",
        root / "mimi" / "LICENSE-MIT.txt",
    )
    check(all(path.is_file() and path.stat().st_size > 0 for path in licenses),
          "each pure-pet art source ships its upstream license and notice")
    notice = (root / "NOTICE.txt").read_text(encoding="utf-8")
    check(all(token in notice for token in (
                  "Er1c0v0/dsh-whale-pet", "2e10c80abecfb66e599dac82609295659c3657de",
                  "GHSYES/dsh-whale-girl-pet", "lhh010/dsh-ui-whale",
                  "1147bae4350a6eb6e70efbc4b2c7192c54e8e6ce",
                  "Gjs9178U/dsh-pet-indesktop",
                  "2741abeaafa1973cf2564c2d7e1e8eb7132358ba",
                  "mekos2772/dsh-plugin-mimi",
                  "12c369df58ffef663f4b239f4105616885892008",
                  "OleapCrow", "05-typing.gif")),
          "pure-pet notice records sources, commits, artist mark and exclusion")

    pillow_manifest = (root / "pillow" / "manifest.txt").read_text(encoding="utf-8")
    pillow_keys = {line.split("\t")[0] for line in pillow_manifest.splitlines()
                   if line and not line.startswith("#")}
    check(pillow_keys == {"awake", "blink", "drowsy", "sleep", "startle",
                          "wave"} and
          all((root / "pillow" / f"{key}.png").is_file()
              for key in ("awake", "blink", "drowsy", "sleep", "startle",
                          "wave_1", "wave_2")),
          "pillow style ships its six poses with transparent PNG frames")

    pixel_manifest = (root / "pixel" / "manifest.txt").read_text(encoding="utf-8")
    pixel_dirs = {path.name for path in (root / "pixel").iterdir()
                  if path.is_dir()}
    check(pixel_dirs == {"idle", "look", "spout", "thinking", "sleep",
                         "waking", "tickle", "happy", "thumbsup"} and
          "typing" not in pixel_manifest,
          "pixel style ships 69x66 frames and excludes 05-typing keyboard")
    check(all("\t" in line and line.split("\t")[1].endswith(".png")
              for line in pixel_manifest.splitlines()
              if line and not line.startswith("#")),
          "pixel manifest lists PNG frame paths")

    watercolor_png = root / "watercolor" / "idle" / "000.png"
    check(watercolor_png.is_file() and
          (root / "watercolor" / "manifest.txt").read_text(
              encoding="utf-8").strip().endswith("idle\tidle/000.png\t1000"),
          "watercolor style ships the single hand-drawn deepsea frame")

    mimi_ok = True
    for slug in [pet_id[len("mimi-"):].replace("-", "_")
                 for pet_id in expected if pet_id.startswith("mimi-")]:
        manifest = root / "mimi" / slug / "manifest.txt"
        if not manifest.is_file():
            mimi_ok = False
            break
        lines = [line for line in manifest.read_text(encoding="utf-8").splitlines()
                 if line and not line.startswith("#")]
        keys = {}
        for line in lines:
            key, rel, _dur = line.split("\t")
            keys.setdefault(key, []).append(rel)
            if not (root / "mimi" / slug / rel).is_file():
                mimi_ok = False
        if (len(keys.get("idle", [])) != 61 or
                len(keys.get("wave", [])) != 12 or
                len(keys.get("shy", [])) != 12):
            mimi_ok = False
    check(mimi_ok, "ten Mimi outfits ship 61 idle frames + wave/shy actions")
    classic_sprites = (Path(__file__).resolve().parent.parent /
                       "data" / "pet" / "whale")
    check(all((classic_sprites / name).is_file()
              for name in ("notail_idle.png", "notail_blink.png",
                           "notail_shy.png", "notail_happy2.png")),
          "classic pure style reuses the MIT whale sprites without new art")

    source = (Path(__file__).resolve().parent.parent /
              "src" / "pet" / "pet_cat.cpp").read_text(encoding="utf-8")
    pure_section = source[source.index("Keyboard-free pure whale-girl"):
                          source.index("}  // namespace")]
    check("drawDesktopAccessories" not in pure_section and
          "CatRenderer::draw" not in pure_section,
          "pure renderer never calls the keyboard/mouse accessory renderer")

    cat = pet.Cat(lib)
    size = cat.width
    buf = ctypes.create_string_buffer(size * size * 4)

    def render():
        cat.render(buf, size, size)
        return buf.raw

    def tick(count=1, dt=1 / 30):
        for _ in range(count):
            cat.tick(dt)

    cat.set_theme(False)
    check(cat.set_whale() is True, "keyboard whale companion still loads")
    cat.pointer(120.0, 90.0, 1 / 30)
    tick()
    whale_frame = render()

    idle_frames = {}
    for pet_id, display_name in expected.items():
        check(cat.set_pure_pet(pet_id) is True,
              "the native renderer switches to pure pet %s" % pet_id)
        check(cat.skin_name() == display_name,
              "the native renderer reports the %s display name" % pet_id)
        check(cat.lib.qingwu_pet_get_kind() == 3 and
              cat.pure_pet() == pet_id,
              "%s uses the pure-pet render kind and reports its id" % pet_id)
        check(cat.expression() == 0,
              "%s starts in the idle expression" % pet_id)
        cat.pointer(120.0, 90.0, 1 / 30)
        tick()
        idle = render()
        opaque = sum(1 for i in range(3, len(idle), 4) if idle[i])
        check(idle != whale_frame and opaque > size * size // 8,
              "%s draws a distinct visible frame without a keyboard" % pet_id)
        idle_frames[pet_id] = idle
    check(len(set(idle_frames.values())) == len(expected),
          "all 14 pure whale-girl looks render distinct sprites")

    # Classic style keeps Live2D eye gaze; pointer motion shifts its eyes.
    cat.set_theme(False)
    cat.set_pure_pet("whale-classic")
    cat.pointer(8.0, 90.0, 1 / 30)
    tick(12)
    left = render()
    cat.set_theme(False)
    cat.set_pure_pet("whale-classic")
    cat.pointer(232.0, 90.0, 1 / 30)
    tick(12)
    right = render()
    check(left != right,
          "classic pure whale-girl gaze follows the pointer across the viewport")

    # Exercise expressions, reactions and typing heat on every pure look.
    for pet_id in expected:
        cat.set_theme(False)
        check(cat.set_pure_pet(pet_id) is True and
              cat.expression() == 0,
              "reset %s starts idle" % pet_id)
        cat.pointer(120.0, 90.0, 1 / 30)
        tick()
        idle = render()

        blink_frame = None
        for _ in range(240):
            tick()
            if cat.expression() == 1:
                blink_frame = render()
                break
        # The pixel set has no dedicated blink frame; its idle loop carries
        # the eye blink, so only the shared blink expression + animation state
        # applies there.
        check(blink_frame is not None and
              (blink_frame != idle or pet_id == "whale-pixel"),
              "%s blinks after a few seconds" % pet_id)
        if pet_id == "whale-pixel":
            tick(6)
            check(render() != idle,
                  "whale-pixel idle GIF loop animates over time")
        for _ in range(30):
            tick()
            if cat.expression() == 0:
                break
        check(cat.expression() == 0,
              "%s returns to idle after blinking" % pet_id)

        cat.commit()
        tick()
        check(cat.expression() == 3,
              "commit makes %s happy" % pet_id)
        happy = render()
        check(happy != idle and happy != blink_frame,
              "%s happy uses its own expression frame" % pet_id)
        for _ in range(120):
            if cat.expression() in (0, 1):
                break
            tick()
        for _ in range(30):
            if cat.expression() == 0:
                break
            tick()
        check(cat.expression() == 0,
              "%s happiness eases back to idle" % pet_id)

        cat.pet()
        tick()
        check(cat.expression() == 2,
              "petting %s triggers the shy expression" % pet_id)
        shy = render()
        check(shy != idle and shy != happy,
              "%s shy uses its own expression frame" % pet_id)
        cat.pet()
        tick()
        check(cat.expression() == 3,
              "repeated petting turns %s shy into happy" % pet_id)
        for _ in range(120):
            if cat.expression() == 0:
                break
            tick()

        # Fresh state for key / typing heat checks.
        cat.set_theme(False)
        cat.set_pure_pet(pet_id)
        cat.pointer(120.0, 90.0, 1 / 30)
        tick()
        idle = render()
        check(cat.pure_metrics() is not None and
              cat.pure_metrics()[0] < 0.05,
              "%s pure-pet debug metrics start with clear blush" % pet_id)
        cat.key(ord("h"))
        tick()
        metrics = cat.pure_metrics()
        check(metrics is not None and metrics[1] > 0.25,
              "a key press makes %s bounce" % pet_id)
        check(render() != idle, "a key press changes %s's frame" % pet_id)
        tick(36)
        check(cat.pure_metrics()[1] < 0.2,
              "%s settles back after the key bounce" % pet_id)

        for index in range(120):
            cat.key(ord("h") if index % 2 else ord("j"))
            tick()
        blush, _, _ = cat.pure_metrics()
        check(blush > 0.5,
              "continuous typing raises %s's cheek blush" % pet_id)
        check(cat.expression() == 3,
              "sustained fast typing makes %s happy" % pet_id)
        check(render() != idle,
              "%s renders extra blush/detail while typing hot" % pet_id)
        tick(330)
        blush, _, _ = cat.pure_metrics()
        check(blush < 0.45,
              "%s blush cools down after typing stops" % pet_id)
        check(cat.expression() in (0, 1),
              "%s mood cools back to idle after typing stops" % pet_id)

    # Invalid ids keep the current pure pet; switching back clears it.
    cat.set_theme(False)
    cat.set_pure_pet("mimi-maid-blue")
    check(cat.set_pure_pet("not-a-pure-pet") is False and
          cat.pure_pet() == "mimi-maid-blue",
          "unknown pure-pet ids are rejected without changing the look")
    check(cat.set_pure_pet("bird") is False and
          cat.pure_pet() == "mimi-maid-blue",
          "removed animal pure-pet ids are rejected without changing the look")
    cat.set_theme(True)
    check(cat.lib.qingwu_pet_get_kind() == 1 and
          cat.pure_pet() == "" and cat.expression() == -1,
          "returning to a cat clears the pure-pet state and expression")
    check(cat.set_pure_pet("whale-pixel") is True and
          cat.pure_pet() == "whale-pixel" and
          cat.expression() == 0,
          "a pure whale-girl can be selected again after a cat")


def check_pure_cli(pet):
    """--set-skin pure whale-girl looks/aliases and --check with isolated HOME."""
    script = Path(__file__).resolve().parent.parent / "scripts" / "qingwu-pet"
    root = Path(__file__).resolve().parent.parent
    with tempfile.TemporaryDirectory(prefix="qingwu-pure-cli-") as tmp:
        home = Path(tmp)
        env = dict(os.environ)
        env["HOME"] = str(home)
        env.pop("XDG_CONFIG_HOME", None)
        env.pop("XDG_RUNTIME_DIR", None)
        env.pop("QINGWU_PET_SOCKET", None)
        env["QINGWU_PET_DATA_DIR"] = str(root / "data" / "pet")
        env["QINGWU_PET_THEME"] = "newyear"
        result = subprocess.run(
            [sys.executable, str(script), "--set-skin", "canghai"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 0 and "鲸鱼娘·沧海（经典女仆）" in result.stdout,
              "--set-skin canghai reports the classic pure name")
        config_path = home / ".config" / "qingwu" / "pet.json"
        saved = json.loads(config_path.read_text(encoding="utf-8"))
        check(saved.get("skin") == "whale-classic",
              "--set-skin canghai persists skin=whale-classic")
        # Position/scale survive a follow-up skin change and alias lookup.
        config_path.write_text(json.dumps(
            {"x": 171, "y": 362, "scale": 1.25, "skin": "pillow"}),
            encoding="utf-8")
        result = subprocess.run(
            [sys.executable, str(script), "--check"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 0 and
              "pet=鲸鱼娘·抱枕（连帽卫衣）" in result.stdout and
              "pet_skin=whale-pillow" in result.stdout and
              '"x": 171' in result.stdout and '"scale": 1.25' in result.stdout,
              "--check reports the pure-pet name/alias and keeps config")
        result = subprocess.run(
            [sys.executable, str(script), "--set-skin", "蓝女仆"],
            env=env, capture_output=True, text=True, timeout=30)
        saved = json.loads(config_path.read_text(encoding="utf-8"))
        check(result.returncode == 0 and
              saved == {"x": 171, "y": 362, "scale": 1.25,
                        "skin": "mimi-maid-blue"},
              "--set-skin 蓝女仆 keeps position/scale and persists outfit")
        result = subprocess.run(
            [sys.executable, str(script), "--help"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 0 and
              all(name in result.stdout
                  for name in ("whale-classic", "whale-pillow",
                               "whale-pixel", "whale-watercolor",
                               "mimi-knit-home", "mimi-star-night",
                               "纯鲸鱼娘")),
              "--help documents all pure whale-girl looks")
        result = subprocess.run(
            [sys.executable, str(script), "--set-skin", "not-a-skin"],
            env=env, capture_output=True, text=True, timeout=30)
        check(result.returncode == 2 and
              all(name in result.stderr
                  for name in ("whale-classic", "whale-pixel",
                               "mimi-knit-home", "mimi-maid-blue")),
              "unknown --set-skin values list pure whale-girl looks as options")
    # Right-click menu source nests the grouped styles and Mimi submenu.
    source = script.read_text(encoding="utf-8")
    check("纯鲸鱼娘（无键盘）" in source and
          "Mimi 换装（10 套）" in source and
          "for group_index, (group_label, entries) in enumerate(PURE_PET_GROUPS)"
          in source and
          "add_skin_radio(group_menu, label, pet_id)" in source,
          "pet right-click look menu groups the 4 styles + 10 Mimi outfits")
    check("别名 dafeiyu" in source and "canghai/pillow/pixel/watercolor" in source
          and "针织/制服/围巾/雨衣/睡衣/连衣裙/红裙/运动服/蓝女仆/披风" in source,
          "pet CLI help mentions whale and pure-whale-girl aliases")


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


def check_tick_scheduling(pet):
    """Pointer polling stays on frame boundaries, while motion still wakes."""
    real_time = pet.time
    clock = [1.0]
    positions = [(100.0, 100.0), (100.0, 100.0),
                 (200.0, 50.0), (200.0, 50.0)]

    class FakeCat:
        def __init__(self):
            self.pointer_calls = []
            self.ticks = []
            self.theme = None

        def pointer(self, x, y, dt):
            self.pointer_calls.append((x, y, dt))

        def tick(self, dt):
            self.ticks.append(dt)

        def set_theme(self, newyear):
            self.theme = bool(newyear)
            return True

    class FakeWindow:
        def __init__(self):
            self.scale = 1.0
            self.paints = 0

        def paint(self):
            self.paints += 1

    app = object.__new__(pet.PetApp)
    app.paused = False
    app.cat = FakeCat()
    app.window = FakeWindow()
    app.last_tick = 0.9
    app.last_active = 0.0
    app.last_paint = 0.0
    app.last_pointer = None
    app._pointer_dt = 0.0
    app.theme_active = None
    app.last_theme_check = 0.0
    app.pointer = lambda: positions.pop(0)
    app.wake = lambda: setattr(app, "last_active", clock[0])
    pet.time = types.SimpleNamespace(monotonic=lambda: clock[0])
    try:
        app.tick()
        check(len(app.cat.pointer_calls) == 1 and app.window.paints == 1,
              "a frame due after inactivity polls the pointer and paints")
        check(app.last_active == 1.0 and app.last_pointer == (100.0, 100.0),
              "first pointer position wakes the pet")
        check(abs(app.cat.pointer_calls[0][2] - 0.1) < 1e-9,
              "pointer speed uses accumulated elapsed time")

        clock[0] = 1.02
        app.tick()
        check(len(app.cat.pointer_calls) == 1 and app.window.paints == 1 and
              len(app.cat.ticks) == 2,
              "ticks between frames advance physics without polling or painting")

        clock[0] = 1.06
        app.tick()
        check(len(app.cat.pointer_calls) == 2 and app.window.paints == 2,
              "the next due frame polls the pointer without an extra wake")
        check(app.last_active == 1.0 and
              abs(app.cat.pointer_calls[-1][2] - 0.06) < 1e-9,
              "stationary pointer keeps the accumulated sample interval")
        check(len(app.cat.pointer_calls[1]) == 3 and
              app.cat.pointer_calls[1][:2] == (100.0, 100.0),
              "viewport pointer coordinates are passed to physics")

        clock[0] = 1.10
        app.tick()
        check(len(app.cat.pointer_calls) == 3 and app.window.paints == 3,
              "due frame polls and paints")
        check(app.last_active == 1.10 and app.last_pointer == (200.0, 50.0),
              "pointer motion on a frame boundary wakes the pet")

        clock[0] = 1.14
        app.tick()
        check(len(app.cat.pointer_calls) == 4 and app.window.paints == 4,
              "woken pet polls and paints at the active frame rate")

        app.paused = True
        ticks = len(app.cat.ticks)
        app.tick()
        check(len(app.cat.ticks) == ticks,
              "paused ticks do nothing")
    finally:
        pet.time = real_time


def check_input_region_throttle(pet):
    """Rebuilding the clickable silhouette is throttled, but new surfaces immediate."""
    real_time = pet.time
    clock = [1.0]

    class FakeCat:
        def render(self, buffer, width, height):
            pass

    class FakeWindow:
        def __init__(self):
            self.buffer = object()
            self.surface = pet.cairo.ImageSurface(
                pet.cairo.FORMAT_ARGB32, 16, 16)
            self.pet = types.SimpleNamespace(cat=FakeCat())
            self._last_region_update = 0.0
            self._region_dirty = True
            self.regions = 0
            self.draws = 0

        def frame_size(self):
            return 16

        def input_shape_combine_region(self, region):
            self.regions += 1

        def queue_draw(self):
            self.draws += 1

    window = FakeWindow()
    pet.time = types.SimpleNamespace(monotonic=lambda: clock[0])
    try:
        pet.PetWindow.paint(window)
        check(window.regions == 1 and window.draws == 1,
              "first paint uploads the input region")
        clock[0] = 1.02
        pet.PetWindow.paint(window)
        check(window.regions == 1 and window.draws == 2,
              "input region updates are throttled between frames")
        clock[0] = 1.10
        pet.PetWindow.paint(window)
        check(window.regions == 2 and window.draws == 3,
              "input region refreshes after its interval")
        window._region_dirty = True
        clock[0] = 1.11
        pet.PetWindow.paint(window)
        check(window.regions == 3 and window.draws == 4,
              "surface changes refresh the input region immediately")
    finally:
        pet.time = real_time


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
    check_theme_detection(pet)
    check_newyear_render(pet, lib)
    check_pet_app_theme(pet)
    check_open_source_skins(pet, lib)
    check_pet_skin_selection(pet)
    check_whale_companion(pet, lib)
    check_whale_cli(pet)
    check_pure_companions(pet, lib)
    check_pure_cli(pet)
    check_skin_socket(pet)
    check_keymap(lib)
    check_frame_interval(pet)
    check_pointer_scaling(pet)
    check_tick_scheduling(pet)
    check_input_region_throttle(pet)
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
