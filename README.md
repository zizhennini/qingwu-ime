# 🧧 青梧输入法 · 青梧新岁

[简体中文](README.md) · [English](README.en.md)

[![青梧新岁 · 2027 新岁限定](docs/images/qingwu-newyear-banner.png)](https://zizhennini.github.io/qingwu-ime/)

**面向 Linux 桌面的中文拼音输入法** —— 191 万词库 · Fcitx 4 / Fcitx 5 双原生插件 · 13 套候选窗主题 · 编码内光标编辑 · 托盘即时调参。

[![platform](https://img.shields.io/badge/Linux-Fcitx%204%20%2F%205-2d6a4f?style=flat-square&logo=linux&logoColor=white)](#-双框架)
[![release](https://img.shields.io/github/v/release/zizhennini/qingwu-ime?include_prereleases&style=flat-square&logo=github&color=2dd4ee)](https://github.com/zizhennini/qingwu-ime/releases)
[![license](https://img.shields.io/github/license/zizhennini/qingwu-ime?style=flat-square&color=34d399)](LICENSE)
[![demo](https://img.shields.io/badge/demo-GitHub%20Pages-1677ff?style=flat-square&logo=githubpages&logoColor=white)](https://zizhennini.github.io/qingwu-ime/)
[![stars](https://img.shields.io/github/stars/zizhennini/qingwu-ime?style=flat-square&color=fbbf24)](https://github.com/zizhennini/qingwu-ime/stargazers)
[![青梧新岁](https://img.shields.io/badge/%E9%9D%92%E6%A2%A7%E6%96%B0%E5%B2%81-2027-b91c1c?style=flat-square&labelColor=7f1d1d)](docs/qingwu-ime-linux.html)
[![2027 限定](https://img.shields.io/badge/2027%20%E9%99%90%E5%AE%9A-%E9%9F%B3%E7%AC%A6%20%2B%20%E7%83%9F%E8%8A%B1-d4a458?style=flat-square&labelColor=7f1d1d)](docs/qingwu-ime-linux.html)

> 🏮 **青梧新岁 · 2027 限定**：朱漆正红渐变底、1px 金边与鎏金首候选；按键弹起音符，上屏绽放小烟花。<br>
> 在托盘「皮肤」里选择「青梧新岁」即可换装，特效在顶层「2027 新岁特效」中调节。

> 🎯 **项目名称**：青梧输入法（Qingwu IME，仓库 [`zizhennini/qingwu-ime`](https://github.com/zizhennini/qingwu-ime)） · 🏷️ **最新版本**：👉 [**v0.3.0**](https://github.com/zizhennini/qingwu-ime/releases/tag/v0.3.0) · 📦 **安装包**：GitHub Releases（Ubuntu 20.04–26.04 amd64；22.04 及以上另有 arm64） · 🖥️ **在线演示**：[zizhennini.github.io/qingwu-ime](https://zizhennini.github.io/qingwu-ime/)

- 🧩 **原生双框架**：同一套引擎，Fcitx 4 与 Fcitx 5 各一层薄适配，按键流、候选、配置与用户词库完全一致
- ⌨️ **大词库 + 真组句**：191 万条拼音词条，全拼 / 简拼 / 混拼 / 10 组模糊音 / 5 种双拼 / 按词频动态规划组句 / 部分选择 / 自定义短语 / `v` 快捷符号与日期 / 本地工具箱
- ✍️ **标点成对与快捷输入**：括号引号自动补全并停在中部，再按右半键直接跳过；全拼下 `v1`–`v9` 取符号 / 希腊字母 / 制表符 / Emoji，`vrq` / `vsj` / `vzt` 取日期时间，`vjs` 算数、`vrmb` 人民币大写、`vuni` 查 Unicode、`vuuid` 生成 UUID；`[` / `]` 可从候选词中取首字 / 末字
- 🎨 **候选窗自由定制**：横排或竖排、每页 1–10 个、13 套主题（含 8 套青梧专属），鼠标点选与翻页
- 🧠 **离线排序 v3**：整句提交按完整编码记入本地记忆，下次同编码以「记」候选置顶；517 条轻量通用 word bigram 搭配表辅助动态规划组句重排，并支持跨短数量短语桥接（`喝一杯咖啡` 也能命中 `喝 → 咖啡`）与低频单字同音救援（`愿你所愿皆成真`）；全拼、纯简拼与混拼整句共用组句评分，两者均可独立开关
- 🔤 **简繁输出可切换**：开启 `traditional` 后候选预览与上屏统一按随包附带的简转繁映射表转为繁体，词频学习仍按简体记录；映射数据随包附带，可离线使用
- ⚡ **改配置不用重启**：`qingwu-config`、托盘菜单、inotify 与 DBus 热加载，切皮肤也是即时生效

---

## ✨ 功能特点

### ⌨️ 输入体验

| 能力 | 说明 |
| --- | --- |
| **全拼 / 简拼** | 完整拼音、首字母简拼；未输完时给出前缀补全 |
| **混拼** | 同一编码里完整音节与首字母混输：`wsyige` → 「我是一个」、`wshi` → 「我是」、`wzenm` → 「我怎么」；支持简拼 / 混拼整句组句（`wmmtqgyba` → 「我们明天去公园吧」、`womenmtqgy` → 「我们明天去公园」、`bjdxjsjxy` → 「北京大学计算机学院」）；纯本地展开后查主词典，不新增词库数据，不改变原有精确词与前缀补全排序；可用 `enable_mixed` 关闭 |
| **双拼** | 内置小鹤、自然码、微软、搜狗、ABC 五种方案，随时切换 |
| **模糊音** | 10 组可选：`z/zh`、`c/ch`、`s/sh`、`n/l`、`f/h`、`an/ang`、`en/eng`、`in/ing`、`ian/iang`、`uan/uang`；按音节拆分声母 / 韵母并组合每个音节的全部变体，整韵母匹配不串位（`an/ang` 不会误改 `jiang`、`guang`），未输完的尾音节只套声母规则 |
| **按词频动态规划组句** | 一次输入整句拼音，在全部可达音节边界上按词频动态规划切分（`mingtiandeshijie → 明天的世界`），并用完整编码词组、句末语气词（`吧` / `吗`）与轻量 word bigram 搭配小加成（支持跨短数量短语桥接）消除歧义；全拼、纯简拼（`wmmtqgyba → 我们明天去公园吧`）与混拼（`womenmtqgy → 我们明天去公园`、`womenyiqiqugy → 我们一起去公园`）共用同一套组句评分；零频补充词只保留整词精确检索，不参与句内拼接，因此不会以最长前缀劫持整句（如 `明天的事` + `接`）。也可先选单字继续输入 |
| **离线上下文重排** | 组句动态规划读取随包附带的轻量通用词搭配表 `qingwu-bigrams.tsv`（`前词<TAB>后词<TAB>权重`，随包 517 条），对相邻词转移加 `1.2 × log10(1+权重)` 小加成，并可在「一杯 / 一碗 / 一本书」等完整短数量短语两侧桥接（`喝一杯咖啡` 命中 `喝 → 咖啡`，`woxiangheyibeikafei` 组句名次从第 6 升至第 1），还能用搭配把排在常规词频前 4 之外的低频单字同音救回（`所愿 → 皆 → 成真`，`yuannisuoyuanjiechengzhen → 愿你所愿皆成真`）；不参与精确匹配、前缀补全与简拼索引排序，但会辅助全拼、纯简拼与混拼的整句组句（`wmdgsh → 我们的故事会`、`zhrmghgcl → 中华人民共和国成立`），未收录词对不扣分，表缺失或损坏时自动退回纯词频模型；可用 `enable_bigram` 关闭 |
| **整句记忆** | 完整输入整句并上屏后，按输入编码记住该结果（`~/.local/share/qingwu/memory.tsv`，`编码<TAB>文字<TAB>次数`）；下次同编码以「记」候选置顶，优先于普通精确词但低于自定义短语。最多每编码 5 条、全局 5000 个编码，超出时按使用次数淘汰；仅记录完整输入的组句结果，不记录快捷工具、日期、自定义短语或部分选词；繁体模式下仍保存简体原文并在预览 / 上屏转换；可用 `enable_memory` 关闭 |
| **自定义短语** | 编码直出长文本，支持 `{date}` / `{time}` / `{weekday}` 等模板，选词时展开；托盘或 `qingwu-config` 均可管理 |
| **快捷符号 / 日期** | 全拼模式下以 `v` 开头：`v1`–`v9` 分类符号（中文标点、括号、数学、箭头图形、序号单位、常用标记、希腊字母、制表符 / 方块、Emoji），`vrq` 日期、`vsj` 时间、`vrqsj` 日期时间、`vxq` 星期、`vzt` 昨天、`vjt` 今天、`vmt` 明天、`vht` 后天、`vqt` 前天；仅内置快捷码前缀触发，其他 `v` 开头编码仍可作自定义短语（`vjs` / `vcalc`、`vrmb`、`vuni`、`vuuid` 也归快捷模式）；选择不计入词频自学习，双拼方案下停用 |
| **本地工具箱** | 全拼模式下沿用 `v` 快捷码，候选窗实时显示结果，按空格上屏、计算器中按 `=` 立即上屏（UUID 候选也可按数字选择），不计入词频，双拼下停用。`vjs`（或 `vcalc`）+ 算式：`vjs12+3*4` → `24`、`vcalc(1+2)^3` → `27`，支持 `+ - * / ^ % ( )`、小数与括号（`^` 右结合、`%` 为后缀百分比，除零或格式错误时不显示候选，计算器内 `-` / `=` 作为运算符而不翻页）；`vrmb` + 金额：`vrmb1234.56` → `壹仟贰佰叁拾肆元伍角陆分`（最多 12 位整数、2 位小数）；`vuni` + 十六进制码位：`vuni4e2d` → `中`、`vuni0x1f600` / `vuniu+1f600` → `😀`（拒绝代理区、控制字符与超范围码位）；`vuuid` 生成随机 UUID v4 |
| **以词定字** | 输入拼音出现多字中文候选后，按 `[` 取自当前页首选词的第一个汉字、按 `]` 取最后一个汉字（如 `nihao[` → `你`、`nihao]` → `好`、`zhongguo]` → `国`）；单字候选时 `[` / `]` 仍按成对标点 / 普通标点处理；繁体模式下先按词组转换为繁体再取字（`toufa]` → `髮`） |
| **编码内编辑** | `←` / `→` 移动光标，`Home` / `End` 跳到首尾，`Delete` 删除光标后字符 |
| **快捷键** | 常用应用快捷键不被输入法拦截：空闲或组字时 `Ctrl+C` / `Ctrl+V` / `Ctrl+X` / `Ctrl+A` / `Ctrl+S` / `Ctrl+F` 等均交给应用；组字时青梧自有快捷键：`Ctrl+Z` 逐步撤销拼音编辑，`Ctrl+Y` / `Ctrl+Shift+Z` 重做，`Ctrl+,` / `Ctrl+.` 上一页 / 下一页，`Ctrl+Backspace` 清空未上屏拼音。框架级 `Ctrl+Space` 激活 / 停用、`Ctrl+Shift` 切换输入法、`Shift` 切换中英文由 Fcitx 管理 |
| **大写锁定** | 中文模式下 Caps Lock 直接输出大写英文，`Shift+Caps Lock` 输出小写，已输入的拼音先上屏 |
| **标点与全角** | 中文标点、全角字符可独立开关；`nihao，` 会把拼音原样上屏再跟标点 |
| **标点成对** | 默认开启 `paired_punctuation`：输入 `(`、`[`、`{`、`<` 或引号时插入成对中文标点并把光标停在中部；再按匹配的右半键或引号直接右移跳过，不重复输入，可用配置关闭 |
| **中英切换** | Fcitx 4 由引擎内置英文子模式处理；Fcitx 5 遵循框架全局的 `Shift` / `Ctrl+Space` |
| **词频自学习** | 选词后自动调整词频，记录保存在 XDG 数据目录，卸载不丢 |
| **繁体中文输出** | 可选开关 `traditional`（默认关闭）：候选预览与上屏统一转换为繁体，词组优先（如 `头发→頭髮`、`发展→發展`、`软件→軟件`、`周日→週日`），英文、标点与 Emoji 原样保留；候选排序、去重与词频学习仍使用简体，切换开关即时生效。转换使用随包附带的简转繁字符 / 词组映射表 |

### 🎨 候选窗

- **横排 / 竖排**：`qingwu-config --set layout horizontal`，或托盘菜单一键切换
- **每页 1–10 个候选**：数字键、空格、鼠标点击都能选词；数字键只选择当前页实际显示的候选，越界数字会被忽略并保留正在输入的拼音；`-` / `=`、`PageUp` / `PageDown` 翻页
- **回车原样上屏**：回车提交当前原始编码，适合输入生僻拼音或英文
- **高亮与配色**：首候选、用户词、编码各自有独立颜色；13 套主题覆盖明暗场景

### 🖥️ 托盘与配置

- 登录后自动运行 `qingwu-tray`，**仅在青梧激活时**显示青羽图标（激活时青翠、失焦时青灰）
- 快速托盘菜单：默认使用还原自旧版的嵌套子菜单，直接切换输入法、候选词个数、横竖排、双拼、模糊音、输入选项、备份与恢复、皮肤与 2027 特效；主菜单保持紧凑，避免超出 GNOME Shell 的菜单高度上限导致子菜单显示不全。在 RK3588 开发板或工作区高度不足 720px 时自动切换为全平铺菜单（功能开关直接勾选、候选窗布局单击切换，仅候选数 / 双拼 / 模糊音 / 皮肤 / 2027 特效 / 词库与备份使用即时生效的单选 / 复选 / 操作对话框；短语与备份操作收进「词库与备份…」，整份菜单在 1920×1080 工作区内完整可见）；`QINGWU_TRAY_MENU=flat|nested` 可手动覆盖
- Fcitx 5 下自动禁用自带 `notificationitem` 并隐藏 classic-ui 的 XEmbed 回退托盘窗，系统托盘只保留一个青梧「凤羽」图标，不会与 Fcitx 自带托盘重复
- 皮肤子菜单 / 对话框提供「默认」+ 13 套青梧皮肤（共 14 项）与「深浅色跟随系统」，可为浅色 / 深色分别指定皮肤；顶层另有「2027 新岁特效」子菜单（全平铺回退模式下在「皮肤…」对话框）；手动点选皮肤会取消跟随
- 对话框自动限制在鼠标所在显示器的工作区内，小屏下正文滚动、底部按钮始终可见
- 自动识别当前框架（Fcitx 4 / Fcitx 5），写配置后立即热加载，不需要 `fcitx -r`

### 🐱 桌面桌宠

- 登录后 `qingwu-pet` 在桌面右下角显示桌宠，**只在青梧输入法里打字时反应**：待机呼吸眨眼、眼睛和脑袋跟着鼠标大幅转动（2.4 倍跟随）、每颗键都由对应爪尖敲在键帽上、上屏甩尾、长空闲趴下睡觉
- **两套形象自动切换**：默认是经典黑猫「梧小喵」；当前输入法皮肤为 `qingwu-2027`「青梧新岁」时，自动换成新小猫「梧小咪·青梧新岁」——朱红帽盖配奶白口鼻与大围脖（胸前整片奶白，头和身体自然连成一只圆润小猫）、左耳朱红、右耳与尾尖鎏金、金色额纹与金色尾环、青玉色眼睛、暖色细描边，搭配红色描边 / Enter / Esc 键帽的朱红键盘与红色鼠标；切回其它皮肤恢复「梧小喵」。`QINGWU_PET_THEME=default|newyear` 可临时强制，`qingwu-pet --check` 报告 `theme=` / `skin=` / `pet_skin=`。托盘菜单与桌宠右键菜单的「桌宠形象」子菜单（全平铺托盘菜单下为「桌宠形象…」对话框）还可从 16 套开源小猫皮肤（芝麻酥、齐司礼、糯米团、pink小咪、白手套小黑猫等，来自 KuroCat 皮肤工坊社区，见文末致谢）、独立渲染的「鲸鱼娘·大肥鱼」以及「纯鲸鱼娘（无键盘）」中的 4 种社区二创画风（经典女仆 / 连帽卫衣抱枕 / 像素动画 / 手绘水彩）与 Mimi 10 套换装中任选；手动选择会保存到 `pet.json` 的 `skin` 键、经 `pet.sock` 实时切换正在运行的桌宠并暂停自动切换，选「自动（随输入法皮肤）」恢复随 `qingwu-2027` 自动换装；鲸鱼娘与纯鲸鱼娘仅手动启用，不影响黑猫 / 梧小咪的自动切换，也可用 `qingwu-pet --set-skin <auto|black|mimi|whale|whale-classic|whale-pillow|whale-pixel|whale-watercolor|mimi-knit-home|mimi-school-uniform|mimi-winter-scarf|mimi-rain-coat|mimi-pajama|mimi-summer-dress|mimi-festive-red|mimi-sporty|mimi-maid-blue|mimi-star-night|id>`（`dafeiyu` 为 `whale` 别名；纯鲸鱼娘另支持中文与英文别名，如 `canghai` / `pillow` / `pixel` / `watercolor` / `针织` / `制服` / `围巾` / `雨衣` / `睡衣` / `连衣裙` / `红裙` / `运动服` / `蓝女仆` / `披风`）切换
- **鲸鱼娘·大肥鱼**：独立渲染分支（不进入 `.kurocat` 小猫系统），4 张 MIT 精灵（待机 / 眨眼 / 害羞 / 开心，`data/pet/whale/`）配合程序绘制的女仆袖套、圆手与蓝色鲸尾，并复用红金键盘与鼠标；眼睛跟随鼠标、打字时圆手落在键帽上、右键由鲸尾拍击并溅起水波与水花、连续快速打字泛起腮红并进入开心表情、上屏开心、点击 / 摸头害羞（连续摸头变开心）、空闲随机眨眼；只在青梧输入时响应，绝不监听全局键盘
- **纯鲸鱼娘（无键盘）**：14 款不画键盘 / 鼠标的纯鲸鱼娘桌宠，全部为宽松许可的社区二创素材，按画风分为两组：
  - **二创画风（4 种不同画风）**：经典女仆「鲸鱼娘·沧海（经典女仆）」（`whale-classic`，复用 `data/pet/whale/` 的 MIT 精灵并程序绘制女仆袖、鲸尾、Live2D 视线与腮红）、连帽卫衣抱枕「鲸鱼娘·抱枕（连帽卫衣）」（`whale-pillow`，Er1c0v0 `dsh-whale-pet` CC BY 4.0，待机 / 眨眼 / 犯困 / 睡觉 / 惊醒 / 挥手 6 种姿态）、像素动画「鲸鱼娘·像素（像素动画）」（`whale-pixel`，lhh010 BSD-3-Clause，69×66 像素帧 4× 最近邻放大，含待机 / 张望 / 喷水 / 思考 / 睡觉 / 醒来 / 挠痒 / 爱心 / 竖拇指，已排除含键盘的 `05-typing`）、手绘捧杯「鲸鱼娘·水彩（手绘捧杯）」（`whale-watercolor`，Gjs9178U BSD-3-Clause、OleapCrow 画师标记，只收录 `deepsea.png` 原画而不做换色）。
  - **Mimi 换装（10 套）**：`mekos2772/dsh-plugin-mimi`（MIT，© 2026 milkuovo）的 10 套不同服装——居家针织、学院制服、冬日围巾、雨天雨衣、晚安睡衣、夏日连衣裙、节日红裙、运动休闲、深海女仆、星夜披风；每套含 61 帧待机循环与 12 帧挥手 / 害羞动作。
  - 共享一套状态机：呼吸、轻弹、歪头、随机眨眼、按键弹跳、点击 / 摸头害羞（连续摸头变开心）、上屏开心冒爱心与星光、连续快速打字按与鲸鱼娘相同的 2.8 秒窗口累积热度并泛起腮红 / 进入开心表情、约 24 秒无输入打盹并飘出 Z；只在青梧输入时响应，绝不监听全局键盘。托盘 / 右键「桌宠形象」的「纯鲸鱼娘（无键盘）」子菜单（4 种画风 + 「Mimi 换装（10 套）」子菜单）与 `qingwu-pet --set-skin` 均可即时切换。全部来源链接、提交哈希、许可与修改说明见 `data/pet/pure/NOTICE.txt` 及各目录许可证文件。
- 小猫基于 KuroCat 开源渲染器与正式 `.kurocat` / `.kurokb` 皮肤格式绘制（`data/pet/qingwu-mimi.kurocat` / `.kurokb`，在 KuroCat 官方 MIT 示例「曲线分区 · 胖橘白」（`skins/samples/curve-regions-demo.kurocat`）基础上重新配色并调整为红金新岁造型，使用 U 形曲线分区、描边与圆润体型参数，不靠手绘替代模型，也没有帽子）；窗口、拖动、菜单与输入联动均为青梧自有实现；完整署名与许可见文末「参考项目与致谢」
- 渲染器按输出尺寸缓存键帽静态图形，鼠标查询与透明点击区按需刷新，减少驻留 CPU 与逐帧绘制开销
- 按住拖动换位置，单击摸头；右键菜单可调大小（75% / 100% / 125%）、暂停动画、退出
- 托盘「桌宠」勾选项随时显示或隐藏，托盘 / 右键「桌宠形象」实时切换形象；位置、大小与形象选择保存在 `~/.config/qingwu/pet.json`
- GNOME Wayland 下经 XWayland 定位（与候选窗同一机制），分数缩放时可能略模糊；鼠标跟随通过随包附带的 GNOME Shell 扩展「青梧指针桥」读取全局指针，`qingwu-pet` 首次运行会自动安装并启用，注销重新登录一次后生效（可在「扩展」中停用），扩展不可用时回退到 X11 查询；X11 会话完全原生

<p align="center">
  <img src="docs/images/qingwu-pet.png" width="240" alt="青梧新岁桌宠梧小咪" />
  <img src="docs/images/qingwu-pet-whale.png" width="240" alt="开源桌宠鲸鱼娘大肥鱼" />
</p>
<p align="center">
  <img src="docs/images/qingwu-pet-pure-classic.png" width="150" alt="纯鲸鱼娘·经典女仆" />
  <img src="docs/images/qingwu-pet-pure-pillow.png" width="150" alt="纯鲸鱼娘·连帽卫衣抱枕" />
  <img src="docs/images/qingwu-pet-pure-pixel.png" width="150" alt="纯鲸鱼娘·像素动画" />
  <img src="docs/images/qingwu-pet-pure-watercolor.png" width="150" alt="纯鲸鱼娘·手绘水彩" />
  <img src="docs/images/qingwu-pet-pure-mimi.png" width="150" alt="纯鲸鱼娘·Mimi 换装" />
</p>
<p align="center">
  <img src="docs/images/qingwu-pet-pure-whale-sheet.png" width="900" alt="纯鲸鱼娘 14 款造型总览：4 种二创画风与 10 套 Mimi 换装" />
</p>

---

## 🖼️ 效果演示

[在线查看输入法效果](https://zizhennini.github.io/qingwu-ime/) · [演示页面源码](docs/qingwu-ime-linux.html)

演示页是独立的静态 HTML（打字动画 + 候选窗 + 桌面桌宠 + 主题轮播 + 托盘菜单），已同步换上「青梧新岁」朱漆红金主题、音符 / 烟花与金边印章装饰，在「青梧新岁」皮肤下让红金小猫「梧小咪」跟着敲键盘，并在场景中轮播「鲸鱼娘·大肥鱼」「糯米团」「pink小咪」与纯鲸鱼娘 14 款造型（4 种二创画风 + Mimi 换装）等开源 / 原创形象及托盘「桌宠形象」菜单，无需构建；推送到 `main` 时 GitHub Actions 会自动把 `docs/` 发布到 GitHub Pages。

### ⌨️ 输入与候选窗

[![全拼输入、简拼、候选窗与梧小咪桌宠](docs/images/input.webp)](https://zizhennini.github.io/qingwu-ime/)

> 截图由 `bash scripts/capture-screenshots.sh` 定格演示页生成；实际候选窗由 Fcitx 的 classic-ui 绘制，字体与缩放会随桌面环境略有差异。

---

## 🧧 青梧新岁 · 2027 限定

> 🏮 **朱漆正红，鎏金高亮；一键换装，输入有年味。**

| 新岁亮点 | 说明 |
| --- | --- |
| 🎨 **限定皮肤** | `qingwu-2027`「青梧新岁」：朱漆正红渐变底、1px 金边与鎏金首候选，Fcitx 4 / Fcitx 5 双格式 |
| 🎆 **按键特效** | 按键在光标旁弹起音符，上屏触发小烟花；可选「关闭 / 音符 / 烟花 / 音符 + 烟花」，默认音符 + 烟花 |
| 🏮 **一键启用** | 托盘「皮肤」→「青梧新岁」即可换装；特效在顶层「2027 新岁特效」子菜单中调节，也可用 `qingwu-config --set theme_effect both` |

[![青梧新岁：按键音符与上屏烟花](docs/images/qingwu-2027-fx.gif)](https://zizhennini.github.io/qingwu-ime/)

---

## 🎨 主题一览（13 套）

13 套皮肤同时提供 Fcitx 4 与 Fcitx 5 两种格式。5 套为经典移植配色（全部图片与布局由青梧脚本重绘），8 套为青梧专属设计（含 2027 新岁限定）。全部主题统一为干净的圆角玻璃面板：烘焙投影、1px 主题色描边、顶部微高光，首候选是实色胶囊高亮。背景不再放任何会被 9-patch 拉伸的装饰纹样，四套概念主题与 2027 新岁限定只靠配色、描边与高亮区分（键猫额外保留一枚 22px 原创猫头 logo）。

[![13 套候选窗主题与横竖排](docs/images/themes.webp)](https://zizhennini.github.io/qingwu-ime/)

| 主题 id | 外观 | 来源 |
| --- | --- | --- |
| `qingwu` | **青梧墨玉**：墨青渐变底、玉色首候选（推荐暗色） | 青梧专属 |
| `qingwu-liuguang` | **青梧流光**：淡青到淡蓝渐变、青绿强调 | 青梧专属 |
| `qingwu-zhuying` | **青梧竹影**：暖白到浅竹绿渐变、竹青强调 | 青梧专属 |
| `qingwu-keycat` | **青梧键猫**：奶油橙暖调、实色高亮与猫头 logo | 青梧专属 |
| `qingwu-starport` | **青梧星港**：深蓝夜空、霓虹高亮 | 青梧专属 |
| `qingwu-moss` | **青梧苔原**：苔绿暗色、琥珀高亮 | 青梧专属 |
| `qingwu-sakura` | **青梧樱雾**：浅粉晨雾、玫红高亮 | 青梧专属 |
| `qingwu-2027` | **青梧新岁**：2027 新岁限定，朱漆正红渐变、金边与鎏金高亮，配按键音符 / 上屏烟花特效 | 青梧专属 |
| `qingwu-qingjian` | 青梧青简绿：淡绿底、深绿字 | 经典配色 · 青梧绘制 |
| `qingwu-qingjian-light` | 青梧简白：白底黑字 | 经典配色 · 青梧绘制 |
| `qingwu-qingjian-dark` | 青梧深黑：黑底白字 | 经典配色 · 青梧绘制 |
| `qingwu-qingjian-orange` | 青梧青简橙：暖橙底、深棕字 | 经典配色 · 青梧绘制 |
| `qingwu-qingjian-blue` | 青梧青简蓝：晴蓝底、深蓝字 | 经典配色 · 青梧绘制 |

- **Fcitx 5**：托盘「皮肤：…」打开「皮肤与主题」对话框直接切换（含「默认」与 13 套青梧皮肤共 14 项，系统里安装的其它 Fcitx 主题也会列出；选用后写 `Theme=` 并补发 `ReloadAddonConfig("classicui")` 即时换肤），或写 `~/.config/fcitx5/conf/classicui.conf` 的 `Theme=qingwu` 后重启 fcitx5
- **Fcitx 4**：`fcitx-config-gtk3` 的「外观 → 皮肤」里选择，或写 `~/.config/fcitx/config` 的 `[Appearance] SkinName=qingwu`，改完 `fcitx -r` 生效；也可在托盘的「皮肤与主题」对话框切换
- **深浅色跟随系统**：托盘「皮肤与主题」对话框勾选「深浅色跟随系统」后，分别指定「浅色时使用 / 深色时使用」的皮肤（默认 `qingwu-zhuying` / `qingwu`）。托盘每 5 秒按 XDG portal 的 `org.freedesktop.appearance/color-scheme` → GNOME `color-scheme` → GTK / XFCE 当前主题名与 `prefer-dark` → GNOME `gtk-theme` 的顺序判断桌面偏好（GNOME 的 `default` 不当成浅色），切换系统深浅色时即时换肤；偏好无法判断时保持当前皮肤。手动点选其它皮肤会退出跟随。跟随只在 `qingwu-tray` 运行时生效，对应配置键为 `theme_follow_system`、`theme_light`、`theme_dark`。
- **`qingwu-2027` 按键特效**：仅当生效皮肤为 `qingwu-2027` 且 `qingwu-tray` 运行时，按键在光标附近弹起鎏金 / 朱红 / 云青 / 琥珀音符，上屏触发小烟花；特效由托盘按需启动的独立 XWayland 子进程绘制成透明、点击穿透、不抢焦点且可精确定位的弹出层（不会与 Wayland 托盘窗口抢后端，X11 下宽度为 0 的插入光标矩形也按真实光标定位），空闲自动隐藏并停止重绘。可在托盘顶层「2027 新岁特效」子菜单（全平铺回退模式下在「皮肤…」对话框）选择「关闭 / 音符 / 烟花 / 音符 + 烟花」，或执行 `qingwu-config --set theme_effect notes|fireworks|both|off`（默认 `both`）。

Fcitx 5 主题由 `scripts/generate_fcitx5_themes.py` 从 Fcitx 4 皮肤转换生成后提交在 `data/fcitx5-themes/`：背景图复用皮肤的 `input.png` 做 9-patch，9-patch 固定角与 `ContentMargin` 由 `[SkinInfo]` 的 `ShadowPad` / `PanelRadius` 推导；首候选胶囊复用新增的 `highlight.png`，`HighlightColor` 取主题强调色，`HighlightCandidateColor` 按胶囊对比度自动选择可读字色，`HighlightBackgroundColor` 置为全透明以免拼音音节出现色块；翻页箭头不设 `ClickMargin`，保留完整点击区。皮肤 id 统一带 `qingwu` 前缀，与系统里其它输入法的主题并存，互不覆盖。五套经典配色皮肤沿用移植模板的调色板与 `fcitx_skin.conf` 结构，全部图片由脚本重绘；来源与许可见文末「参考项目与致谢」。只想重建青梧专属的八套皮肤时可执行：

```bash
python3 scripts/generate_skin.py qingwu qingwu-liuguang qingwu-zhuying \
    qingwu-keycat qingwu-starport qingwu-moss qingwu-sakura qingwu-2027
```

---

## 🚀 快速开始

### 安装

从 [Releases](https://github.com/zizhennini/qingwu-ime/releases) 下载对应发行版与架构的 `.deb`：Ubuntu 20.04 仅提供 amd64（Fcitx 4 版）；Ubuntu 22.04 / 24.04 / 26.04 同时提供 amd64 与 arm64（Fcitx 5 版）：

```bash
# 文件名带发行版与架构前缀，按实际下载的包替换
sudo apt install ./deb-ubuntu-24.04_qingwu-ime_0.3.0_amd64.deb        # amd64，自动补齐依赖
sudo apt install ./deb-ubuntu-22.04-arm64_qingwu-ime_0.3.0_arm64.deb  # arm64（如 RK3588 开发板）
fcitx5 -r                                                             # Fcitx 4 机器改用 fcitx -r
```

> 💡 若系统默认框架不是 Fcitx，先执行 `im-config -n fcitx` 并重新登录。托盘自启动项也要**重新登录**后生效；当前会话可先手动运行 `qingwu-tray &`。

### 首次使用

1. 按 `Ctrl+Space` 激活输入法
2. 按 `Ctrl+Shift` 切换到「青梧输入法」
3. 输入 `nihao`，空格或数字选词；`Shift` 切换中英文

### 安装内容

| 路径 | 内容 |
| --- | --- |
| `/usr/lib/<triplet>/fcitx/fcitx-qingwu.so` | Fcitx 4 输入法插件 |
| `/usr/lib/<triplet>/fcitx5/libqingwu.so` | Fcitx 5 输入法插件 |
| `/usr/share/fcitx/addon/fcitx-qingwu.conf` | Fcitx 4 插件描述 |
| `/usr/share/fcitx/inputmethod/qingwu.conf` | Fcitx 4 输入法注册 |
| `/usr/share/fcitx5/addon/qingwu.conf` | Fcitx 5 插件描述（OnDemand） |
| `/usr/share/fcitx5/inputmethod/qingwu.conf` | Fcitx 5 输入法注册（Label=青） |
| `/usr/share/fcitx5/themes/qingwu*` | Fcitx 5 classic-ui 主题 ×13 |
| `/usr/share/fcitx/skin/qingwu*/` | Fcitx 4 经典皮肤 ×13 |
| `/usr/share/qingwu/data/` | 词典、音节表、双拼方案、出厂配置 |
| `/usr/bin/qingwu-config` / `qingwu-tray` | 配置与托盘工具 |

用户数据遵循 XDG：配置在 `~/.config/qingwu/config.json`（两框架共用），学习记录在 `~/.local/share/qingwu/user.tsv`。卸载 deb 不会删除用户数据。

---

## 🧩 双框架

同一个源码树、同一个引擎（`src/core/`），为两个框架各提供一层薄适配：

| 前端 | 源码 | 产物 | 安装位置 |
| --- | --- | --- | --- |
| Fcitx 4 | `src/fcitx/qingwu_addon.cpp` | `fcitx-qingwu.so` | `/usr/lib/<triplet>/fcitx/` |
| Fcitx 5 | `src/fcitx5/qingwu_addon.cpp` | `libqingwu.so` | `/usr/lib/<triplet>/fcitx5/` |

```text
按键 (Fcitx KeySym)
   │  src/fcitx/qingwu_addon.cpp     —— Fcitx 4 适配层
   │  src/fcitx5/qingwu_addon.cpp    —— Fcitx 5 适配层（keyEvent → 引擎 → commit/preedit）
   ▼
src/core/engine.cpp     —— 会话状态、候选生成、组句、自学习、标点
   ├── dictionary.cpp   —— mmap 只读索引（全拼 / 首字母两套）
   ├── pinyin.cpp       —— 音节切分、模糊音变体、双拼转换
   ├── traditional.cpp  —— 简转繁映射（可选繁体输出）
   ├── bigram.cpp       —— 离线 word bigram 常用搭配解析与评分
   ├── toolbox.cpp      —— 本地工具箱（算式 / 人民币大写 / Unicode / UUID）
   └── config.cpp       —— XDG 配置（JSON）
   ▲
data/                   —— 构建期从基础词库生成的二进制词典 + 轻量 bigram 搭配表
```

构建时自动检测主机可用的框架 SDK（`QINGWU_ENABLE_FCITX4` / `QINGWU_ENABLE_FCITX5`，默认 `AUTO`）：Fcitx 5 机器只编 Fcitx 5 插件，Fcitx 4 机器只编 Fcitx 4 插件；两者都装了就都编，deb 的 `Depends` 按实际产物自动生成 `fcitx-bin | fcitx5` 二选一。CI 用 `QINGWU_FRONTEND` 覆盖自动检测，确保每个发行版只生成目标框架的插件。

`src/core/` 不依赖 Fcitx、X11、GLib，`tools/query.cpp`（`qingwu-query`）可以脱离图形环境完整回放按键序列，核心逻辑因此能用 `ctest` 做回归测试。

> 🕰️ **为什么最初是 Fcitx 4**：目标机器（Ubuntu 20.04）默认运行 `fcitx 4.2.9.7`，源里的 fcitx5 还是 2020 年的早期快照；先做 Fcitx 4 可以「装完 `fcitx -r` 就能用」。引擎与框架完全解耦后，Fcitx 5 适配层补齐，同一份代码在两种框架上都能用。

---

## ⚙️ 配置

```bash
qingwu-config --show
qingwu-config --set page_size 9
qingwu-config --set fuzzy 5             # 位掩码 0–1023: z_zh=1 c_ch=2 s_sh=4 ... f_h=128 ian_iang=256 uan_uang=512
qingwu-config --set shuangpin xiaohe    # 空字符串 = 全拼
qingwu-config --set layout horizontal   # 候选横排显示（默认 vertical 竖排）
qingwu-config --set theme_follow_system 1
qingwu-config --set theme_light qingwu-zhuying
qingwu-config --set theme_dark qingwu
qingwu-config --set theme_effect both        # qingwu-2027 特效：off / notes / fireworks / both
qingwu-config --set chinese_punctuation 1
qingwu-config --set paired_punctuation 1  # 标点成对自动补全（默认 1）
qingwu-config --set enable_memory 1     # 整句记忆（默认 1）
qingwu-config --set enable_bigram 1     # 离线 word bigram 组句重排（默认 1）
qingwu-config --set enable_mixed 0      # 关闭混拼（默认 1）
qingwu-config --set traditional 1       # 繁体中文输出（默认 0，候选预览与上屏转繁体）
qingwu-config --add-phrase zg 中国
qingwu-config --add-phrase rq "今天是{date}"
qingwu-config --list-phrases
```

| 键 | 取值 | 默认 | 说明 |
| --- | --- | --- | --- |
| `page_size` | 1–10 | `9` | 每页候选数 |
| `layout` | `vertical` / `horizontal` | `vertical` | 候选窗横排或竖排 |
| `fuzzy` | 位掩码 0–1023 | `0` | 10 组模糊音任意组合 |
| `shuangpin` | 空 / `xiaohe` / `ziranma` / `microsoft` / `sogou` / `abc` | 空 | 空字符串表示全拼 |
| `chinese_punctuation` | 0 / 1 | `1` | 中文标点 |
| `full_shape` | 0 / 1 | `0` | 全角字符 |
| `enable_initials` | 0 / 1 | `1` | 首字母简拼 |
| `enable_mixed` | 0 / 1 | `1` | 混拼：完整音节与首字母混合输入（`wsyige` → 我是一个） |
| `enable_sentence` | 0 / 1 | `1` | 逐音节组句 |
| `enable_phrases` | 0 / 1 | `1` | 自定义短语 |
| `enable_memory` | 0 / 1 | `1` | 本地整句记忆：记住完整输入的组句结果，下次同编码优先 |
| `enable_bigram` | 0 / 1 | `1` | 离线 word bigram 上下文重排：轻量通用搭配表辅助组句，缺失表时自动回退 |
| `paired_punctuation` | 0 / 1 | `1` | 中文标点成对自动补全（括号 / 引号） |
| `traditional` | 0 / 1 | `0` | 繁体中文输出：候选预览与上屏按随包简转繁映射转换，词频仍按简体记录 |
| `default_english` | 0 / 1 | `0` | 仅 Fcitx 4 生效 |
| `theme_follow_system` | 0 / 1 | `0` | 深浅色跟随系统（托盘执行） |
| `theme_light` | 皮肤 id | `qingwu-zhuying` | 系统浅色时使用的皮肤 |
| `theme_dark` | 皮肤 id | `qingwu` | 系统深色时使用的皮肤 |
| `theme_effect` | `off` / `notes` / `fireworks` / `both` | `both` | `qingwu-2027` 按键特效：关闭 / 按键音符 / 按键烟花 / 按键音符 + 上屏烟花 |

配置文件只由 `qingwu-config` 或手工编辑修改，引擎不会回写（框架退出时只保存用户词频 `user.tsv` 与本地整句记忆 `memory.tsv`）。`qingwu-config` 写完会自动探测运行中的框架并通知热加载：Fcitx 5 走 `Controller1.ReloadAddonConfig("qingwu")`（插件另有 inotify 监视 `~/.config/qingwu/` 兜底），Fcitx 4 走 `ReloadConfig`；均立即生效，无需重启框架。

### ✍️ 自定义短语

短语保存在 `~/.config/qingwu/phrases.tsv`，每行「编码<TAB>文字」，编码只能是 1–16 个字母；同一编码可有多行，按文件顺序显示。输入完整编码后短语固定排在候选第一位，多余的空格、重复项和非法行会被忽略。`v` 开头的编码只要不是内置快捷码或其前缀（例如 `vip`）也能正常触发，`vx`、`vn`、`vzt` 这类与快捷模式前缀重名的编码仍由快捷模式占用。

```bash
qingwu-config --add-phrase zg 中国          # 输入 zg 首选「中国」
qingwu-config --add-phrase rq "今天是{date}" # 日期在选词时展开，不会过期
qingwu-config --add-phrase dz 第一
qingwu-config --add-phrase dz 第二          # 同一编码：第一、第二 按序并排
qingwu-config --remove-phrase dz            # 删除该编码的全部短语
qingwu-config --list-phrases
```

文字支持模板：`{date}`（2026-12-14）、`{cn_date}`（2026年12月14日）、`{time}`（20:53）、`{datetime}`、`{year}`、`{month}`、`{day}`、`{weekday}`（周日…周六）。候选窗预览模板原文，提交时才展开。短语是**精确编码**匹配，不参与前缀补全；编码用拼音全拼或简拼都行，但不要与常用全拼前缀重名（例如 `zg` 会顶掉「中国」的词典候选），也不要占用快捷模式保留的 `v` 前缀（如 `vj` / `vc` / `vr` / `vu` / `v1`–`v9`）。托盘菜单也有「编辑自定义短语…」直接打开该文件。

### 🧠 整句记忆与离线上下文重排

**整句记忆**（`enable_memory`，默认开启）：输入完整拼音并选择组句候选上屏后，引擎把「规范拼音编码 → 上屏文本」记入 `~/.local/share/qingwu/memory.tsv`，每行 `编码<TAB>文字<TAB>次数`。下次输入同一编码时，记忆项以注释「记」排在候选前列，优先于普通精确词、低于自定义短语；重复选择会累加次数。为避免无限增长，每个编码最多保留 5 条、全局最多 5000 个编码，加载或新增超限时淘汰使用次数最少的编码桶（同次数按编码稳定决胜）。只记录完整输入且属于组句层的候选，快捷符号 / 日期 / 计算器等工具结果、自定义短语与部分选词不写入；文件为空时不会创建空记忆文件。繁体模式下记忆仍保存简体原文，预览与上屏再按当前 `traditional` 设置转换，因此随时切换简繁不会丢记忆。关闭 `enable_memory` 后既不显示「记」候选也不记录新记忆。

**离线上下文重排**（`enable_bigram`，默认开启）：引擎从数据目录读取 `qingwu-bigrams.tsv`，格式为 `前词<TAB>后词<TAB>权重`，随包附带 517 条人工整理的通用常用搭配（代词与动词、虚词、日常动作、处所、祝福语、程度形容词与名词等），并非由评测语料生成或训练。组句动态规划在相邻词之间加入 `1.2 × log10(1+权重)` 的转移加分；遇到「一杯 / 一碗 / 一瓶 / 一本 / 一下 / 半个」等完整的短数量短语时，还会把其前后的实词搭配桥接起来（无论数量短语独立成词还是附着在前词末尾，如 `喝一杯` 也能继续使用 `喝 → 咖啡`），使 `喝一杯咖啡` 等常见表达获得上下文加分。桥接只认完整的多字数量短语，不把「个 / 年 / 天」等单字当作任意跳板。未收录词对加分为 0，因此不会凭空压低原有词频选择。对单音节跨度，在保留常规词频前 4 个选项的基础上，若当前组句束里已活跃的上一词（含跨量词桥接词）在表中存在指向某个单字的词对，还会从最多 64 个同音候选中接回该低频单字（例如 `所愿 → 皆`、`皆 → 成真` 让 `yuannisuoyuanjiechengzhen → 愿你所愿皆成真`，`很多 → 词` 让 `zhegecikuliyouhenduoci → 这个词库里有很多词`）；同音救援只对原始拼写变体启用，单字目标反向索引只保存单字搭配，避免拖慢普通全拼、前缀补全与模糊音。该表不参与精确整词、前缀补全与简拼索引排序；但纯简拼与混拼整句组句和全拼整句共用同一动态规划与上下文重排，因此也能利用该表区分 `wmdgsh → 我们的故事会`（关闭后回落为「我们的故事或」）与 `zhrmghgcl → 中华人民共和国成立` 等歧义；文件缺失、为空或包含损坏行时自动忽略坏行或退回纯词频模型，不影响输入。可用 `qingwu-config --set enable_bigram 0` 或托盘「上下文重排」关闭并热加载。

**混拼拼音**（`enable_mixed`，默认开启）：同一个编码中可以同时出现完整音节与首字母，例如 `wsyige`（`w` + `s` + `yi` + `ge`）→ 「我是一个」、`wshi` → 「我是」、`wzenm` → 「我怎么」、`xianzc` → 「现在才」。引擎把合法的混拼切分展开为完整拼音后查询主词典，纯本地完成，不新增词库或外部数据；多词混拼整句由统一缩写组句 DP 负责（见下）。完整全拼、未输完的普通全拼前缀（如 `zhongg`）和纯首字母简拼不进入单词混拼路径，因此不改变原有全拼 / 前缀 / 简拼索引结果（只差末尾一个首字母时本来即可由前缀补全处理，如 `xianz` → 「现在」）。显式 `'` 分隔符仍按手动切分处理而不启用混拼；双拼按键会先展开为完整拼音，不启用混拼；`v` 快捷模式不受影响。`enable_mixed` 与 `enable_initials` 独立，可用 `qingwu-config --set enable_mixed 0` 或托盘「混拼」关闭并热加载。

**简拼 / 混拼组句**（依赖 `enable_sentence`，纯简拼另受 `enable_initials` 控制、混拼另受 `enable_mixed` 控制）：非全拼前缀且不含显式 `'` 的完整编码进入统一缩写组句 DP，同时生成「多字简拼词」边（首字母索引，词字数等于消耗字母数）与「完整音节词典词」边，共用全拼组句的词频、完整编码词组、句末语气词、bigram（含跨量词桥接）与去重规则，并按实际消耗的输入字母数统一归一化评分，低层候选评分位于精确词 / 前缀 / 简拼索引之下（`7.5e9 - i`），不会挤掉已有精确词。纯简拼可组多词句：`wmmtqgy → 我们明天去公园`、`wmmtqgyba → 我们明天去公园吧`、`wmdgsh → 我们的故事会`、`zhrmghgcl → 中华人民共和国成立`、`nmtqgy → 你明天去公园`、`bjdxjsjxy → 北京大学计算机学院`；混拼可组全音节与首字母混合句：`womenmtqgy → 我们明天去公园`、`womenmtqgyba → 我们明天去公园吧`、`womenyiqiqugy → 我们一起去公园`、`wsyigexuesheng → 我是一个学生`。完整全拼、未输完的普通全拼前缀（`is_pinyin_prefix`）、双拼、显式 `'` 分隔与 `v` 快捷模式不进入缩写组句；`enable_mixed=0` 时混拼整句关闭而纯简拼仍可组句，`enable_initials=0` 时纯简拼整句关闭而混拼整句仍可用。

### 🧹 用户词库管理

选词后引擎会把词频写入 `~/.local/share/qingwu/user.tsv`（选中次数越多，同层排序越靠前）。误选的词可以用命令行查看或移除：

```bash
qingwu-config --list-user            # 按使用次数列出已学习词条
qingwu-config --remove-user 你好     # 移除一个词条
qingwu-config --clear-user           # 清空全部学习记录
```

移除、清空与导入都会先把改动暂存到 `~/.local/share/qingwu/user.import.tsv`，并**尝试通知运行中的输入法热加载立即生效**：引擎收到重载后把暂存改动应用到内存词频、落盘 `user.tsv` 并删除暂存文件；输入法未运行或通知失败时则保留暂存文件，在下次启动时应用。其中 `--remove-user` 只追加一条 `#remove` 增量指令，热加载时仅移除指定词条，**不会丢掉本次会话尚未保存的其他词频**；`--clear-user` 与 `--import --replace` 使用 `#replace` 权威快照。这样既能立即看到效果，也不会被旧进程退出时保存的内存旧词频覆盖。`--list-user` 与 `--show` 会按顺序重放暂存指令后的结果，可在重启前确认。托盘菜单的「清理用户词库…」会在二次确认后调用 `qingwu-config --clear-user` 并显式通知框架热加载；它只清空用户词频 `user.tsv`，**不影响自定义短语与整句记忆**。

### 💾 备份与迁移

`--export` 把配置、短语与用户词频打包成一个 JSON；`--import` 在另一台机器上恢复，默认**合并**（同名配置项以备份为准、短语去重追加、词频覆盖同词计数），`--replace` 则整体替换。词频同样先暂存为 `~/.local/share/qingwu/user.import.tsv`：运行中的输入法会热加载应用并立即落盘，未运行时在下次启动时合并并立即落盘，避免运行中的旧进程退出时把导入结果覆盖掉。导出读取的是已落盘的 `user.tsv`；本次会话尚未保存的学习记录会在输入法退出时写入，想要完整备份可先退出输入法。

```bash
qingwu-config --export                       # 当前目录生成 qingwu-backup-<时间>.json
qingwu-config --export ~/qingwu-backup.json
qingwu-config --import ~/qingwu-backup.json  # 合并
qingwu-config --import ~/qingwu-backup.json --replace
qingwu-config --export - | ssh other 'qingwu-config --import -'
```

托盘菜单的「导出配置与词库… / 导入配置与词库…」提供文件选择框，导入前会二次确认。

---

## 🧰 托盘设置

`qingwu-tray` 是一个 AppIndicator 托盘小程序（登录后经 `/etc/xdg/autostart/qingwu-tray.desktop` 自启动），启动时通过 DBus 服务名自动识别正在运行的框架（`org.fcitx.Fcitx5` / `org.fcitx.Fcitx`）。**当输入法切换到青梧时**，系统托盘出现唯一一枚青羽图标（激活时青翠，失焦时青灰）。菜单默认使用原来的**嵌套子菜单**快速切换（子菜单就在主菜单旁边展开，不弹对话框窗口）；只有检测到 RK3588 开发板或工作区高度不足 720px 时，才自动改用**全平铺菜单**——功能开关仍直接勾选、候选窗布局单击切换，仅候选数 / 双拼 / 模糊音 / 皮肤 / 2027 特效使用即时对话框，短语编辑 / 清理 / 导出 / 导入收进「词库与备份…」即时操作对话框，保证 1080p 工作区内重启 / 退出等底部入口不被裁掉（`qingwu-tray --check` 的 `tray_menu=` 报告当前模式；`QINGWU_TRAY_MENU=flat|nested` 可手动覆盖）。默认嵌套菜单如下：

```text
中 / 英切换
输入法                          ▸ 已启用输入法（当前项带 ●）
候选词个数                      ▸ 1..10 单选
候选窗布局                      ▸ 竖排 / 横排 单选
双拼                            ▸ 全拼 / 小鹤 / 自然码 / 微软 / 搜狗 / ABC 单选
模糊音                          ▸ 10 组复选
输入选项                        ▸ 中文标点 / 全角 / 简拼 / 混拼 / 组句 / 自定义短语 /
                                  整句记忆 / 上下文重排 / 默认英文 / 标点成对 / 繁体中文
编辑自定义短语…
清理用户词库…
备份与恢复                      ▸ 导出 / 导入配置与词库
桌宠                           显示 / 隐藏桌宠
桌宠形象                        ▸ 自动（随输入法皮肤）/ 梧小喵·黑猫 / 梧小咪·青梧新岁 /
                                  鲸鱼娘·大肥鱼 / 纯鲸鱼娘（无键盘）▸ 4 种二创画风 +
                                  Mimi 换装（10 套）▸ 10 套服装 /
                                  开源小猫（16）▸ 16 套社区小猫（点选即时切换）
皮肤                            ▸ 默认 + 13 套青梧皮肤（共 14 项）、深浅色跟随、
                                  浅色 / 深色映射
2027 新岁特效                    ▸ 关闭 / 音符 / 烟花 / 音符 + 烟花
诊断信息…
重新启动 Fcitx5 / Fcitx4
退出托盘
```

嵌套子菜单与勾选项点选后立即写配置并触发热加载。主菜单只保留常用入口，把 11 个功能开关收进「输入选项」子菜单，既维持旧版在菜单旁直接展开的体验，也避免 GNOME Shell 42 的 AppIndicator 因菜单过高而让子菜单消失；RK3588 / 小工作区下的全平铺回退模式保留全部功能开关直接勾选与布局单击切换，只对候选个数、双拼、模糊音、皮肤、桌宠形象与 2027 特效使用**即时生效**的单选 / 复选对话框，并把编辑短语 / 清理 / 导出 / 导入收进「词库与备份…」即时操作对话框（没有确定按钮，只有「关闭」），使平铺菜单（24 行）不超过 1080p 工作区高度、底部重启与退出入口始终可见。提示 / 错误 / 确认框与诊断信息框采用可滚动正文 + 固定按钮；对话框按鼠标所在显示器（否则主屏）的工作区限高限宽并夹取居中，小屏（例如 1024×600）上正文自动滚动，滚动条可见，底部按钮始终在屏幕内。

点击菜单项即写 `~/.config/qingwu/config.json` 并触发热加载，**立即生效**；皮肤在 Fcitx 4 下写 `SkinType=`、Fcitx 5 下写 `Theme=` 并补发 `ReloadAddonConfig("classicui")` 即时换肤。勾选「深浅色跟随系统」时按浅色 / 深色映射自动选择皮肤；手动点选其它皮肤会退出跟随。

**Fcitx 5 单托盘图标接管**：托盘首次启动会自动通过 `Controller1.SetAddonsState` 禁用 `notificationitem`（写入 `[Behavior/DisabledAddons]`）并重启一次 Fcitx5，之后经典界面（classic-ui）会启用 XEmbed 回退托盘窗 `Fcitx5 Tray Window`；`qingwu-tray` 在启动、Fcitx5 重启、`--setup` 后短延迟批量隐藏该窗口，并每 2 秒轮询 `XUnmapWindow` 兜底，因此系统托盘只显示一个青梧「凤羽」图标，也不会出现 Fcitx 自带的键盘图标。接管状态记录在 `~/.config/qingwu/tray-takeover.json`，不会每次登录重复重启；`--check` 会显示 `notificationitem_enabled`、`marker` 与旧版覆盖文件状态。

**深浅色跟随**：托盘每 5 秒读取一次桌面偏好，顺序为 XDG portal 的 `org.freedesktop.appearance/color-scheme` → GNOME `org.gnome.desktop.interface color-scheme`（`prefer-dark` / `prefer-light`）→ `Gtk.Settings` 当前主题名与 `gtk-application-prefer-dark-theme`（XFCE 同时读取 xfconf `/Net/ThemeName`）→ GNOME `gtk-theme` 名称回退。GNOME 的 `default` 只表示未显式指定，不会被误判为浅色；主题名含 `dark` / `black` / `night` / `midnight` 等判为深色。都判断不出时保持当前皮肤，不猜测。跟随只在 `qingwu-tray` 运行时生效，对应配置键为 `theme_follow_system`、`theme_light`、`theme_dark`。

[![托盘菜单与命令行热加载](docs/images/tray.webp)](https://zizhennini.github.io/qingwu-ime/)

```bash
qingwu-tray --check        # 无界面检查：框架 / 当前 IM / 状态 / 配置 / 皮肤 / 接管状态 / 依赖
qingwu-tray --setup        # 手动禁用 Fcitx 4 自带托盘与搜狗 dbusmenu；Fcitx 5 下禁用 notificationitem
qingwu-tray --undo-setup   # 恢复 Fcitx 4 / Fcitx 5 自带托盘
```

托盘菜单的「诊断信息…」与 `qingwu-tray --check` 复用同一份无界面报告（框架、当前 IM 与状态、Fcitx 5 托盘接管状态、配置 JSON、皮肤与深浅色跟随、2027 特效、托盘菜单模式、图标路径和依赖可用性），在对话框里展示并可一键复制（「复制并关闭」），反馈问题时直接附上即可。

`--setup` / `--undo-setup` 的接管方式：Fcitx 4 下禁用自带 `notificationitem` 与搜狗 dbusmenu 插件（用户级覆盖文件），托盘由 qingwu-tray 自己注册；Fcitx 5 下与自动接管相同，通过 D-Bus `Controller1.SetAddonsState` 写入 `DisabledAddons` 并重启 Fcitx5（`--undo-setup` 则恢复启用），同时清理旧版留下的无效 `~/.local/share/fcitx5/addon/notificationitem.conf` 覆盖文件。

> 🧪 **实现备注**：启动时若发现 `~/.local/share/dbus-1/services/` 里没有 `org.kde.StatusNotifierWatcher.service` 会自动补一个——长时间运行的会话里 dbus-daemon 会对该名字的激活调用错答 `ServiceUnknown`，导致 libappindicator 静默放弃注册、图标永不出现（libappindicator 的 dbus-glib 缺陷，2026-11-13 在 Ubuntu 20.04 实测绕过）；该文件在正常环境下无副作用。

---

## 🛠️ 构建与测试

环境要求：CMake ≥ 3.15、C++17 编译器、Python 3、`dpkg-deb`，以及 Fcitx 4 或 Fcitx 5 之一。开发头文件可由脚本免 root 下载解包到 `.deps/sysroot`；Fcitx 5 的发行版开发包已装时直接使用系统包。Fcitx 5.1.19 及以上版本的头文件使用 `std::span`，对应目标会自动切换到 C++20；Fcitx 4 和旧版 Fcitx 5 仍使用 C++17。

```bash
bash scripts/fetch-sdk.sh     # 仅在首次构建、且系统没有 SDK 时需要
bash scripts/build-deb.sh     # configure -> build -> ctest -> staging -> dpkg-deb
```

CI 或需要单前端包时可强制选择：

```bash
QINGWU_FRONTEND=fcitx4 bash scripts/build-deb.sh
QINGWU_FRONTEND=fcitx5 bash scripts/build-deb.sh
```

日常开发想直接在系统里试用最新改动：

```bash
bash scripts/install-local.sh               # 构建 -> 安装 -> 重启 fcitx 与托盘
bash scripts/install-local.sh --build-only  # 只构建，不安装
bash scripts/install-local.sh --no-restart  # 安装后不重启输入法
```

本地包版本形如 `0.3.0+local.20261224.1200.e9e4ff7`，高于最近的正式版，后续正式包仍能正常覆盖升级；工作区有未提交改动时会追加 `.dirty` 后缀。安装优先使用无密码 `sudo`，否则弹出桌面授权框；随后自动重启 fcitx 与 `qingwu-tray`，并打印当前状态摘要。

打包用 `cmake --install` 到 staging 目录再 `dpkg-deb -b -Zgzip -z1`：CPack 默认的 xz 压缩在约 127 MiB 的二进制词典上会耗时过久，快速 gzip 只需几秒。产物在 `dist/qingwu-ime_<版本>_<架构>.deb`。

单独编译 / 测试：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
(cd build && ctest --output-on-failure)
./build/qingwu-query --data build/data --keys nihao
./build/qingwu-eval --data build/data --corpus tests/eval_cases.tsv \
  --baseline tests/eval_baseline.tsv --verbose
./build/qingwu-eval --data build/data --corpus tests/eval_cases.tsv \
  --require-top 9 --min-top1 0.95 --min-top1-category sentence=0.93 \
  --json /tmp/eval_report.json
./build/qingwu-bench --data build/data
```

`qingwu-eval` 在隔离的临时配置与空用户词库中驱动真实 `Engine` 跑完整评测集（417 条：全拼词 / 自然整句 / 简拼 / 前缀补全 / 简拼与全拼冲突 / 零频低频保留），输出各分类 top1 / top3 / top9、MRR、词典零频 / 低频分布与首页候选构成审计。当前基线为总 top1 97.1%、top3 99.5%、top9 100%、MRR 0.983（整句 192 条 top1 96.4%、top3 100%、top9 100%）。离线排序 v3（默认开启）在跨量词 bigram 桥接、通用搭配扩充与现代词频补充后，这 417 条无任何名次退步：`woxiangheyibeikafei`（我想喝一杯咖啡）从第 6 升至第 1，`zhejiacantingdecaihenhaochi`、`wofangzaibaolile`、`meitianlianxibangexiaoshi`、`woyijingshoudaole` 与简拼 `jqxx`（机器学习）均从第 2–4 名升至第 1；原已知限制 `zhegecikuliyouhenduoci → 这个词库里有很多词` 与 `yuannisuoyuanjiechengzhen → 愿你所愿皆成真` 修复后已转入正式评测并锁定基线。`--baseline` 逐条比较名次并在变差或缺项时失败，`--write-baseline` 刷新基线，`--json` 写入机器可读报告，`--min-top1-category 分类=比例` 设置分类 top1 下限，`--require-top N` 要求全部目标进入前 N。`tests/eval_known_limits.tsv` 单独记录当前仍未解决的 1 条简拼词频歧义样本（`dsj` 的 `大数据` 从第 13 升至第 8 但首选仍为 `电视剧`），不计入门禁；`qingwu-bench` 输出初始化耗时、按键延迟 avg / p50 / p95 / p99 / max 与峰值 RSS（仅探针，不设时间门禁），`--fuzzy MASK`（0–1023）可按指定模糊音掩码复测同一探针（例如 `qingwu-bench --data build/data --fuzzy 1023`）。整句记忆默认开启，但 `qingwu-eval` 使用隔离空用户目录，不会受本机记忆影响。

`qingwu-query` 的按键转义：`\B` 退格、`\D` 删除、`\<` / `\>` 左右移动、`\H` 行首、`\]` 行尾、`\R` 回车、`\E` Esc、`\S` 空格、`\N` / `\P` 翻页、`\T` 切换中英文；`--expect` / `--expect-commit` 用于断言。

强制只编某一端（模拟单框架机器）：

```bash
cmake -S . -B build-fc4 -DQINGWU_ENABLE_FCITX5=OFF   # fcitx4 机器
cmake -S . -B build-fc5 -DQINGWU_ENABLE_FCITX4=OFF   # fcitx5 机器
```

### 测试覆盖

| 测试 | 内容 |
| --- | --- |
| `engine_regressions` | 光标编辑、快捷键（空闲与组字时 `Ctrl+C` / `Ctrl+V` / `Ctrl+X` / `Ctrl+A` / `Ctrl+S` / `Ctrl+F` 原样交还应用、`Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` 组字撤销 / 重做、`Ctrl+,` / `Ctrl+.` 翻页、`Ctrl+Backspace` 清空拼音、清空后 `Ctrl+Z` 归还应用）、Caps Lock、配置重载、翻页、简拼、标点、成对括号与引号的光标回移 / 跳过、`v` 快捷符号与日期（`v1`–`v9` 分类、Emoji 翻页、相对日期、`v` 开头自定义短语回落）、本地工具箱（四则 / 括号 / 幂 / 百分比、人民币大写边界、Unicode 码位与拒绝项、UUID v4、数字追加进算式、`=` 提交、不计词频）、以词定字（首 / 末字、单字候选回落成对标点、繁体词组上下文）、数字选词越界保留组合、自定义短语、暂存词库热重载（`#replace` 与 `#remove` 增量移除保留其他未保存词频）、音节切分与 10 组模糊音变体（声母 / 韵母分拆、整韵母匹配、尾部仅声母、24 条上限）、繁体转换（词组优先、非中文保留、预览 / 提交 / 短语模板、词频仍按简体保存、热切换）、中英切换，以及按词频动态规划组句（零频片段不劫持整句、句末语气词优先、零频整词仍可检索且完整编码词不挤压精确同音词）、前缀补全压过组句、`'` 显式音节边界整句分词、零频候选治理、截断 / 全零词典头拒绝、宽前缀 top-16 表与全区间扫描结果一致，P6 的 bigram 解析（BOM、坏行跳过、重复项取大、缺表退化为空）、开关热重载、整句记忆（命中 / 落盘 / 重载 / 选择自增 / 关闭不写盘 / 繁体存简体并转换预览 / 5000 编码上限裁剪与最弱淘汰），离线排序 v3 的跨量词桥接（`woxiangheyibeikafei` 从第 6 升至第 1、单字量词 `年` 不被当作跳板、`jqxx` 现代词频补充后首选 `机器学习`），以及混拼拼音（`wsyige` → 我是一个、`wshi` → 我是、`wsyig` 尾首字母、`xianzc` → 现在才、`xianz` / `zhongg` 仍由普通前缀补全、纯全拼 / 纯简拼不变、关闭 `enable_mixed` 后不显示、与 `enable_initials` / 模糊音 / 双拼 / 显式 `'` 分隔互不冲突），以及统一缩写组句（纯简拼 `wmmtqgy` → 我们明天去公园、`wmmtqgyba` → 我们明天去公园吧、`wmdgsh` → 我们的故事会、`zhrmghgcl` → 中华人民共和国成立、`nmtqgy` → 你明天去公园、`bjdxjsjxy` → 北京大学计算机学院；混拼 `womenmtqgy` → 我们明天去公园、`womenmtqgyba` → 我们明天去公园吧、`womenyiqiqugy` → 我们一起去公园、`wsyigexuesheng` → 我是一个学生；`enable_mixed` / `enable_initials` / `enable_sentence` 开关与关闭 bigram 回落「我们的故事或」），以及 bigram 单字同音救援（反向单字索引只收录单字目标、越出常规前 4 的单字同音 `皆` 经 `所愿 → 皆` 接回、`愿你所愿皆成真` 与 `这个词库里有很多词` 首选、关闭 bigram 后不再首选） |
| `lexicon_eval` | `tests/eval_cases.tsv` 可复现评测集（417 条：全拼词 / 整句 / 简拼 / 前缀 / 简拼与全拼冲突 / 零频低频保留）；输出分类 top1 / top3 / top9 / MRR、词典零频与低频分布、首页候选构成审计；逐条对比 `tests/eval_baseline.tsv`（名次变差或缺失即失败），并写 `eval_report.json`；要求目标全部进入前 9、总 top1 ≥ 95%、整句 top1 ≥ 93%；已知歧义样本另存 `tests/eval_known_limits.tsv` |
| `bench_smoke` / `bench_fuzzy_smoke` | `qingwu-bench` 隔离配置冒烟（默认与 `--fuzzy 1023`）：打开词典并计时少量按键，输出初始化耗时、延迟分位数与峰值 RSS |
| `dictionary_*` / `shuangpin_*` / `fuzzy_z_zh` / `fuzzy_f_h` / `fuzzy_ian_iang` / `fuzzy_uan_uang` | 词典索引、组句、简拼、混拼（`dictionary_mixed`：`wsyige` → 我是一个）、小鹤方案加载与部分选词、双拼转换，以及 `z/zh`、`f/h`、`ian/iang`、`uan/uang` 模糊音端到端 |
| `quick_symbols` / `paired_punctuation` | `v1` 符号分类与数字选词；`(` / `)` 成对提交与匹配跳过 |
| `quick_toolbox_calc` / `quick_toolbox_rmb` / `quick_toolbox_unicode` | 端到端验证 `vjs12+3*4=` → `24`、`vrmb1234.56` → 人民币大写、`vuni4e2d` → `中` |
| `word_char_extract` | `nihao]` 从首选词「你好」取末字「好」上屏 |
| `traditional_output` / `traditional_phrase` | 开启 `traditional` 后端到端验证候选预览与提交转为繁体（`中国→中國`），以及词组优先映射（`头发→頭髮`） |
| `config_backup` | `qingwu-config` 的 JSON 导出 / 合并导入 / 整体替换 / 标准输入输出（含深浅色跟随、2027 特效样式、标点成对、繁体中文、`enable_memory`、`enable_bigram`、`enable_mixed` 与 10 位模糊音掩码，拒绝非法值） |
| `user_dict` | `qingwu-config --list-user / --remove-user / --clear-user`、`#remove` 增量指令与 `#replace` 快照、移除后合并导入的顺序重放、待生效语义与空词库提示 |
| `pet_notify` | 桌宠事件通道：按键 / 上屏各一条数据报，桌宠未运行时静默忽略 |
| `pet_ui` | 桌宠渲染库绑定（按键/指针/上屏、任意 `.kurocat` 加载）、位置 / 大小 / 形象配置、按帧采样与点击区节流、青梧新岁皮肤识别与「梧小咪」换装渲染、16 套开源小猫目录与切换菜单、鲸鱼娘精灵加载 / 四表情 / 视线 / 上屏开心 / 摸头害羞 / 右键甩尾水花 / 连续打字腮红、纯鲸鱼娘 14 款造型的素材 / 许可证清单检查、透明抠图 / 像素帧 / 量化帧与经典精灵渲染、四表情 / 按键弹跳 / 上屏爱心星光 / 摸头与连续打字腮红、无键盘渲染校验、`--set-skin`（`whale` / `dafeiyu` 与 14 款纯鲸鱼娘及别名）与 `--check`、socket 与退出流程；缺 Gtk 时跳过 |
| `theme_follow` | 托盘深浅色跟随的皮肤选择逻辑、嵌套 / 全平铺菜单与形象对话框目录（含鲸鱼娘、纯鲸鱼娘子菜单「4 种画风 + Mimi 换装（10 套）」及 `dafeiyu` / `canghai` / `pillow` / `蓝女仆` 等别名归一化）、「诊断信息…」共用的 `--check` 报告与清理用户词库的成功 / 失败 / 缺少工具路径；缺 Gtk / AppIndicator 时跳过 |
| `theme_audit` | 只读审计 13 套 Fcitx 4 皮肤与 Fcitx 5 主题：UTF-8 无 BOM、中英文名称与描述、`RespectDPI` / `ScaleWithDPI`、9-patch 边距与 `ShadowPad + PanelRadius` / 胶囊圆角 / `ContentMargin` 几何一致，以及 Fcitx 5 正文 / 拼音 / 首候选胶囊与 Fcitx 4 输入文字 / 提示对比度 ≥ 4.5；缺 Pillow 时跳过 |
| `skin_fx_notify` | `qingwu-2027` 特效通道：按键 / 上屏数据报携带光标矩形，托盘未运行时静默忽略 |
| `skin_fx` | 2027 特效：fx.sock 协议、X11 零宽插入光标与光标矩形回退 / 屏幕夹取、仅 `qingwu-2027` 皮肤启用、四种样式、粒子生命周期 / 上限 / 确定性 Cairo 渲染、透明点击穿透与 socket 清理；缺 Gtk / AppIndicator / Cairo 时跳过 |
| `fcitx_candidate_abi` | Fcitx 4 候选词 ABI 契约（仅 Fcitx 4 构建） |
| `fcitx5_end_to_end` | 真实 fcitx5 插件进程内端到端：激活、组句、数字 / 鼠标选词、翻页、退格、Esc、标点、快捷符号、本地工具箱（`-` / `=` 在计算器中作运算符且退出计算器后仍可翻页、人民币大写、Unicode、UUID）、以词定字、成对括号、Caps Lock、双拼与模糊音热切换、繁体输出热切换（候选列表与提交）、配置热加载（inotify 与 `reloadConfig` 两路径）、暂存用户词库热重载、快捷键（应用快捷键放行与组字撤销 / 重做 / 翻页 / 清空）、`Ctrl+Space` 去激活 / 再激活 |

全栈人工级验证（可选，需 Xvfb 与 xdotool，对用户会话零影响）：

```bash
apt-get download xdotool && dpkg-deb -x xdotool*.deb /tmp/xdotool-bin
xvfb-run -a bash scripts/test-fcitx5-session.sh   # 真实 fcitx5 守护进程 +
                                                  # GTK 输入模块 + XTEST 打字，
                                                  # 截图验证主题渲染
```

---

## 📦 发布与 CI

`.github/workflows/build-deb.yml` 在 Ubuntu 24.04（amd64）与 Ubuntu 24.04 arm64 runner 上用容器矩阵构建以下安装包：

| 发行版 | 架构 | 前端 | 说明 |
| --- | --- | --- | --- |
| Ubuntu 20.04 | amd64 | Fcitx 4 | 只构建 `fcitx-qingwu.so` |
| Ubuntu 22.04 | amd64 / arm64 | Fcitx 5 | 只构建 `libqingwu.so` |
| Ubuntu 24.04 | amd64 / arm64 | Fcitx 5 | 只构建 `libqingwu.so` |
| Ubuntu 26.04 | amd64 / arm64 | Fcitx 5 | 只构建 `libqingwu.so` |

推送到 `main`、Pull Request 或手动触发时执行 configure → build → ctest → dpkg-deb，共七个 `.deb`（4 个 amd64 + 3 个 arm64）分别作为 Actions artifact 上传；推送 `v*` 标签时自动创建 GitHub Release，把七个安装包都作为附件发布。已存在的 Release 可通过 `workflow_dispatch` 的 `release_tag` 填入标签（例如 `v0.3.0`）、推送临时标签 `v0.3.0-backfill`，或在修正标签后重新推送该标签来刷新：工作流按标签对应源码重新构建七个安装包，整体替换该 Release 的附件并刷新发布说明，使 amd64 与 arm64 始终来自同一份源码；临时标签用完后可删除。

发布新版本只需打标签（版本号取标签去掉前导 `v`；非标签构建取 `CMakeLists.txt` 中的 `project(qingwu-ime VERSION ...)`）：

```bash
# 先在 CHANGELOG.md 补好对应版本的 ## [x.y.z] 章节
git tag v0.3.0
git push origin v0.3.0
```

Release 页面的「更新内容」取自 `CHANGELOG.md` 中与标签版本对应的章节，是面向用户的版本摘要；若该章节缺失，工作流会退化为列出两个标签之间的提交记录。

**处理器架构**：CI 与官方 `.deb` 同时覆盖 **amd64（x86_64）与 arm64（aarch64）**：Ubuntu 20.04 仅 amd64（Fcitx 4），Ubuntu 22.04 / 24.04 / 26.04 同时提供两种架构（Fcitx 5）。arm64 包由 GitHub Actions 的 `ubuntu-24.04-arm` 原生 runner 在 arm64 容器中构建，并跑完同一套 44 项 CTest；此外已在 Orange Pi 5 与飞凌 ELF 2（RK3588，Ubuntu 22.04 arm64）上完成原生构建、真实 Fcitx 5 + GTK3 会话验证（含 `qingwu-2027` 音符 / 烟花实机定位与全平铺菜单）与 `.deb` 安装验证。源码的 Fcitx 库路径使用 `CMAKE_LIBRARY_ARCHITECTURE`、打包架构取自宿主 `dpkg --print-architecture`，不写死架构。

下载页面：<https://github.com/zizhennini/qingwu-ime/releases>

---

## 🐛 已知限制与故障排除

### 🔤 Fcitx 5 下轻按 Shift，整个输入法为什么退出了？

不是青梧的 bug。Fcitx 5 遵循框架全局惯例：轻按 Shift（全局 `AltTriggerKeys`，默认 `Shift_L`）或 `Ctrl+Space` 在核心层切换整个输入法的激活状态，与本机其它 Fcitx 5 输入法一致。青梧插件内不再做英文子模式，配置里的 `default_english` 仅对 Fcitx 4 生效。

### 🧩 简拼和全拼冲突时谁优先？

简拼键按**每个汉字的首字母**生成：`办公室` → `bgs`、`中华人民共和国` → `zhrmghg`、`一年` → `yn`。当同一个输入既能读成全拼前缀又能读成简拼（例如 `sh` 既是「是」…的前缀，也是「说话」的简拼）时，全拼前缀与简拼同属一层、按词频决定先后：`sh` 仍由高频全拼「是」等领先，`nh` 则由常用简拼「你好」「女孩」等排在低频全拼补全（如「嗯哼哼」）之前。构建脚本还会按汉字数重新切分基础词库的 `syllable_ids`：它偶尔把 `gong` 拆成 `g:o:n:g`（办公室曾生成 `bongs`）或把两个音节并成一个（图案的 `tuan`），这些词条的简拼键现已修正。全拼与组句不受影响。

### 🖥️ 托盘图标不出现？

1. 安装 deb 后 autostart 需要**重新登录**才生效；当前会话先手动 `qingwu-tray &`
2. 托盘图标只在青梧被激活时显示；未运行 qingwu-tray 时托盘上只有 Fcitx 自带图标，右键它当然没有青梧的皮肤菜单
3. `qingwu-tray --check` 可查看当前框架、输入法状态、配置与皮肤列表

### 📦 安装包为什么有 54 MB？

主要来自共约 127 MiB 的两个二进制词典（主索引 72.8 MiB / 1,911,189 条，简拼索引 53.9 MiB / 1,906,400 条，含宽前缀 top-16 索引表），gzip 压缩后安装包约 54 MB。词典用 mmap 只读加载、按需分页，不会整份读入常驻内存。

### 🐞 反馈问题

欢迎到 [Issues](https://github.com/zizhennini/qingwu-ime/issues) 反馈；仓库提供中文问题反馈与功能建议表单，附上 `qingwu-tray --check` 输出（或托盘「诊断信息…」）、发行版与 Fcitx 版本会更容易定位。上传日志、配置或截图前请先移除隐私信息。

---

## 🗂️ 项目结构

```text
qingwu-ime/
├── src/
│   ├── core/              # 引擎：词典 / 组句 / 双拼 / 标点 / 配置（不依赖 Fcitx）
│   ├── fcitx/             # Fcitx 4 适配层
│   └── fcitx5/            # Fcitx 5 适配层
├── data/
│   ├── qingwu-extra.tsv   # 青梧品牌词与 AI / 开发 / 科技专用词补充词库（1,504 条，构建期合并）
│   ├── qingwu-full.tsv.gz # 全量未标注词组及生成时标注的读音（构建期合并）
│   ├── qingwu-bigrams.tsv # 离线 word bigram 通用搭配表（构建期复制到数据目录）
│   ├── skins/             # 13 套 Fcitx 4 皮肤（已提交的生成产物）
│   └── fcitx5-themes/     # 对应的 Fcitx 5 主题（由脚本转换）
├── scripts/               # 构建、打包、词典 / 皮肤生成、截图、qingwu-config / qingwu-tray
├── tools/                 # qingwu-query、引擎回归与 fcitx5 端到端测试
├── packaging/             # deb 的 control / postinst / postrm
├── docs/                  # GitHub Pages 演示页与 README 截图
├── vendor/                # 基础词库与第三方许可证声明
└── CMakeLists.txt
```

---

## 📄 许可证

本移植沿用上游的 **GPL-3.0-only**；词库数据来自 rime-ice（GPL-3.0-only），全量词组的拼音标注使用了 pypinyin（MIT，见 `vendor/licenses/data/pypinyin-MIT.txt`），可选繁体输出使用 OpenCC 1.1.3 的简转繁映射数据（Apache-2.0，见 `vendor/licenses/data/OpenCC-Apache-2.0.txt`），完整声明见 `vendor/licenses/`、上游 `NOTICE` 与 `THIRD_PARTY_NOTICES.txt`。Fcitx 4 / Fcitx 5 头文件与链接桩来自系统软件源，仅用于构建，不随 deb 分发。

皮肤部分取自 [qingjian](https://github.com/qingjian-team/qingjian)（GPL-3.0-or-later，见 `scripts/generate_skin.py` 与 `scripts/generate_fcitx5_themes.py` 文件头及第三方声明）。

---

## 🧧 青梧新岁 · 参考项目与致谢

> 🏮 青梧输入法站在这些开源项目的基础上，感谢它们的作者与社区；所有参考项目、上游来源与第三方致谢统一列在这里。

| 项目 | 在青梧中的角色 |
| --- | --- |
| [知意输入法（Windows）](https://github.com/dd1000001000/zhiyi_ime) | 拼音词库、双拼 schema、组句 / 简拼 / 标点等产品行为参考 |
| [知意输入法 Linux 移植版](https://github.com/xinwf/zhiyi-ime-linux) | 本项目的直接上游与分支基础 |
| [Fcitx](https://github.com/fcitx/fcitx) / [Fcitx 5](https://github.com/fcitx/fcitx5) | 输入法框架、classic-ui 主题格式、testfrontend 端到端测试设施 |
| [青简输入法](https://github.com/qingjian-team/qingjian) | 5 套经典配色皮肤（`qingwu-qingjian*`）的移植来源；青梧专属主题的圆角卡片风格亦受其启发 |
| [KuroCat](https://github.com/chanke17/KuroCat) | 桌宠的 MIT Cairo 渲染器、CatPhysics 与 `.kurocat` / `.kurokb` 皮肤解析；「梧小咪」由该 MIT 示例 `curve-regions-demo.kurocat` 重新配色改编（署名见 `third_party/kurocat/NOTICE.txt` 与 `data/pet/NOTICE.txt`） |
| [qianyiai/KuroCat](https://github.com/qianyiai/KuroCat) | dafeiyu「鲸鱼娘·大肥鱼」的 MIT 精灵（`notail_*.webp`）与渲染实现（DaFeiYuRenderer）；青梧将其精灵转为 PNG 并移植为独立渲染分支（见 `data/pet/whale/NOTICE.txt`） |
| [PC2005-cloud/dsh-pet](https://github.com/PC2005-cloud/dsh-pet) | 鲸鱼娘「大肥鱼 / 溟月」的源动画素材与角色设计说明（MIT 运行时精灵） |
| [QCYTSN/dsh-dafeiyu](https://github.com/QCYTSN/dsh-dafeiyu) | 重新打包 `dsh-pet` 的 MIT 运行时精灵（`assets/pet/`，不含 `legacy/` 受限帧）与上游许可说明 |
| [rime-ice](https://github.com/iDvel/rime-ice) | 词库数据来源（GPL-3.0-only） |
| [nlohmann/json](https://github.com/nlohmann/json) | `src/core/config.cpp` 的 JSON 解析（MIT） |
| [Fcitx5 Material Color](https://github.com/hosxy/Fcitx5-Material-Color) | 青梧专属主题在留白、圆角与实色胶囊高亮层次上的设计参考（MIT，未直接复用资源） |
| [Catppuccin](https://github.com/catppuccin/catppuccin) / [Nord](https://github.com/nordtheme/nord) | 「青梧墨玉」等暗色主题的配色思路参考（MIT，未直接复用资源） |
| [BongoCat](https://github.com/ayangweb/BongoCat) | 「青梧键猫」的猫头 logo 与暖奶油配色灵感来源（Apache-2.0，未复用其模型或美术资源） |
| [Tokyo Night](https://github.com/enkia/tokyo-night-vscode-theme) / [Everforest](https://github.com/sainnhe/everforest) / [Rosé Pine](https://github.com/rose-pine/rose-pine-theme) | 「青梧星港 / 苔原 / 樱雾」的配色思路参考（MIT，未直接复用资源） |
| [Noto Sans CJK](https://github.com/notofonts/noto-cjk) | 生成皮肤 / 托盘图标时使用的字体（SIL OFL-1.1，仅构建期使用） |
| [pypinyin](https://github.com/mozillazg/python-pinyin) | 为上游 `code=100` 词组标注完整拼音（MIT，仅生成 `data/qingwu-full.tsv.gz` 时使用，不随包分发代码） |
| [OpenCC](https://github.com/BYVoid/OpenCC) | 可选繁体输出使用的简转繁字符 / 词组映射数据（Apache-2.0，见 `vendor/licenses/data/OpenCC-Apache-2.0.txt`） |

### 开源小猫皮肤（KuroCat 皮肤工坊社区）

以下 16 套 `.kurocat` 桌宠皮肤来自 [KuroCat 皮肤工坊](https://workshop.kurocat.cc/skins/) 社区投稿，版权归各作者所有，按原样随青梧桌宠分发；完整来源、作者链接与上游许可副本见 `data/pet/skins/NOTICE.txt`：

| 皮肤 | 作者 | 皮肤 | 作者 |
| --- | --- | --- | --- |
| 芝麻酥 | 刀剑领域大神 | 齐司礼 | 笨鸟小姐 |
| 燕尾服奶牛猫 | 江河 | 心动奶牛猫 | LLL0419 |
| 拉普兰德 | 章鱼猫 | 最屌的jiojio | 嗨海苔 |
| 白手套小黑猫 | Ningning | 元咪 | 木木鸟木 |
| pink小咪 | 绻绻 | 喜马拉雅猫 | jojo |
| 糯米团 | 枪破层云 | 蓝山双布偶猫 | 干饭小猫 |
| 怪物猎人：旅人・伊卡鲁 | ichenpipi | Togawa Sakicat | 602tuan |
| 星期日小不点猫猫 | youmeng | 奶蛙 | hh |

### 鲸鱼娘·大肥鱼（大肥鱼 / 溟月）

`data/pet/whale/` 中的 4 张精灵（`notail_idle.png` / `notail_blink.png` / `notail_shy.png` / `notail_happy2.png`）由 [qianyiai/KuroCat](https://github.com/qianyiai/KuroCat) 的 MIT 许可 dafeiyu 实现与精灵无损转制为 PNG，源动画素材来自 [PC2005-cloud/dsh-pet](https://github.com/PC2005-cloud/dsh-pet)，经 [QCYTSN/dsh-dafeiyu](https://github.com/QCYTSN/dsh-dafeiyu) 重新打包（只含 MIT 运行时帧，不含 `legacy/` 受限素材）。角色「溟月」原作由 **上善无形（@上善无形）** 创作，DeepSeek 女仆装 redesign 由 **ZipZipPipe（@ZipZipPipe）** 完成；上游对角色设计相关声明为 CC BY-NC-SA 4.0，青梧仅使用明确以 MIT 发布的运行时精灵并保留全部署名，如再分发或改编角色形象请同时遵守上游角色设计声明。完整署名链、许可与转换说明见 `data/pet/whale/NOTICE.txt` 与 `data/pet/whale/LICENSE-MIT.txt`；青梧自有的鲸鱼娘渲染分支与互动代码按项目整体 GPL-3.0-only 分发。

### 纯鲸鱼娘（社区二创素材）

「纯鲸鱼娘（无键盘）」的 14 款造型来自 4 位独立创作者以宽松许可发布的社区二创，青梧只做格式转换与无键盘渲染，各目录均保留上游许可证原文，完整来源链接、提交哈希与修改说明见 `data/pet/pure/NOTICE.txt`：

- **鲸鱼娘·沧海（经典女仆）**（`whale-classic`）：复用 `data/pet/whale/` 的 MIT 精灵（署名链见上），不新增精灵文件，仅由纯鲸鱼娘渲染分支程序补上女仆袖、鲸尾、Live2D 视线、腮红与粒子。
- **鲸鱼娘·抱枕（连帽卫衣）**（`whale-pillow`）：画面来自 [Er1c0v0/dsh-whale-pet](https://github.com/Er1c0v0/dsh-whale-pet)（提交 `2e10c80`），画面 **CC BY 4.0**（© Er1c0v0，`data/pet/pure/pillow/CC-BY-4.0.txt`），代码 MIT；青梧做了边缘连通近白背景抠图、Alpha 羽化与去白边、前景裁切、统一底边居中与挥手双帧拆分。
- **鲸鱼娘·像素（像素动画）**（`whale-pixel`）：像素原画由 [lhh010/dsh-ui-whale](https://github.com/lhh010/dsh-ui-whale) 以 **BSD-3-Clause**（© 2026 lhh010）发布，经 [GHSYES/dsh-whale-girl-pet](https://github.com/GHSYES/dsh-whale-girl-pet)（提交 `1147bae`）与 [鲸娘像素表情集](https://dshtui.com/pets/whale-girl-emoji/) 收录；青梧把 552×528（8× 逻辑像素 69×66）GIF 解码为 69×66 PNG 并以 4× 最近邻渲染，**刻意排除含键盘的 `05-typing.gif`**。
- **鲸鱼娘·水彩（手绘捧杯）**（`whale-watercolor`）：来自 [Gjs9178U/dsh-pet-indesktop](https://github.com/Gjs9178U/dsh-pet-indesktop)（提交 `2741aba`，**BSD-3-Clause** © 2026 Gjs9178U），画面带 **OleapCrow** 画师标记；只原样收录 `deepsea.png`（420×409），不收录其余 7 张同图换色。
- **Mimi 换装（10 套）**（`mimi-*`）：来自 [mekos2772/dsh-plugin-mimi](https://github.com/mekos2772/dsh-plugin-mimi)（提交 `12c369d`，**MIT** © 2026 milkuovo）；青梧把 256×384 WebP 帧缩至 160×240 并量化为 256 色 PNG（保留 Alpha），待机取 122 帧中的每隔 1 帧共 61 帧（166 ms/帧），挥手 / 害羞动作各等距采样 12 帧（130 ms/帧）。

### 从知意输入法复用的资产

| 资产 | 复用方式 |
| --- | --- |
| 上游拼音词库 (`pinyin.dict.db.zip`) | 构建期由 `scripts/build_dictionary.py` 清洗并补齐简拼，合并 `data/qingwu-extra.tsv`（1,504 条青梧品牌词与 AI / 开发工具 / 科技专用词）与全量词组补充 `data/qingwu-full.tsv.gz`，生成 1,911,189 条主索引与 1,906,400 条简拼索引，并为 15,850 个宽前缀写入 top-16 候选表 |
| 上游未标注词组（`code=100`） | 由 `scripts/generate_full_lexicon.py` 用 pypinyin 标注完整拼音后写入 `data/qingwu-full.tsv.gz`（9.0 MiB，随仓库提交；仅在重新生成该文件时需要 pypinyin），构建期直接合并 |
| 拼音 / 双拼方案 `schemas/*.schema.json` | 原样随包安装，运行时直接解析双拼映射 |
| 合法音节集合 (`spellings` 表) | 生成 `qingwu.syllables`，供音节切分使用 |
| `default.json` / `themes.json` / `punctuation.json` / 英文词表 | 原样随包安装 |
| 二进制词典的设计（定宽 POD + mmap + 前缀 / 简拼索引） | 按 `docs/dictionary.md` 的思路重新实现为自描述格式 |
| 组句、简拼、模糊音、自学习、中文标点、双拼的产品行为 | 按上游文档与 schema 实现 |

> ℹ️ **未移植**：Windows 版的 TSF/IMM 前端、命名管道 + IOCP、Direct2D 候选窗、Win32 设置程序、NSIS 安装器、WinHTTP/BCrypt 更新、DirectML 推理在本移植中**不复用**，分别由 Fcitx 插件、框架自带候选窗、`qingwu-config`、deb 包替代；Windows 版特有或依赖未公开组件的 Laya 上文推荐模型、离线翻译、语音输入、任务栏菜单、自动更新、备份迁移 GUI、IMM 兼容层也不在移植范围内。青梧另提供可关闭的本地 word bigram 通用搭配重排与整句记忆，与 Laya 模型无关。
