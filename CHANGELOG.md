# 更新日志

这里按版本记录面向用户的发布摘要。`.github/workflows/build-deb.yml` 会提取与标签
版本对应的章节，作为 GitHub Release 的“更新内容”。打标签前请先在本文件补上该
版本的摘要；缺失时工作流会退化为按提交列表生成。

## [未发布]

### 变更

- **青梧专属图标**：应用图标与托盘不再用字徽标，改成一枚透明底的「凤羽」——
  青梧是凤凰栖息的梧桐，羽就是它的信物。象牙白羽片、青绿羽轴、深青描边，
  亮色与暗色面板上都立得住；提供 16–512px 全套 hicolor 尺寸，16–32px 单独
  加宽羽片、提高羽片饱和度，缩到托盘大小仍看得出是羽毛。托盘激活态是青翠
  羽毛，未激活态褪成青灰。`Icon=qingwu` 直接走图标主题，旧 `fcitx-qingwu`
  名称仍指向同一枚图标，升级不会破图。
- 桌宠只在青梧实际消费按键时响应；指针跟随坐标按窗口缩放换算，桌宠缩放到
  75% / 125% 后朝向依旧准确；按下 Shift 标点或小键盘数字时也能落到对应键帽。
- 桌宠渲染按输入节奏节流（输入后 1 秒 30fps，随后 20fps，空闲 10fps），
  驻留 CPU 从约 37% 降到约 15%。

## [0.1.2-beta] - 2026-12-15

v0.1.2-beta 是桌宠「梧小喵」首次随包发布的测试版：新增四套带原创图形的
青梧专属主题（总数 8 → 12 套），桌宠改为实时绘制，并把鼠标跟随的幅度
调得更明显。

### 新增

- **桌面桌宠「梧小喵」**（`qingwu-pet`）：登录后在桌面右下角显示一只小猫，
  只在青梧输入法里打字时反应——待机呼吸眨眼、眼睛和脑袋大幅跟着鼠标、每按一颗键就把
  对应的爪子落到那颗键帽上、上屏甩尾、长空闲趴下睡觉。支持拖动换位置、
  单击摸头、右键调大小（75% / 100% / 125%）、暂停动画或退出；托盘新增
  「桌宠」开关。窗口经 XWayland override-redirect 定位，透明、置顶，在
  GNOME Wayland 与 X11 会话下均可用；位置与大小保存在
  `~/.config/qingwu/pet.json`。
- 黑猫由 MIT 授权的 [KuroCat](https://github.com/chanke17/KuroCat) Cairo
  渲染器与 CatPhysics 实时绘制（未使用其按键监听或第三方皮肤，署名见
  `third_party/kurocat/NOTICE.txt` 与 `vendor/licenses/THIRD_PARTY_NOTICES.txt`）。
- 鼠标跟随幅度放大到 KuroCat 默认的 2.4 倍：指针移到屏幕边缘时，猫的
  眼睛、头部与身体会明显转向，而不是只轻轻瞟一眼。
- Fcitx 5 与 Fcitx 4 插件都新增桌宠事件通道：每个被处理的按键（含 X11 keysym）与每次上屏通过
  Unix 数据报发往 `$XDG_RUNTIME_DIR/qingwu/pet.sock`，桌宠未运行时只多一次
  失败即忽略的 `sendto`，不影响输入延迟。
- **青梧键猫**（`qingwu-keycat`）：奶油暖底、键帽顶栏、猫爪印与猫头 logo，
  向 BongoCat 的「猫在打字」概念致意；图形全部由 Pillow 原创绘制。
- **青梧星港**（`qingwu-starport`）：深蓝夜空、霓虹星点与城市天际线，
  暗色下首候选使用亮青色。
- **青梧苔原**（`qingwu-moss`）：苔绿暗色、琥珀强调与蕨叶，长时间阅读更柔和。
- **青梧樱雾**（`qingwu-sakura`）：浅粉晨雾、樱花花瓣与玫红强调。
- 四套主题同时提供 Fcitx 4 皮肤与 Fcitx 5 9-patch 主题；演示页主题墙、
  README / README.en 主题表与截图同步更新。
- 五套青简配色皮肤的图片（候选窗、菜单、翻页箭头、托盘图标）改由
  `scripts/generate_skin.py` 重绘，不再沿用上游知意/青简的 PNG；调色板与
  `fcitx_skin.conf` 模板仍按青简，署名保留在第三方声明中。
- 主题图形元素（键帽、猫爪、星点、天际线、蕨叶、花瓣）绘制在 800px 宽的
  背景源图顶边/底边；Fcitx 4 的 Resize 与 Fcitx 5 的 9-patch 只做横向缩放，
  图案不会像 200px 源图那样被拉成难以辨认的长条。图形主题的输入栏上下
  内边距同步增至 16px，文字不会压住顶栏与爪印。
- 新增 `scripts/install-local.sh`：一条命令完成本地构建、安装与 fcitx /
  托盘重启，包版本带 `+local.<日期>.<提交>` 后缀，方便日常使用中验证改动。

### 修复

- 在 conda 等缺少 `gi` 的 Python 环境下直接运行 `qingwu-tray` 会报
  `ModuleNotFoundError`；现在作为脚本启动时自动换用 `/usr/bin/python3`
  重新执行，终端里 `qingwu-tray --check` 与桌面自启动行为一致。

## [0.1.1] - 2026-12-15

0.1.1 是 v0.1.0 之后的第一个功能更新：修复简拼索引，新增自定义短语、配置与
词库备份、深浅色跟随系统，并补上 README 截图与英文版文档。

### 新增

- **自定义短语**：`qingwu-config --add-phrase zg 中国` 新增编码→文字映射，
  输入完整编码后短语排在候选第一位；同一编码可有多条（按文件顺序），
  支持 `{date}`、`{cn_date}`、`{time}`、`{datetime}`、`{year}`、`{month}`、
  `{day}`、`{weekday}` 模板，提交时展开。短语保存在
  `~/.config/qingwu/phrases.tsv`，`--list-phrases` / `--remove-phrase` /
  `--clear-phrases` 管理，托盘菜单也可直接打开文件；新增
  `enable_phrases` 开关（默认开启）。
- 托盘与 `qingwu-config` 新增「编辑自定义短语…」入口，保存后 Fcitx 5
  通过既有 inotify 监视自动热加载。
- **配置与词库导出导入**：`qingwu-config --export [文件]` 把配置、短语与
  用户词频打包成 JSON；`--import 文件 [--replace]` 默认合并、`--replace`
  整体替换，支持 `-` 走标准输入输出。词频先写入
  `~/.local/share/qingwu/user.import.tsv`，引擎下次启动时合并并立即持久化，
  避免运行中的实例退出时覆盖导入结果。托盘新增「备份与恢复」子菜单。
- **深浅色跟随系统**：托盘「皮肤 ▸ 深浅色跟随系统」开启后，通过 XDG portal
  的 `color-scheme`（无 portal 时退回 gsettings / GTK）读取桌面深浅色偏好，
  分别使用 `theme_light` / `theme_dark` 指定的皮肤，变化后 5 秒内自动换肤；
  手动点选皮肤会退出跟随。偏好无法判断时保持当前皮肤。
- README 增加输入候选窗、8 套主题与托盘热加载截图（WebP，由
  `scripts/capture-screenshots.sh` 定格演示页生成），并新增完整英文版
  `README.en.md`。

### 修复

- **简拼索引按汉字重新切分**：上游 `syllable_ids` 偶尔把 `gong` 拆成
  `g:o:n:g`，或把两个音节并成一个，导致 `办公室` 的简拼键是 `bongs`、
  `一年` 是 `yia`、`图案` 干脆没有键。构建脚本现按汉字数重新切分并校验，
  `bgs`、`zhrmghg`、`yxzrgs`、`yn` 等简拼直接命中。
- 音节表剔除 `f`/`g`/`i`/`l`/`r`/`u`/`v` 等单字母伪音节，拼音切分不再把
  `gong` 拆成单字母，简拼与组句的切分保持一致。

## [0.1.0] - 2026-12-13

青梧输入法（Qingwu IME）首个公开发布版本：面向 Linux 桌面的中文拼音输入法，
同时提供 Fcitx 4 与 Fcitx 5 原生插件，两者共用同一套引擎、词库与配置。

### 输入

- 146 万条拼音词库，支持全拼、首字母简拼、7 组模糊音与逐音节组句。
- 5 种双拼方案：小鹤、自然码、微软、搜狗、ABC。
- 编码内光标编辑：`←`/`→` 移动，`Home`/`End` 跳首尾，`Delete` 删除光标后字符。
- 大写锁定直接上屏大写英文（`Shift+Caps Lock` 为小写），已输入的拼音先上屏。
- 中文标点、全角、回车原样上屏、数字 / 空格 / 鼠标选词、翻页。
- 用户词频自学习，记录保存在 `~/.local/share/qingwu/user.tsv`。

### 候选窗与主题

- 横排 / 竖排候选窗，每页 1–10 个候选，均可配置。
- 8 套主题：青梧墨玉、青梧流光、青梧竹影 3 套青梧专属，以及 5 套青简配色皮肤；
  Fcitx 4 皮肤与 Fcitx 5 主题两种格式同时提供。

### 工具与安装

- `qingwu-config`：命令行配置，写入后自动通知运行中的框架热加载。
- `qingwu-tray`：AppIndicator 托盘，自动识别 Fcitx 4 / 5，菜单覆盖全部设置与换肤。
- 安装包覆盖 Ubuntu 20.04（Fcitx 4）与 22.04 / 24.04 / 26.04（Fcitx 5），由 CI 构建。

### 说明

- 公开发布前的 0.3.x 为内部开发版本，功能已全部包含在本版本中，记录见下方。
- 中英文切换机制、简拼候选排序与包体积等限制见 README「已知限制与故障排除」。

## 开发期记录（公开发布前）

以下 0.3.x 为公开发布前的内部开发版本，功能均已包含在 v0.1.0 中。

### [0.3.2] - 2026-12-12

### 新增

- **大写锁定直接输入英文**：中文模式下开启 Caps Lock，字母不再进入拼音组合，
  而是直接上屏对应的大写字母；`Shift+Caps Lock` 输出小写。已输入的拼音会先
  上屏，不会丢失。
- **3 套青梧专属主题**：`qingwu`（青梧墨玉，暗色渐变旗舰）、
  `qingwu-liuguang`（青梧流光）、`qingwu-zhuying`（青梧竹影），
  带渐变卡片与主题色顶边；与 5 套青简配色皮肤合计 8 套，fcitx4 / fcitx5
  两种格式同时提供，托盘菜单可直接切换。
- **编码内光标编辑**：`←` / `→` 移动拼音光标，`Home` / `End` 跳到首尾，
  `Delete` 删除光标后的字符，插入点处可继续输入。

### 修复

- `qingwu-tray` 皮肤菜单把 `qingwu` 系列排在最前，青梧专属主题无需翻找。

### 文档

- README 以青梧自身能力开篇，上游与参考项目统一收进文末「参考项目与致谢」。

### [0.3.1] - 2026-12-12

### 新增

- 候选窗支持**横排显示**：`qingwu-config --set layout horizontal`，
  托盘菜单亦可切换，配置热加载、无需重启。

### 修复

- 重新加载配置时，文件中缺省的键会恢复默认值，不再残留上一次的旧值。
- `qingwu-tray.desktop` 的 `Exec` 修正为安装后的绝对路径。

### [0.3.0] - 2026-12-10

青梧输入法（Qingwu IME）首个版本：在知意输入法 Linux 移植版 0.2.0 基础上继续开发。
这是一个破坏性更名的分支版本，安装包、插件、配置与数据目录均改用 `qingwu`，
可与已安装的 `zhiyi-ime` 并存，互不影响。

### 变更

- 项目更名为 **青梧输入法 / Qingwu IME**，仓库与安装包改为 `qingwu-ime`。
- Fcitx 4 插件改为 `fcitx-qingwu.so`，Fcitx 5 插件改为 `libqingwu.so`，
  addon / 输入法 ID 统一为 `qingwu`。
- 配置目录改为 `~/.config/qingwu`，数据目录改为 `/usr/share/qingwu`，
  用户词库改为 `~/.local/share/qingwu/user.tsv`。
- 命令改为 `qingwu-config`、`qingwu-tray`，托盘自启动项改为
  `/etc/xdg/autostart/qingwu-tray.desktop`。
- 皮肤与主题 id 统一改为 `qingwu-qingjian*`，托盘图标改为「青」字。
- 构建变量 `ZHIYI_*` 全部改为 `QINGWU_*`。
- 保留上游 GPL 版权声明与第三方声明；与 `zhiyi-ime` 可同时安装。

### [0.2.0] - 2026-11-27

上游知意输入法 Linux 移植版的首个正式版本（青梧在其基础上继续开发）。在 Fcitx 4 移植的基础上补齐 Fcitx 5 支持，
两个前端共用同一套引擎、词库与配置，并加入托盘设置、青简皮肤和横排候选窗。

### 新增

- **Fcitx 5 前端**：新增独立的 `InputMethodEngineV2` 适配层，按键流与 Fcitx 4
  完全一致；中英文切换遵循 fcitx5 的全局习惯（`AltTriggerKeys` /
  `Ctrl+Space`），配置变更通过 inotify 与 `ReloadAddonConfig` 即时生效。
- **双框架自动识别**：CMake 自动检测本机可用的 SDK，可以只编 Fcitx 4、只编
  Fcitx 5，或同时生成两套插件；.deb 的依赖随实际产物自动生成。
- **图形化托盘设置**：`qingwu-tray` 登录后自启动，仅在青梧激活时显示图标；
  菜单覆盖候选数、候选窗横竖排、双拼、模糊音、中文标点、皮肤与框架重启，
  改完立即热加载，无需重启输入法。
- **5 套青简皮肤**：绿、简白、深黑、橙、蓝，同时提供 Fcitx 4 classic-ui 皮肤
  与 Fcitx 5 classicui 主题。
- **候选窗横排布局**：可用 `qingwu-config --set layout horizontal` 或托盘菜单切换。
- **Debian 打包与自动发布**：免 root 的 SDK 获取、`ctest` 回归测试、
  `dpkg-deb` 打包，以及 GitHub Actions 自动构建、测试并发布 Release；
  同时产出 Ubuntu 20.04、22.04、24.04 与 26.04 四个安装包；20.04 使用
  Fcitx 4，22.04 及以上版本使用 Fcitx 5。

### 修复

- 修复 Fcitx 5 下 `qingwu-tray --setup` 并未真正禁用框架自带托盘的问题：
  覆盖文件现在会正确写入 `Enabled=False`，`--check` 可查看状态。
- 修复托盘菜单项被调用两次的问题：python-dbus 对 void 方法返回 `None`
  不再被误判为调用失败，中英切换、重启、重载配置均只执行一次。
- 修复 Fcitx 5 托盘图标与皮肤菜单不正确的问题。
- 修复 CI 缺少 X11 开发头文件，以及 Ubuntu 22.04 旧版 testfrontend 接口
  导致端到端测试崩溃的问题。
- 修复 Ubuntu 22.04 的 Fcitx 5.0.14 插件符号兼容和测试事件生命周期问题；
  Ubuntu 26.04 的 Fcitx 5.1.19 目标自动使用 C++20。

### 已知限制

- Fcitx 5 的中英文切换由框架全局状态控制，Fcitx 4 则由青梧自身处理轻按 Shift。
- 简拼索引来自上游词库字段，个别词条切分有误，简拼候选排在全拼候选之后。
- 安装包约 20 MB，主要来自二进制词典的压缩。
