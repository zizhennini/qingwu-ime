#!/usr/bin/env bash
# 用无头 Firefox 定格 docs/qingwu-ime-linux.html，生成 README 截图。
# 页面支持 ?capture=1&t=秒数，不依赖真实输入法会话或录屏工具。
# 输出 1920x1080 WebP（三张合计约 350 KB），需要 Firefox 与 Pillow。
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
firefox="${FIREFOX:-firefox}"
command -v "$firefox" >/dev/null 2>&1 || {
    echo "需要 Firefox（可用 FIREFOX=/path/to/firefox 指定）" >&2
    exit 1
}
python="${PYTHON:-python3}"
"$python" -c 'import PIL' 2>/dev/null || {
    echo "需要 Pillow（可用 PYTHON=/path/to/python3 指向已安装 Pillow 的解释器）" >&2
    exit 1
}

page="$("$python" -c 'import pathlib, sys; print(pathlib.Path(sys.argv[1]).as_uri())' \
    "$root/docs/qingwu-ime-linux.html")"
out="$root/docs/images"
mkdir -p "$out"

# 独立 profile，即使桌面正在运行 Firefox 也能截图；snap 版 Firefox 只能访问
# $HOME/snap/firefox/common，因此把临时 profile 放在那里。
if snap list firefox >/dev/null 2>&1; then
    profile="$HOME/snap/firefox/common/.qingwu-capture-profile"
    mkdir -p "$profile"
    cleanup_profile=""
else
    profile="$(mktemp -d "${TMPDIR:-/tmp}/qingwu-capture-profile.XXXXXX")"
    cleanup_profile="$profile"
fi
cleanup() {
    [[ -n "${cleanup_profile:-}" ]] && rm -rf "$cleanup_profile"
    return 0
}
trap cleanup EXIT

capture() {
    local name="$1"
    local at="$2"
    local tmp="$out/$name.png"
    rm -f "$tmp"
    timeout 90 "$firefox" --headless --no-remote --profile "$profile" \
        --window-size=1920,1080 --screenshot="$tmp" \
        "$page?capture=1&t=$at" >/dev/null 2>&1 || true
    if [[ ! -f "$tmp" ]]; then
        echo "截图失败：请确认 Firefox 可用（可用 FIREFOX=/path/to/firefox 指定）" >&2
        exit 1
    fi
    # 截图是纯色渐变界面，WebP q88 与 PNG 视觉一致，体积却只有约五分之一。
    "$python" - "$tmp" "$out/$name.webp" <<'PY'
import sys
from PIL import Image
with Image.open(sys.argv[1]) as im:
    im.convert("RGB").save(sys.argv[2], "WEBP", quality=88, method=6)
PY
    rm -f "$tmp"
    printf '%-16s %s\n' "$name.webp" "$(du -h "$out/$name.webp" | cut -f1)"
}

# 9.5–15.5s 实机打字：全拼弹窗；15.5–21s 主题墙；21–25.5s 托盘菜单。
# 20.0s 时 13 张主题卡全部入场，聚光灯落在最后一张「青梧新岁」。
capture input 11.4
capture themes 20.0
capture tray 22.6
