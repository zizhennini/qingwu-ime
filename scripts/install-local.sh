#!/usr/bin/env bash
# 构建本地开发包并安装到当前系统，方便在日常使用中验证最新改动。
#
#   bash scripts/install-local.sh               # 构建 -> 安装 -> 重启 fcitx 与托盘
#   bash scripts/install-local.sh --build-only  # 只构建，不安装
#   bash scripts/install-local.sh --no-restart  # 安装后不重启输入法
#
# 包版本为 <项目版本>+local.<日期>.<提交>，高于最近的正式版，后续正式包仍能
# 正常覆盖升级。安装需要管理员权限：优先无密码 sudo，否则弹出 GNOME 授权框。
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_ONLY=0
RESTART=1
for arg in "$@"; do
    case "$arg" in
        --build-only) BUILD_ONLY=1 ;;
        --no-restart) RESTART=0 ;;
        -h|--help)
            sed -n '2,7p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "未知参数：$arg（可用 --build-only / --no-restart）" >&2
            exit 2
            ;;
    esac
done

BASE="$(sed -n 's/^project(qingwu-ime VERSION \([0-9][0-9.]*\).*/\1/p' \
    "$ROOT/CMakeLists.txt")"
if [ -z "$BASE" ]; then
    echo "无法从 CMakeLists.txt 读取项目版本" >&2
    exit 1
fi

STAMP="$(date +%Y%m%d.%H%M)"
SHA="$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo nogit)"
DIRTY=""
if ! git -C "$ROOT" diff --quiet --ignore-submodules 2>/dev/null ||
   ! git -C "$ROOT" diff --cached --quiet --ignore-submodules 2>/dev/null; then
    DIRTY=".dirty"
fi
VERSION="${VERSION:-$BASE+local.$STAMP.$SHA$DIRTY}"
ARCH="$(dpkg --print-architecture)"
DEB="$ROOT/dist/qingwu-ime_${VERSION}_${ARCH}.deb"

echo "==> 本地开发版本 $VERSION"
if [ "$DIRTY" = ".dirty" ]; then
    echo "    注意：工作区有未提交改动，包内代码与 git 记录不完全一致。"
fi
VERSION="$VERSION" bash "$ROOT/scripts/build-deb.sh"

if [ ! -f "$DEB" ]; then
    echo "未找到构建产物：$DEB" >&2
    exit 1
fi
echo "==> 产物 $DEB"

if [ "$BUILD_ONLY" -eq 1 ]; then
    exit 0
fi

echo "==> 安装（会请求管理员权限）"
if [ "$(id -u)" -eq 0 ]; then
    dpkg -i "$DEB"
elif sudo -n true 2>/dev/null; then
    sudo dpkg -i "$DEB"
elif command -v pkexec >/dev/null 2>&1 &&
     [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    pkexec /usr/bin/dpkg -i "$DEB"
else
    echo "没有可用的授权方式，请手动执行：" >&2
    echo "    sudo dpkg -i $DEB" >&2
    exit 1
fi

if [ "$RESTART" -eq 0 ]; then
    exit 0
fi

if pgrep -x fcitx5 >/dev/null 2>&1; then
    echo "==> 重启 fcitx5"
    fcitx5 -r -d >/dev/null 2>&1 || true
elif pgrep -x fcitx >/dev/null 2>&1; then
    echo "==> 重启 fcitx"
    fcitx -r -d >/dev/null 2>&1 || true
fi

if [ -x /usr/bin/qingwu-tray ] &&
   [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    echo "==> 重启 qingwu-tray"
    pkill -f '/usr/bin/qingwu-tray$' 2>/dev/null || true
    sleep 1
    nohup setsid /usr/bin/python3 /usr/bin/qingwu-tray \
        >/tmp/qingwu-tray.log 2>&1 < /dev/null &
fi

# Only restart the pet when it was already visible; installing an update must
# not pop a cat onto the desktop for users who turned it off.
if pgrep -f '^/usr/bin/python3 /usr/bin/qingwu-pet$' >/dev/null 2>&1; then
    echo "==> 重启 qingwu-pet"
    pkill -f '^/usr/bin/python3 /usr/bin/qingwu-pet$' 2>/dev/null || true
    sleep 1
    nohup setsid /usr/bin/python3 /usr/bin/qingwu-pet \
        >/tmp/qingwu-pet.log 2>&1 < /dev/null &
fi

sleep 1
if [ -x /usr/bin/qingwu-tray ]; then
    echo "==> 当前状态"
    /usr/bin/python3 /usr/bin/qingwu-tray --check 2>/dev/null | sed -n '1,6p' || true
fi
if [ -x /usr/bin/qingwu-pet ]; then
    /usr/bin/python3 /usr/bin/qingwu-pet --check 2>/dev/null | sed -n '1,3p' || true
fi
