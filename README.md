# 青梧输入法 · Linux 版（Fcitx 4 / Fcitx 5）

青梧输入法（Qingwu IME）是一款面向 Linux 桌面的中文拼音输入法：内置 146 万
条拼音词库，支持全拼、简拼、模糊音、双拼、逐音节组句与用户词频自学习；
同时提供 **Fcitx 4 与 Fcitx 5 两套原生插件**，在 GTK / Qt / X11 / Wayland
应用中都能直接输入中文。候选窗支持横排 / 竖排与 8 套主题，配置和皮肤都可以
通过 `qingwu-config` 或托盘菜单即时切换，无需重启输入法。

项目以 **GPL-3.0-only** 开源。青梧由知意输入法 Linux 移植版继续开发而来，
词库与产品行为参考 Windows 版知意输入法；完整的上游与参考项目见文末
[「参考项目与致谢」](#参考项目与致谢)。

## 效果演示

[在线查看输入法效果](https://zizhennini.github.io/qingwu-ime/) ·
[演示页面源码](docs/qingwu-ime-linux.html)

演示页面是独立的静态 HTML，无需构建；每次推送到 `main` 分支时，
GitHub Actions 会自动将 `docs/` 发布到 GitHub Pages。

## 双框架自动识别

同一个源码树、同一个引擎（`src/core/`），为两个框架各提供一层薄适配：

| 前端 | 源码 | 产物 | 安装位置 |
|---|---|---|---|
| Fcitx 4 | `src/fcitx/qingwu_addon.cpp` | `fcitx-qingwu.so` | `/usr/lib/<triplet>/fcitx/` |
| Fcitx 5 | `src/fcitx5/qingwu_addon.cpp` | `libqingwu.so` | `/usr/lib/<triplet>/fcitx5/` |

构建时自动检测主机可用的框架 SDK（`QINGWU_ENABLE_FCITX4` /
`QINGWU_ENABLE_FCITX5`，默认 `AUTO`）：fcitx5 机器只编 fcitx5 插件，fcitx4
机器照旧只编 fcitx4 插件，两者都装了就都编（deb 的 `Depends` 按实际编出的
前端自动生成 `fcitx-bin | fcitx5` 二选一）。两个前端喂给引擎的按键流完全
一致，行为、配置、词典、用户词库完全相同；`tools/qingwu_fcitx5_test.cpp`
用 fcitx5 官方 testfrontend 在进程内回放按键断言提交串，与 fcitx4 的 ABI
契约测试一并跑在 `ctest` 里。CI 通过 `QINGWU_FRONTEND` 覆盖自动检测，确保
每个发行版只生成目标框架的插件。

## 为什么最初是 Fcitx 4

目标机器（Ubuntu 20.04）默认且正在运行的输入法框架是 `fcitx 4.2.9.7`，
GTK/Qt/XIM 前端与 `im-config` 都已配置好；而源里的 fcitx5 是 2020 年的早期
git 快照。用 Fcitx 4 可以做到「装完 `fcitx -r` 就能用」，同时引擎与框架完全
解耦；现在 fcitx5 适配层补齐后，同一份代码在两种框架上都能用。

## 从 Windows 版复用了什么

| 资产 | 复用方式 |
|---|---|
| 146 万条拼音词库 (`pinyin.dict.db.zip`) | 构建期由 `scripts/build_dictionary.py` 转成 Linux 二进制索引 |
| 拼音/双拼方案 `schemas/*.schema.json` | 原样随包安装，运行时直接解析双拼映射 |
| 合法音节集合 (`spellings` 表) | 生成 `qingwu.syllables`，供音节切分使用 |
| `default.json` / `themes.json` / `punctuation.json` / 英文词表 | 原样随包安装 |
| 二进制词典的设计（定宽 POD + mmap + 前缀/简拼索引） | 按 `docs/dictionary.md` 的思路重新实现为自描述格式 |
| 组句、简拼、模糊音、自学习、中文标点、双拼的产品行为 | 按上游文档与 schema 实现 |

Windows 版的 TSF/IMM 前端、命名管道 + IOCP、Direct2D 候选窗、Win32 设置程序、
NSIS 安装器、WinHTTP/BCrypt 更新、DirectML 推理在本移植中**不复用**：
它们分别由 Fcitx 插件、框架自带候选窗、`qingwu-config`、deb 包替代。

## 架构

```
按键 (Fcitx KeySym)
   │  src/fcitx/qingwu_addon.cpp     —— Fcitx 4 适配层
   │  src/fcitx5/qingwu_addon.cpp    —— Fcitx 5 适配层（keyEvent → 引擎 → commit/preedit）
   ▼
src/core/engine.cpp     —— 会话状态、候选生成、组句、自学习、标点
   ├── dictionary.cpp   —— mmap 只读索引（全拼 / 首字母两套）
   ├── pinyin.cpp       —— 音节切分、模糊音变体、双拼转换
   └── config.cpp       —— XDG 配置 (nlohmann/json)
   ▲
data/                   —— 构建期从上游词库生成的二进制词典
```

`src/core/` 不依赖 Fcitx、X11、GLib，`tools/query.cpp` 可以脱离图形环境
完整回放按键序列，因此核心逻辑可以用 `ctest` 做回归测试；fcitx5 前端另有
进程内端到端测试（`fcitx5_end_to_end`）和全栈会话测试（见下文）。

## 功能

- 全拼、首字母简拼、模糊音（7 组）、5 种双拼方案
- 整词精确匹配、未输完的前缀补全、逐音节组句、部分选择（选单字后继续输入剩余拼音）
- 候选翻页、数字 / 空格选词、回车上屏原始编码、退格、Esc 清空
- 编码内编辑：←/→ 移动光标，Home/End 跳到首尾，Delete 删除光标后字符
  （打错一个字母时无需整段重输）
- 中文标点、全角、轻按 Shift 切换中英文
- 大写锁定（Caps Lock）直接输出大写英文字母，`Shift+Caps Lock` 输出小写
- 用户词频自学习（`$XDG_DATA_HOME/qingwu/user.tsv`）
- 候选数、候选窗横排/竖排、中文标点、模糊音、双拼等可配置

未移植（Windows 版特有或依赖未公开组件）：Laya 上文推荐模型、离线翻译、
语音输入、任务栏菜单、自动更新、备份迁移 GUI、IMM 兼容层。

已知限制：

- 中英文切换在两个框架上的机制不同：
  - **Fcitx 4**：轻按 Shift 由青梧自身处理（引擎内置英文子模式）。
  - **Fcitx 5**：遵循 fcitx5 全局惯例——轻按 Shift（全局 `AltTriggerKeys`，
    默认 `Shift_L`）或 `Ctrl+Space` 在核心层切换整个输入法的激活状态，与本机
    其它 fcitx5 输入法一致；青梧插件内不再做英文子模式，配置里的
    `default_english` 仅对 fcitx4 生效。
- 简拼索引由上游 `syllable_ids` 字段生成，个别词条切分有误，因此简拼候选
  排在全拼候选之后；全拼与组句不受影响。
- 打包体积主要来自 46 MiB 二进制词典（约 72 万条主索引 + 72 万条简拼索引）。

## 构建（不需要 root）

环境要求：CMake ≥ 3.15、C++17 编译器、Python 3、`dpkg-deb`，以及 fcitx4 或
fcitx5 之一（开发头文件可由脚本免 root 下载解包到 `.deps/sysroot`，fcitx5 的
distro 开发包已装时直接使用系统包）。Fcitx 5.1.19 及以上版本的头文件使用
`std::span`，对应目标会自动切换到 C++20；Fcitx 4 和旧版 Fcitx 5 仍使用 C++17：

```bash
bash scripts/fetch-sdk.sh     # 仅在首次构建时需要（下载 fcitx4/fcitx5 SDK）
bash scripts/build-deb.sh     # configure -> build -> ctest -> staging -> dpkg-deb
```

CI 或需要单前端包时可强制选择：

```bash
QINGWU_FRONTEND=fcitx4 bash scripts/build-deb.sh
QINGWU_FRONTEND=fcitx5 bash scripts/build-deb.sh
```

打包用 `cmake --install` 到 staging 目录再 `dpkg-deb -b -Zgzip -z1`：
CPack 默认的 xz 压缩在 46 MiB 二进制词典上会耗时过久，快速 gzip 只需几秒。

产物在 `dist/qingwu-ime_<版本>_<架构>.deb`。单独编译/测试：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
(cd build && ctest --output-on-failure)
./build/qingwu-query --data build/data --keys nihao
```

`qingwu-query` 的按键转义：`\B` 退格、`\D` 删除、`\<`/`\>` 左右移动、
`\H` 行首、`\]` 行尾、`\R` 回车、`\E` Esc、`\S` 空格、
`\N`/`\P` 翻页、`\T` 切换中英文；`--expect` / `--expect-commit` 用于断言。

强制只编某一端（模拟单框架机器）：

```bash
cmake -S . -B build-fc4 -DQINGWU_ENABLE_FCITX5=OFF   # fcitx4 机器
cmake -S . -B build-fc5 -DQINGWU_ENABLE_FCITX4=OFF   # fcitx5 机器
```

## GitHub 自动打包与发布

`.github/workflows/build-deb.yml` 在 Ubuntu 24.04 runner 上用容器矩阵分别构建
**Ubuntu 20.04、22.04、24.04 与 26.04** 四个目标，push 到 `main`、Pull Request
或手动触发时执行 configure → build → ctest → dpkg-deb，并把四个 `.deb` 分别作为
Actions artifact 上传；推送 `v*` 标签时还会自动创建 GitHub Release，把四个发行版
的安装包都作为附件发布。
CI 保留双框架代码兼容，但发布包按发行版拆分：Ubuntu 20.04 通过
`QINGWU_FRONTEND=fcitx4` 只构建 Fcitx 4；Ubuntu 22.04、24.04、26.04 通过
`QINGWU_FRONTEND=fcitx5` 只构建 Fcitx 5。每个容器只安装对应框架的开发包，
不需要同时安装 Fcitx 4/5，也不再下载另一套 SDK。

发布新版本只需打标签（版本号取标签去掉前导 `v`；非标签构建取 CMakeLists.txt
中的 `project(qingwu-ime VERSION ...)`）：

```bash
git tag v0.2.1
git push origin v0.2.1
```

Release 页面的“更新内容”取自 `CHANGELOG.md` 中与标签版本对应的章节，是面向
用户的版本摘要；打标签前请先补上该版本内容。若该章节缺失，工作流会退化为列出
两个标签之间的提交记录。

下载页面：https://github.com/zizhennini/qingwu-ime/releases

## 安装与使用

```bash
sudo dpkg -i dist/qingwu-ime_*.deb
fcitx5 -r                   # 重启正在运行的 fcitx5；fcitx4 机器则 fcitx -r
```

用 `Ctrl+Space` 开启输入法，`Ctrl+Shift` 切换到「青梧输入法」。
若系统默认框架不是 fcitx，先执行 `im-config -n fcitx` 并重新登录。

安装内容（以双前端包为例）：

| 路径 | 内容 |
|---|---|
| `/usr/lib/<triplet>/fcitx/fcitx-qingwu.so` | Fcitx 4 输入法插件 |
| `/usr/lib/<triplet>/fcitx5/libqingwu.so` | Fcitx 5 输入法插件 |
| `/usr/share/fcitx/addon/fcitx-qingwu.conf` | fcitx4 插件描述 |
| `/usr/share/fcitx/inputmethod/qingwu.conf` | fcitx4 输入法注册 |
| `/usr/share/fcitx5/addon/qingwu.conf` | fcitx5 插件描述（OnDemand） |
| `/usr/share/fcitx5/inputmethod/qingwu.conf` | fcitx5 输入法注册（Label=青） |
| `/usr/share/fcitx5/themes/qingwu*` | fcitx5 classic-ui 主题 ×8（5 套移植自青简 + 3 套青梧专属） |
| `/usr/share/fcitx/skin/qingwu*/` | fcitx4 经典皮肤 ×8（5 套移植自青简 + 3 套青梧专属） |
| `/usr/share/qingwu/data/` | 词典、音节表、双拼方案、出厂配置 |
| `/usr/bin/qingwu-config` | 配置工具（自动通知运行中的框架热加载） |

用户数据遵循 XDG：配置 `~/.config/qingwu/config.json`（两框架共用），
学习记录 `~/.local/share/qingwu/user.tsv`。卸载 deb 不会删除用户数据。

## 配置

```bash
qingwu-config --show
qingwu-config --set page_size 9
qingwu-config --set fuzzy 5            # 位掩码: z_zh=1 c_ch=2 s_sh=4 ...
qingwu-config --set shuangpin xiaohe   # 空字符串 = 全拼
qingwu-config --set layout horizontal  # 候选横排显示（默认 vertical 竖排）
qingwu-config --set chinese_punctuation 1
```

配置文件只由 `qingwu-config` 或手工编辑修改，引擎不会回写（框架退出时
只保存用户词频 `user.tsv`）。`qingwu-config` 写完会自动探测运行中的框架并
通知热加载：fcitx5 走 `Controller1.ReloadAddonConfig("qingwu")`（插件另有
inotify 监视 `~/.config/qingwu/` 兜底），fcitx4 走 `ReloadConfig`；均立即
生效，无需 `fcitx -r` / `fcitx5 -r`。

## 皮肤与主题（8 套）

8 套皮肤同时提供 fcitx4 与 fcitx5 两种格式：5 套移植自青简（配色、字号、边距
与青简 `crates/qingjian-render/themes/qingjian/theme.json` 默认主题逐字段一致），
3 套为青梧专属设计（渐变卡片 + 主题色顶边）：

| 主题 id | 外观 | 来源 |
|---|---|---|
| `qingwu` | **青梧墨玉**：墨青渐变底、玉色首候选（推荐暗色） | 青梧专属 |
| `qingwu-liuguang` | **青梧流光**：淡青到淡蓝渐变、青绿强调 | 青梧专属 |
| `qingwu-zhuying` | **青梧竹影**：暖白到浅竹绿渐变、竹青强调 | 青梧专属 |
| `qingwu-qingjian` | 青梧青简绿：淡绿底、深绿字 | 青简 |
| `qingwu-qingjian-light` | 青梧简白：白底黑字 | 青简 |
| `qingwu-qingjian-dark` | 青梧深黑：黑底白字 | 青简 |
| `qingwu-qingjian-orange` | 青梧青简橙：暖橙底、深棕字 | 青简 |
| `qingwu-qingjian-blue` | 青梧青简蓝：晴蓝底、深蓝字 | 青简 |

- fcitx5：用托盘菜单的「皮肤」直接切换（会补发
  `ReloadAddonConfig("classicui")` 即时换肤），或写
  `~/.config/fcitx5/conf/classicui.conf` 的 `Theme=qingwu` 后重启 fcitx5。
- fcitx4：`fcitx-config-gtk3` 的「外观 → 皮肤」里选择，或写
  `~/.config/fcitx/config` 的 `[Appearance] SkinName=qingwu`，
  改完 `fcitx -r` 生效。

fcitx5 主题由 `scripts/generate_fcitx5_themes.py` 从 fcitx4 皮肤转换生成后
提交在 `data/fcitx5-themes/`（背景图复用皮肤的 `input.png` 做 9-patch，
`Background/Margin` 即圆角边距）。皮肤 id 统一带 `qingwu` 前缀，与系统里
其它输入法的主题并存，互不覆盖。只想重建青梧专属的三套皮肤时可执行
`python3 scripts/generate_skin.py qingwu qingwu-liuguang qingwu-zhuying`。

## 托盘设置（图形界面）

`qingwu-tray` 是一个 AppIndicator 托盘小程序（登录后经
`/etc/xdg/autostart/qingwu-tray.desktop` 自启动），启动时通过 dbus 服务名
自动识别正在运行的框架（`org.fcitx.Fcitx5` / `org.fcitx.Fcitx`）：**当输入法
切换到青梧时**，系统托盘出现「青」图标（英文子模式为灰色 `EN` 图标），菜单
覆盖全部设置：

```
中 / 英切换
输入法     ▸  青梧 / 青简 / 搜狗 切换（与 qingjian-tray 对等）
候选词个数 ▸  1..10 单选
候选窗布局 ▸  竖排 / 横排 单选
双拼      ▸  全拼 / 小鹤 / 自然码 / 微软 / 搜狗 / ABC 单选
模糊音    ▸  7 组复选
中文标点 ✓  全角 ✓  简拼 ✓  组句 ✓  默认英文 ✓
皮肤      ▸  已安装皮肤/主题单选（含 fcitx 自带、青简系列与青梧专属）
重新启动 Fcitx4 / Fcitx5 / 退出托盘
```

点击菜单项即写 `~/.config/qingwu/config.json` 并触发热加载（fcitx4 走
`ReloadConfig`，fcitx5 走 `ReloadAddonConfig`，插件 inotify 兜底），**立即
生效**；皮肤在 fcitx4 下写 `SkinType=`、fcitx5 下写 `Theme=`，即时换肤。

```bash
qingwu-tray --check        # 无界面检查：框架 / 当前 IM / 状态 / 配置 / 皮肤 / 依赖
qingwu-tray --setup        # 禁用框架自带托盘（fcitx4 另含搜狗 dbusmenu 插件）
qingwu-tray --undo-setup   # 恢复
```

`--setup` 与青简 `qingjian-tray --setup` 的做法相同：fcitx4 的
notificationitem 在未激活时会画错图标，搜狗的 dbusmenu 插件会抢菜单点击
事件，托盘由 qingwu-tray 自己注册；fcitx5 下则是禁用 `notificationitem`
插件（用户级覆盖文件，`qingwu-tray --check` 可查看生效状态）。托盘图标只在
青梧激活时显示。注意 deb 安装后的 autostart 要**重新登录**才生效；当前
会话可先手动运行 `qingwu-tray &`（未运行时托盘上只有 fcitx 自带图标，
右键它当然没有青梧的皮肤菜单）。

实现备注：启动时若发现 `~/.local/share/dbus-1/services/` 里没有
`org.kde.StatusNotifierWatcher.service` 会自动补一个——长时间运行的会话
里 dbus-daemon 会对该名字的激活调用错答 `ServiceUnknown`，导致
libappindicator 静默放弃注册、图标永不出现（libappindicator 的 dbus-glib
缺陷，2026-11-13 在 Ubuntu 20.04 实测绕过）；该文件在正常环境下无副作用。

## 测试

`ctest` 覆盖：核心词典/组句/标点/中英切换、双拼（小鹤方案加载与部分选词）
与引擎级回归（`engine_regressions`：光标编辑、Caps Lock、配置重载等）、
fcitx4 候选词 ABI 契约（fcitx4 构建时）、fcitx5 插件进程内端到端
（`fcitx5_end_to_end`：激活、组句、数字/鼠标选词、翻页、退格、Esc、标点、
Caps Lock、配置热加载（inotify 与 `reloadConfig` 两路径）、
Ctrl+Space 去激活/再激活）。

全栈人工级验证（可选，需 Xvfb 与 xdotool，对用户会话零影响）：

```bash
apt-get download xdotool && dpkg-deb -x xdotool*.deb /tmp/xdotool-bin
xvfb-run -a bash scripts/test-fcitx5-session.sh   # 真实 fcitx5 守护进程 +
                                                  # GTK 输入模块 + XTEST 打字，
                                                  # 截图验证两套主题渲染
```

## 参考项目与致谢

青梧输入法站在这些开源项目的基础上，感谢它们的作者与社区：

| 项目 | 在青梧中的角色 |
|---|---|
| [知意输入法（Windows）](https://github.com/dd1000001000/zhiyi_ime) | 146 万条拼音词库、双拼 schema、组句/简拼/标点等产品行为参考 |
| [知意输入法 Linux 移植版](https://github.com/xinwf/zhiyi-ime-linux) | 本项目的直接上游与分支基础 |
| [Fcitx](https://github.com/fcitx/fcitx) / [Fcitx 5](https://github.com/fcitx/fcitx5) | 输入法框架、classic-ui 主题格式、testfrontend 端到端测试设施 |
| [青简输入法](https://github.com/qingjian-team/qingjian) | 5 套青简配色皮肤的移植来源；青梧专属主题的圆角卡片风格亦受其启发 |
| [rime-ice](https://github.com/iDvel/rime-ice) | 词库数据来源（GPL-3.0-only） |
| [nlohmann/json](https://github.com/nlohmann/json) | `src/core/config.cpp` 的 JSON 解析（MIT） |
| [Fcitx5 Material Color](https://github.com/hosxy/Fcitx5-Material-Color) | 青梧专属主题在留白、圆角与高亮层次上的设计参考（MIT，未直接复用资源） |
| [Catppuccin](https://github.com/catppuccin/catppuccin) / [Nord](https://github.com/nordtheme/nord) | 「青梧墨玉」等暗色主题的配色思路参考（MIT，未直接复用资源） |
| [Noto Sans CJK](https://github.com/notofonts/noto-cjk) | 生成皮肤/托盘图标时使用的字体（SIL OFL-1.1，仅构建期使用） |

## 许可证

本移植沿用上游的 **GPL-3.0-only**；词库数据来自 rime-ice（GPL-3.0-only），
完整声明见 `vendor/licenses/`、上游 `NOTICE` 与 `THIRD_PARTY_NOTICES.txt`。
Fcitx 4 / Fcitx 5 头文件与链接桩来自系统软件源，仅用于构建，不随 deb 分发。
皮肤部分取自 [qingjian](https://github.com/qingjian-team/qingjian)
（GPL-3.0-or-later，见 `scripts/generate_skin.py` 与
`scripts/generate_fcitx5_themes.py` 文件头及第三方声明）。
