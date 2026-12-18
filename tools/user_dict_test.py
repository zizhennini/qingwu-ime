#!/usr/bin/env python3
"""Regression test for qingwu-config --list-user / --remove-user / --clear-user.

Runs the real script against throwaway XDG directories with hot reload
disabled. Word-frequency edits are staged in user.import.tsv; removals use
incremental #remove ops, clears use an authoritative empty #replace snapshot.
"""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

FAILURES = []


def check(condition, message):
    if not condition:
        FAILURES.append(message)
        print("FAIL: %s" % message, file=sys.stderr)


def run(config, env, *args):
    return subprocess.run(
        [sys.executable, config, *args], env=env, input=None, text=True,
        capture_output=True, timeout=30)


def main():
    if len(sys.argv) != 2:
        print("usage: %s QINGWU_CONFIG" % sys.argv[0], file=sys.stderr)
        return 2
    config = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory(prefix="qingwu-user-") as tmp:
        root = Path(tmp)
        home = root / "home"
        config_home = root / "config"
        data_home = root / "data"
        for path in (home, config_home, data_home):
            path.mkdir(parents=True)
        env = os.environ.copy()
        env.update({
            "HOME": str(home),
            "XDG_CONFIG_HOME": str(config_home),
            "XDG_DATA_HOME": str(data_home),
            "QINGWU_CONFIG_NO_RELOAD": "1",
        })
        data_dir = data_home / "qingwu"
        data_dir.mkdir(parents=True)
        user_tsv = data_dir / "user.tsv"
        pending = data_dir / "user.import.tsv"
        original = "你好\t42\n这个\t7\n北京\t42\n"
        user_tsv.write_text(original, encoding="utf-8")

        def ok(result, label):
            check(result.returncode == 0,
                  "%s failed: %s" % (label, result.stderr.strip()))
            return result

        listed = ok(run(config, env, "--list-user"), "list user")
        check("用户词库:" in listed.stdout, "list header")
        check("你 好" not in listed.stdout and "你好" in listed.stdout,
              "list contains 你好")
        # Sorted by count desc, then text.
        lines = [line for line in listed.stdout.splitlines()
                 if line.strip().startswith(tuple("0123456789"))]
        check(len(lines) == 3, "lists all three learned words")
        check("这个" in lines[-1], "lowest count sorts last")

        removed = ok(run(config, env, "--remove-user", "你好"), "remove user")
        check("下次启动输入法时生效" in removed.stdout, "remove is staged")
        check(user_tsv.read_text(encoding="utf-8") == original,
              "user.tsv is not edited under a running engine")
        pending_lines = pending.read_text(encoding="utf-8").splitlines()
        check(pending_lines == ["#remove\t你好"],
              "removal stages a single incremental #remove op")
        check(not any(line.startswith("这个\t") for line in pending_lines),
              "removal does not rewrite unrelated counts")

        listed = ok(run(config, env, "--list-user"), "list after remove")
        check("你好" not in listed.stdout, "removed word no longer listed")
        check("这个" in listed.stdout and "北京" in listed.stdout,
              "other words still listed")
        check("待生效" in listed.stdout, "list mentions pending change")

        exported = ok(run(config, env, "--export", "-"), "export after remove")
        exported_words = dict(json.loads(exported.stdout)["user_dict"])
        check("你好" not in exported_words, "export reflects staged removal")
        check(exported_words == {"这个": 7, "北京": 42},
              "export keeps remaining learned words")

        missing = run(config, env, "--remove-user", "不存在的词")
        check(missing.returncode != 0, "removing an absent word fails")
        check("没有" in missing.stderr, "absent word error message")

        # Merging an import after a staged removal appends a set op; replaying
        # the ops in order restores that word without touching other entries.
        restore = root / "restore.json"
        restore.write_text(json.dumps({
            "format": "qingwu-backup",
            "format_version": 1,
            "config": {},
            "phrases": [],
            "user_dict": [["你好", 5]],
        }, ensure_ascii=False), encoding="utf-8")
        ok(run(config, env, "--import", str(restore)), "merge import restore")
        listed = ok(run(config, env, "--list-user"), "list after restore")
        check("你好" in listed.stdout and "5" in listed.stdout,
              "later import op restores the removed word")
        check(pending.read_text(encoding="utf-8").splitlines() ==
              ["#remove\t你好", "你好\t5"],
              "ops keep removal-then-import order")

        cleared = ok(run(config, env, "--clear-user"), "clear user")
        check("下次启动输入法时生效" in cleared.stdout, "clear is staged")
        check(pending.read_text(encoding="utf-8") == "#replace\n",
              "clear stages an empty #replace snapshot")
        listed = ok(run(config, env, "--list-user"), "list after clear")
        check("还没有用户词频记录" in listed.stdout,
              "empty dictionary message after clear")
        check("北京" not in listed.stdout and "这个" not in listed.stdout,
              "clear hides every word")

        # Removing again against the cleared effective dictionary must fail.
        missing = run(config, env, "--remove-user", "北京")
        check(missing.returncode != 0, "removed words cannot be removed twice")

    if FAILURES:
        print("%d user-dictionary assertion(s) failed" % len(FAILURES),
              file=sys.stderr)
        return 1
    print("user dictionary tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
