#!/usr/bin/env python3
"""Regression test for qingwu-config --export / --import.

Runs the real script against throwaway XDG directories, with hot reload
disabled so a developer's live fcitx session is never touched.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

FAILURES = []


def check(condition, message):
    if not condition:
        FAILURES.append(message)
        print("FAIL: %s" % message, file=sys.stderr)


def run(config, env, *args, stdin=None):
    return subprocess.run(
        [sys.executable, config, *args], env=env, input=stdin, text=True,
        capture_output=True, timeout=30)


def main():
    if len(sys.argv) != 2:
        print("usage: %s QINGWU_CONFIG" % sys.argv[0], file=sys.stderr)
        return 2
    config = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory(prefix="qingwu-backup-") as tmp:
        root = Path(tmp)
        home = root / "home"
        config_home = root / "config"
        data_home = root / "data"
        out = root / "out"
        for path in (home, config_home, data_home, out):
            path.mkdir(parents=True)
        env = os.environ.copy()
        env.update({
            "HOME": str(home),
            "XDG_CONFIG_HOME": str(config_home),
            "XDG_DATA_HOME": str(data_home),
            "QINGWU_CONFIG_NO_RELOAD": "1",
        })

        def ok(result, label):
            check(result.returncode == 0,
                  "%s failed: %s" % (label, result.stderr.strip()))
            return result

        def read_json(path):
            with open(path, encoding="utf-8") as f:
                return json.load(f)

        def phrases_file():
            return (config_home / "qingwu" / "phrases.tsv").read_text(
                encoding="utf-8")

        def config_file():
            return read_json(config_home / "qingwu" / "config.json")

        ok(run(config, env, "--set", "page_size", "7"), "set page_size")
        ok(run(config, env, "--set", "layout", "horizontal"), "set layout")
        ok(run(config, env, "--set", "shuangpin", "xiaohe"), "set shuangpin")
        ok(run(config, env, "--set", "theme_follow_system", "1"),
           "set theme_follow_system")
        ok(run(config, env, "--set", "theme_light", "qingwu-qingjian-light"),
           "set theme_light")
        ok(run(config, env, "--set", "theme_dark", "qingwu-qingjian-dark"),
           "set theme_dark")
        ok(run(config, env, "--set", "theme_effect", "fireworks"),
           "set theme_effect")
        check(run(config, env, "--set", "theme_effect", "bogus").returncode != 0,
              "invalid theme_effect rejected by --set")
        ok(run(config, env, "--set", "paired_punctuation", "0"),
           "set paired_punctuation")
        ok(run(config, env, "--set", "traditional", "1"),
           "set traditional")
        ok(run(config, env, "--set", "enable_memory", "0"),
           "set enable_memory")
        ok(run(config, env, "--set", "enable_bigram", "0"),
           "set enable_bigram")
        ok(run(config, env, "--set", "enable_mixed", "0"),
           "set enable_mixed")
        ok(run(config, env, "--set", "fuzzy", "ian_iang"),
           "set fuzzy by group name")
        check(config_file()["fuzzy"] == 256,
              "named fuzzy group stores its bit")
        ok(run(config, env, "--set", "fuzzy", "896"),
           "set ten-bit fuzzy mask")
        check(config_file()["fuzzy"] == 896,
              "fuzzy mask stores all ten bits")
        check(run(config, env, "--set", "fuzzy", "1024").returncode != 0,
              "fuzzy above 1023 rejected by --set")
        ok(run(config, env, "--add-phrase", "zg", "中国"), "add phrase zg")
        ok(run(config, env, "--add-phrase", "rq", "今天是{date}"),
           "add phrase rq")
        user_tsv = data_home / "qingwu" / "user.tsv"
        user_tsv.parent.mkdir(parents=True)
        user_tsv.write_text("你好\t42\n这个\t7\n", encoding="utf-8")

        backup = out / "first.json"
        ok(run(config, env, "--export", str(backup)), "export file")
        data = read_json(backup)
        check(data.get("format") == "qingwu-backup", "backup format")
        check(data.get("format_version") == 1, "backup version")
        check(data["config"]["page_size"] == 7, "exported page_size")
        check(data["config"]["layout"] == "horizontal", "exported layout")
        check(data["config"]["shuangpin"] == "xiaohe", "exported shuangpin")
        check(data["config"]["theme_follow_system"] is True,
              "exported theme_follow_system")
        check(data["config"]["theme_light"] == "qingwu-qingjian-light",
              "exported theme_light")
        check(data["config"]["theme_dark"] == "qingwu-qingjian-dark",
              "exported theme_dark")
        check(data["config"]["theme_effect"] == "fireworks",
              "exported theme_effect")
        check(data["config"]["paired_punctuation"] is False,
              "exported paired_punctuation")
        check(data["config"]["traditional"] is True,
              "exported traditional")
        check(data["config"]["enable_memory"] is False,
              "exported enable_memory")
        check(data["config"]["enable_bigram"] is False,
              "exported enable_bigram")
        check(data["config"]["enable_mixed"] is False,
              "exported enable_mixed")
        check(data["config"]["fuzzy"] == 896,
              "exported ten-bit fuzzy mask")
        check(["zg", "中国"] in data["phrases"], "exported phrase")
        check(data["user_dict"] == [["你好", 42], ["这个", 7]],
              "exported user dictionary")

        # Restore into a clean profile: config and phrases apply now, the
        # dictionary waits for the next engine start.
        shutil.rmtree(config_home / "qingwu", ignore_errors=True)
        shutil.rmtree(data_home / "qingwu", ignore_errors=True)
        ok(run(config, env, "--import", str(backup)), "import file")
        check(config_file()["page_size"] == 7, "imported page_size")
        check(config_file()["layout"] == "horizontal", "imported layout")
        check(config_file()["theme_effect"] == "fireworks",
              "imported theme_effect")
        check(config_file()["fuzzy"] == 896,
              "imported ten-bit fuzzy mask")
        check(config_file()["traditional"] is True,
              "imported traditional")
        check(config_file()["enable_memory"] is False,
              "imported enable_memory")
        check(config_file()["enable_bigram"] is False,
              "imported enable_bigram")
        check(config_file()["enable_mixed"] is False,
              "imported enable_mixed")
        check("zg\t中国" in phrases_file(), "imported phrase")
        pending = data_home / "qingwu" / "user.import.tsv"
        check(pending.is_file(), "pending dictionary created")
        if pending.is_file():
            lines = pending.read_text(encoding="utf-8").splitlines()
            check("你好\t42" in lines and "这个\t7" in lines,
                  "pending dictionary counts")
            check(not lines or not lines[0].startswith("#replace"),
                  "merge import has no replace marker")
        shown = ok(run(config, env, "--show"), "show").stdout
        check("待导入词频: 2 条" in shown, "show reports pending words")

        # A second backup: merge keeps local-only keys and appends phrases.
        second = out / "second.json"
        second.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {"page_size": 5, "full_shape": True},
            "phrases": [["new", "新"], ["zg", "中国"]],
            "user_dict": [["你好", 100], ["北京", 3]],
        }, ensure_ascii=False), encoding="utf-8")
        ok(run(config, env, "--import", str(second)), "merge import")
        merged = config_file()
        check(merged["page_size"] == 5, "merge applies new keys")
        check(merged["layout"] == "horizontal", "merge keeps local keys")
        check(merged["shuangpin"] == "xiaohe", "merge keeps local shuangpin")
        check(merged["theme_follow_system"] is True,
              "merge keeps local theme_follow_system")
        check(merged["theme_light"] == "qingwu-qingjian-light",
              "merge keeps local theme_light")
        check(merged["theme_effect"] == "fireworks",
              "merge keeps local theme_effect")
        check(merged["paired_punctuation"] is False,
              "merge keeps local paired_punctuation")
        check(merged["traditional"] is True,
              "merge keeps local traditional")
        check(merged["enable_memory"] is False,
              "merge keeps local enable_memory")
        check(merged["enable_bigram"] is False,
              "merge keeps local enable_bigram")
        check(merged["enable_mixed"] is False,
              "merge keeps local enable_mixed")
        check(merged["fuzzy"] == 896,
              "merge keeps local ten-bit fuzzy mask")
        merged_phrases = phrases_file()
        check("zg\t中国" in merged_phrases and "new\t新" in merged_phrases,
              "merge keeps and appends phrases")
        check(merged_phrases.count("zg\t中国") == 1, "merge dedupes phrases")
        merged_pending = pending.read_text(encoding="utf-8").splitlines()
        check("这个\t7" in merged_pending,
              "merge keeps words staged by an earlier import")
        check("你好\t100" in merged_pending,
              "merge overrides an earlier staged count")

        # --replace restores the backup exactly.
        ok(run(config, env, "--import", str(second), "--replace"),
           "replace import")
        replaced = config_file()
        check(replaced["page_size"] == 5, "replace page_size")
        check(replaced["layout"] == "vertical", "replace resets unknown keys")
        check(replaced["shuangpin"] == "", "replace resets shuangpin")
        check(replaced["theme_follow_system"] is False,
              "replace resets theme_follow_system")
        check(replaced["theme_light"] == "qingwu-zhuying",
              "replace resets theme_light")
        check(replaced["theme_effect"] == "both",
              "replace resets theme_effect")
        check(replaced["paired_punctuation"] is True,
              "replace resets paired_punctuation")
        check(replaced["traditional"] is False,
              "replace resets traditional")
        check(replaced["enable_memory"] is True,
              "replace resets enable_memory")
        check(replaced["enable_bigram"] is True,
              "replace resets enable_bigram")
        check(replaced["enable_mixed"] is True,
              "replace resets enable_mixed")
        check(replaced["fuzzy"] == 0,
              "replace resets fuzzy")
        replaced_phrases = phrases_file()
        check("new\t新" in replaced_phrases and
              "rq\t今天是{date}" not in replaced_phrases,
              "replace drops local phrases")
        lines = pending.read_text(encoding="utf-8").splitlines()
        check(lines and lines[0] == "#replace", "replace marker staged")
        check("你好\t100" in lines and "北京\t3" in lines,
              "replace words staged")

        # stdout/stdin round trip.
        exported = ok(run(config, env, "--export", "-"), "export stdout")
        check(read_json_text(exported.stdout)["format"] == "qingwu-backup",
              "stdout is a backup")
        ok(run(config, env, "--import", "-", "--replace", stdin=exported.stdout),
           "import stdin")

        # Full ten-bit fuzzy masks import; 1024 is out of range and rejected.
        upper = out / "upper.json"
        upper.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {"fuzzy": 1023},
            "phrases": [],
            "user_dict": [],
        }), encoding="utf-8")
        ok(run(config, env, "--import", str(upper)), "import fuzzy 1023")
        check(config_file()["fuzzy"] == 1023,
              "import accepts full ten-bit fuzzy mask")
        bad_fuzzy = out / "bad-fuzzy.json"
        bad_fuzzy.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {"fuzzy": 1024},
            "phrases": [],
            "user_dict": [],
        }), encoding="utf-8")
        bad = run(config, env, "--import", str(bad_fuzzy))
        check(bad.returncode != 0, "import rejects fuzzy above 1023")
        check(config_file()["fuzzy"] == 1023,
              "invalid import leaves fuzzy unchanged")
        before_traditional = config_file()["traditional"]
        bad_traditional = out / "bad-traditional.json"
        bad_traditional.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {"traditional": "yes"},
            "phrases": [],
            "user_dict": [],
        }), encoding="utf-8")
        bad = run(config, env, "--import", str(bad_traditional))
        check(bad.returncode != 0,
              "import rejects non-boolean traditional value")
        check(config_file()["traditional"] is before_traditional,
              "invalid traditional import leaves config unchanged")
        bad_bigram = out / "bad-bigram.json"
        bad_bigram.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {"enable_bigram": "yes"},
            "phrases": [],
            "user_dict": [],
        }), encoding="utf-8")
        bad = run(config, env, "--import", str(bad_bigram))
        check(bad.returncode != 0,
              "import rejects non-boolean enable_bigram value")
        check(config_file()["enable_bigram"] is True,
              "invalid enable_bigram import leaves config unchanged")
        bad_mixed = out / "bad-mixed.json"
        bad_mixed.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {"enable_mixed": "yes"},
            "phrases": [],
            "user_dict": [],
        }), encoding="utf-8")
        bad = run(config, env, "--import", str(bad_mixed))
        check(bad.returncode != 0,
              "import rejects non-boolean enable_mixed value")
        check(config_file()["enable_mixed"] is True,
              "invalid enable_mixed import leaves config unchanged")

        # Invalid input must fail without touching the profile.
        bad = run(config, env, "--import", "-", stdin='{"format":"nope"}')
        check(bad.returncode != 0, "invalid backup rejected")
        bad = run(config, env, "--replace", "--show")
        check(bad.returncode != 0, "--replace requires --import")

        # Auto-named export lands in the working directory.
        auto = subprocess.run(
            [sys.executable, config, "--export"], env=env, cwd=str(out),
            text=True, capture_output=True, timeout=30)
        ok(auto, "auto export")
        check(any(out.glob("qingwu-backup-*.json")), "auto export file name")

    if FAILURES:
        print("%d backup assertion(s) failed" % len(FAILURES), file=sys.stderr)
        return 1
    print("backup tests passed")
    return 0


def read_json_text(text):
    return json.loads(text)


if __name__ == "__main__":
    sys.exit(main())
