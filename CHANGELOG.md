# 更新日志

这里按版本记录面向用户的发布摘要。`.github/workflows/build-deb.yml` 会提取与标签
版本对应的章节，作为 GitHub Release 的“更新内容”。打标签前请先在本文件补上该
版本的摘要；缺失时工作流会退化为按提交列表生成。

## [Unreleased]

### 新增

- **纯鲸鱼娘（无键盘）14 款社区二创造型**：原生无键盘渲染分支（`qingwu_pet_set_pure_pet(const char*)` / `qingwu_pet_get_pure_pet()` / `qingwu_pet_set_kind(3)`，不进入 `.kurocat` 小猫系统、画面不含键盘或鼠标）替换为 14 款纯鲸鱼娘桌宠，按「4 种二创画风 + Mimi 10 套换装」分组：① **二创画风**：经典女仆「鲸鱼娘·沧海（经典女仆）」（`whale-classic`，复用 `data/pet/whale/` 的 MIT 精灵并程序绘制女仆袖、鲸尾、Live2D 视线、腮红与粒子）；连帽卫衣抱枕「鲸鱼娘·抱枕（连帽卫衣）」（`whale-pillow`，Er1c0v0 `dsh-whale-pet` 提交 `2e10c80`，画面 CC BY 4.0 / 代码 MIT，待机 / 眨眼 / 犯困 / 睡觉 / 惊醒 / 挥手 6 姿态，共 384×384 透明 PNG + 2 帧挥手）；像素动画「鲸鱼娘·像素（像素动画）」（`whale-pixel`，lhh010 BSD-3-Clause，经 GHSYES `dsh-whale-girl-pet` 提交 `1147bae` 收录，552×528 GIF 解码为 69×66 PNG 并以 4× 最近邻渲染，含待机 / 张望 / 喷水 / 思考 / 睡觉 / 醒来 / 挠痒 / 爱心 / 竖拇指，**排除含键盘的 `05-typing.gif`**）；手绘捧杯「鲸鱼娘·水彩（手绘捧杯）」（`whale-watercolor`，Gjs9178U `dsh-pet-indesktop` 提交 `2741aba`，BSD-3-Clause、画面带 OleapCrow 标记，只原样收录 `deepsea.png` 420×409 而不做 7 套换色）。② **Mimi 换装（10 套）**：`mekos2772/dsh-plugin-mimi`（提交 `12c369d`，MIT © 2026 milkuovo）的居家针织、学院制服、冬日围巾、雨天雨衣、晚安睡衣、夏日连衣裙、节日红裙、运动休闲、深海女仆、星夜披风（`mimi-knit-home` / `mimi-school-uniform` / `mimi-winter-scarf` / `mimi-rain-coat` / `mimi-pajama` / `mimi-summer-dress` / `mimi-festive-red` / `mimi-sporty` / `mimi-maid-blue` / `mimi-star-night`）；256×384 WebP 缩至 160×240 并量化为 256 色 PNG（保留 Alpha），待机 61 帧（166 ms/帧）+ 挥手 / 害羞各 12 帧（130 ms/帧）。共享状态机：呼吸 / 弹跳 / 歪头弹簧、随机眨眼、按键弹跳缩放、点击 / 摸头害羞（连续摸头转开心）、上屏开心跳起并冒爱心与星光、连续快速打字按与鲸鱼娘相同的 2.8 秒窗口累积热度并泛起腮红 / 进入开心表情、约 24 秒无输入打盹并飘出 Z；像素风待机时随机播放张望 / 喷水小动作；仍只响应青梧输入事件，绝不监听全局键盘。全部素材来源链接、提交哈希、许可原文、修改与排除说明见 `data/pet/pure/NOTICE.txt` 与各素材目录；`qingwu_pet_get_expression()` 返回 0–3，`qingwu_pet_get_skin_name()` 返回中文显示名，`qingwu_pet_pure_metrics()` 供测试；托盘嵌套菜单与桌宠右键菜单新增「纯鲸鱼娘（无键盘）」子菜单（4 种画风 + 「Mimi 换装（10 套）」嵌套子菜单），全平铺托盘「桌宠形象…」对话框按同名分组展示全部 14 项，`PET_PURE_SKINS` / `PURE_PETS` 与 `qingwu-pet --set-skin` 支持全部 14 个 id 及中英文别名（`canghai` / `pillow` / `pixel` / `watercolor` / `针织` / `制服` / `围巾` / `雨衣` / `睡衣` / `连衣裙` / `红裙` / `运动服` / `蓝女仆` / `披风` 等），`--check` 报告显示名与归一化 `pet_skin=`；仅手动启用，不覆盖 `qingwu-2027` 自动切换。`tools/pet_test.py` 覆盖 14 款目录与素材 / 许可证清单、像素排除键盘帧、纯渲染分支不调用配件渲染器校验、14 款独立空闲渲染、四表情、经典视线、按键弹跳、上屏 / 摸头 / 连续打字腮红与别名 / 隔离 HOME 的 `--set-skin` / `--check`，`tools/theme_follow_test.py` 覆盖托盘嵌套纯鲸鱼娘子菜单、Mimi 子菜单、全平铺分组对话框与别名归一化；README / README.en、演示页场景 3 桌宠轮播、14 款总览图与预览图同步更新。

- **开源桌宠「鲸鱼娘·大肥鱼」**：新增独立渲染分支（`qingwu_pet_set_whale()` / `qingwu_pet_set_kind(2)`，不进入 `.kurocat` 小猫系统），随包分发 `data/pet/whale/` 下 4 张 MIT 精灵（`notail_idle` / `notail_blink` / `notail_shy` / `notail_happy2`，由上游 WebP 无损转为 PNG）与 `LICENSE-MIT.txt` / `NOTICE.txt`：待机、中性眨眼合成、害羞与开心四表情；程序绘制女仆袖套、圆手与蓝色鲸尾，复用红金键盘与鼠标；眼睛跟随鼠标、打字时圆手敲键、右键键帽由鲸尾拍击并产生水波与水花粒子、连续快速打字按 2.8 秒窗口累积热度并泛起腮红 / 进入开心表情、上屏开心、点击 / 摸头害羞（连续摸头转开心）、空闲 4.5–7.2 秒随机眨眼；仍只响应青梧输入事件，不监听全局键盘，240×240 视口、拖动、缩放、暂停与 `~/.config/qingwu/pet.json` 位置 / 大小 / 形象配置保持不变。托盘嵌套菜单、全平铺「桌宠形象…」对话框与桌宠右键菜单加入「鲸鱼娘·大肥鱼」；`qingwu-pet --set-skin whale`（别名 `dafeiyu`）与 `--check` 报告显示名；鲸鱼娘仅手动启用，不覆盖 `qingwu-2027` 自动切换，保留 16 套开源小猫。上游署名链见 README / README.en 致谢与 `data/pet/whale/NOTICE.txt`（角色「溟月」原作上善无形、DeepSeek 女仆装 redesign ZipZipPipe、源动画素材 PC2005-cloud/dsh-pet、打包 QCYTSN/dsh-dafeiyu、实现与精灵 qianyiai/KuroCat）；`third_party/kurocat/NOTICE.txt` 记录 `CatRenderer.hpp` 暴露共享桌面配件绘制入口的本地改动。`tools/pet_test.py` 覆盖精灵加载、四表情、视线、上屏 / 摸头 / 右键甩尾 / 连续打字腮红、`--set-skin whale` / `dafeiyu`、配置与隔离 HOME 回归，`tools/theme_follow_test.py` 覆盖托盘嵌套菜单、全平铺形象对话框与别名归一化；演示页场景 3 桌宠轮播加入鲸鱼娘并更新 `docs/images/qingwu-pet-whale.png`、README / README.en 与预览资源。

- **桌宠可选开源小猫皮肤（16 套）**：托盘菜单（嵌套模式在「桌宠」下方新增「桌宠形象」子菜单，全平铺回退模式为「桌宠形象…」对话框，`sync_menu` 同步当前选择与标签）与桌宠右键菜单均加入「桌宠形象」切换项，除「自动（随输入法皮肤）」「梧小喵·黑猫」「梧小咪·青梧新岁」外，还可选择随包分发的 16 套 KuroCat 皮肤工坊社区小猫皮肤（芝麻酥、齐司礼、燕尾服奶牛猫、心动奶牛猫、拉普兰德、最屌的jiojio、白手套小黑猫、元咪、pink小咪、喜马拉雅猫、糯米团、蓝山双布偶猫、怪物猎人：旅人・伊卡鲁、Togawa Sakicat、星期日小不点猫猫、奶蛙，`data/pet/skins/*.kurocat` 与 `index.json`，作者与来源见 `data/pet/skins/NOTICE.txt` 和 README 文末致谢）。手动选择写入 `~/.config/qingwu/pet.json` 的 `skin` 键并暂停自动换装，选回「自动」后继续随 `qingwu-2027` 切换；新增 `qingwu-pet --set-skin <auto|black|mimi|id>`（经 `pet.sock` 的 `skin` 数据报实时切换），`--check` 增加 `pet_skin=`；渲染库新增 `qingwu_pet_set_skin_file(const char*)` / `qingwu_pet_get_skin_name()`，键盘沿用朱红红金方案；`tools/pet_test.py` 覆盖 16 套皮肤解析、手动选择与 socket 切换；演示页场景 3 轮播「梧小咪 / 糯米团 / pink小咪」并新增托盘「桌宠形象」行，README / README.en 与 `input/themes/tray` 截图同步更新。

- **青梧新岁桌宠「梧小咪·青梧新岁」**：当前输入法皮肤为 `qingwu-2027`「青梧新岁」时，桌宠自动切换为新的红金小猫「梧小咪」——在 KuroCat 官方 MIT 示例「曲线分区 · 胖橘白」（`skins/samples/curve-regions-demo.kurocat`）基础上重新配色并调整：朱红帽盖 + 奶白口鼻与大围脖（胸前整片奶白，头身过渡自然）、左耳朱红、右耳与尾尖鎏金、金色额纹与金色尾环、青玉色眼睛、暖色细描边，采用更圆润的胖猫体型参数（`bodyWidth 1.22`、`headScale 1.06`、`cheekFullness 1.12`）；键盘为朱红底座、红色键帽描边与红 Enter / Esc 键、金色滚轮，鼠标为红色；切回其它皮肤自动恢复经典黑猫「梧小喵」。`data/pet/qingwu-mimi.kurokb` 为青梧自有键盘皮肤，不靠手绘替代模型；位置 / 大小配置 `~/.config/qingwu/pet.json` 保持不变。`scripts/qingwu-pet --check` 增加 `theme=` / `skin=`，支持 `QINGWU_PET_THEME=default|newyear` 强制外观；`tools/pet_test.py` 覆盖皮肤识别、渲染切换与点击区刷新；README / README.en、演示页桌宠与 `docs/images/qingwu-pet.{png,webp}` 同步更新。

## [0.3.0] - 2027-01-01 · 青梧新岁

### 变更

- **2027 新岁限定皮肤与按键特效**：新增第 13 套 Fcitx 4 / Fcitx 5 皮肤 `qingwu-2027`「青梧新岁」——朱漆正红到深绛红渐变底、1px 金边与鎏金高亮，沿用统一的圆角玻璃面板、烘焙投影与实色首候选胶囊，不叠加花纹；托盘 / 对话框皮肤列表变为「默认 + 13 套青梧皮肤」共 14 项。配套新增 `qingwu-2027` 按键特效：`qingwu-tray` 在生效皮肤为 `qingwu-2027` 时按需启动独立 XWayland 子进程（`qingwu-tray --fx`，设置 `GDK_BACKEND=x11` 并通过 `fx.lock` 单实例与父进程存活检查退出），由它持有透明、点击穿透、不抢焦点且可精确定位的弹出层；此前在 Wayland 后端下托盘直接创建无父窗口 POPUP 会被 GDK 拒绝定位并刷 `temporary window without parent` 警告，现已彻底修复。Fcitx 4 / Fcitx 5 插件在青梧消费按键与上屏时向 `$XDG_RUNTIME_DIR/qingwu/fx.sock` 发送附带光标矩形的数据报（Fcitx 5 取 `InputContext::cursorRect()`，Fcitx 4 取 `FcitxInstanceGetWindowRect()`；现有桌宠事件通道与黑猫完全不变）；按键在光标附近弹起鎏金 / 朱红 / 云青 / 琥珀音符（`♪` / `♫` 矢量绘制，带柔光、弹跳、涟漪、旋转与淡出），上屏触发小烟花（主爆发 + 延迟星火层，含星芒、拖尾、光环与闪光，粒子上限 80、30fps 且仅在粒子存活期间重绘，空闲隐藏并停止定时器）；X11 客户端上报的宽度为 0 的光标矩形按有效插入光标处理（例如 ELF 2 上实测的 `325,254 0x50`），光标矩形真正缺失或越界时才回退到屏幕工作区角落并夹取到当前显示器。托盘菜单恢复原来的嵌套子菜单快捷切换（输入法、候选词个数、候选窗布局、双拼、模糊音、输入选项、备份与恢复、皮肤及浅 / 深色映射，另有顶层「2027 新岁特效」子菜单），并将 11 个功能开关收进「输入选项」子菜单以压缩主菜单高度——GNOME Shell 42 的 AppIndicator 在菜单过高时会让子菜单显示不全或直接消失（ubuntu/gnome-shell-extension-appindicator#350），紧凑后子菜单可在主菜单旁正常展开；同时新增自动适配：检测到 RK3588 开发板或工作区高度不足 720px 时自动切换为全平铺菜单，此时功能开关仍直接勾选、候选窗布局单击切换，仅候选个数 / 双拼 / 模糊音 / 皮肤与 2027 特效使用即时对话框，短语编辑 / 清理 / 导出 / 导入收进「词库与备份…」即时操作对话框（ELF 2 1920×1080 实测原 26 行平铺菜单会裁掉底部重启 / 退出，现为 23 行完整可见）；`qingwu-tray --check` 报告 `tray_menu=`，可用 `QINGWU_TRAY_MENU=flat|nested` 强制；`theme_effect` 配置键（默认 `both`）继续保留，旧配置无需迁移。新增 `tools/skin_fx_notify_test.cpp`、`tools/skin_fx_test.py` 覆盖通道协议、绘制与 gating 回归，`tools/backup_test.py` 覆盖 `theme_effect` 导出 / 合并 / 替换；README / README.en、安装后提示、演示页主题墙与截图同步更新（`docs/qingwu-ime-linux.html` 主题墙新增「青梧新岁」并改为 7 + 6 居中排布）。 最终发布前检查还修正了 Fcitx 4 配对光标提交路径重复发送桌宠 / 特效事件、特效模式设为 `off` 时仍启动覆盖子进程、多显示器下误用索引而非主屏对象、非系统 Python 缺少 cairo 时未切换系统解释器、特效子进程退出时重复关闭锁文件描述符、嵌套菜单的输入法 / 皮肤列表不随运行期变化刷新、手工编辑非法模糊音掩码会导致托盘刷新异常，以及文档中特效菜单位置说明；CI 安装 `gir1.2-appindicator3-0.1` 让 `skin_fx` / `theme_follow` 在容器中实际执行；本地与 ELF 2 隔离环境 `ctest` 均为 44/44 通过。

- **桌宠渲染与常驻开销优化**：KuroCat 渲染器（`third_party/kurocat/linux/src/CatRenderer.hpp`，MIT 署名与许可保持不变）在键盘绘制中按输出像素倍率预烘焙键帽静态图形的 A8 覆盖遮罩（斜壁底色、细 / 粗描边、顶面、高光、键帽字符与键下泛光），每帧改为 `cairo_mask_surface` 贴图；仅在轴对齐正向整数平移、`CAIRO_ANTIALIAS_BEST` 与 `OVER` 下启用，按下的键及翻转 / 旋转 / 分数平移 / 拖动等变换仍走原路径逐键绘制，键盘布局与可见字符变化时自动重建缓存。离线确定性渲染对比（180 / 240 / 300px 的静止、按下、跑马灯、指针与多种主题状态）最大 alpha 差 1/255，翻转与旋转状态逐像素一致。本地 x86 稳定帧渲染 300px 约 2.19 → 1.15 ms、240px 约 1.85 → 0.94 ms、180px 约 1.61 → 0.80 ms（约减半），三档首次建立遮罩仅多约 2–3 ms。`scripts/qingwu-pet` 同时改为只在即将绘制的帧采样鼠标（累计采样间隔用于速度计算，移动后仍会在下一计划帧唤醒到 30fps），输入点击区从每帧重建改为约 10 Hz 刷新并在表面 / 缩放变化时立即重建；本地 x86 X11 15 秒空闲剖析总 CPU 2.95 s（19.6%）→ 1.70 s（11.4%），其中渲染 2.10 → 1.13 s、鼠标查询 0.90 → 0.35 s、点击区更新 189 → 110 次。`tools/pet_test.py` 新增按帧采样与点击区节流回归；CI 构建依赖与 DEB 运行依赖补充 `python3-gi-cairo`（GTK 的 Cairo 区域接口需要该绑定，缺失时点击区更新会被静默跳过），隔离配置下 `ctest` 44/44 与桌宠测试通过，用户现有 `~/.config/qingwu/config.json` 未改动（ARM 设备当前离线，未计入本轮设备实测）。

- **GNOME Wayland 桌宠鼠标跟随修复**：GNOME Wayland 下 XWayland 的 `XQueryPointer` 只在指针位于 X11 窗口上时更新，指针移到原生 Wayland 窗口或桌面后会冻结，导致桌宠只响应按键、不跟随鼠标。`qingwu-pet` 现在优先通过随包附带的 GNOME Shell 扩展「青梧指针桥」（`data/gnome-shell-extension/qingwu-pointer@qingwu.ime`，D-Bus `org.qingwu.Pointer.GetPointer`）读取合成器真实全局指针；GNOME Wayland 首次运行时自动把匹配版本（GNOME 42–44 传统脚本 / 45+ ES 模块）的扩展安装到用户扩展目录并加入 `org.gnome.shell enabled-extensions`，需注销重新登录一次以加载扩展。扩展不可用或被用户禁用时仍回退到原有 Gdk/X11 查询，X11 会话（如 Orange Pi 5 的 XFCE/X11）行为不变。`qingwu-pet --check` 增加 `pointer=gnome-bridge|x11-gdk` 状态，`tools/pet_test.py` 覆盖桥接查询、窗口坐标换算、失败退避、扩展随包校验与扩展元数据/接口检查。

- **长输入组句热路径微优化**：在不改变候选文本、顺序与评分的前提下，基于飞凌 ELF 2（RK3588）同机 A/B 与本地回归继续压缩整句组句与精确查询开销：`compose_sentences()` 为每个位置快照束内 base（`last_word` / `context_word` / hash / score 与 Bloom 发送标记），新增 `BigramModel::score_hashed_prechecked()` 复用已通过的单字 Bloom 预检查；候选去重与插入位置改为无分支计数与签名位图，仅对签名命中的少量条目做文本比较，组句束在无 bigram 发送者且当前及后续命中确定无法进束时提前结束该码扫描；`compose_syllables()` 先解析全部音节再一次性预留结果；`ExactCacheSlot` 压缩为 40 字节（文本改为 32 位偏移）并复用单次查询的哈希与槽位发布首行，`exact_views_slow()` 内联缓存槽写入，槽数保持 16,384；`SentenceHypothesis` 短句文本改用 32 字节内联缓冲 `SentenceText`（不超过 24 字节保存在栈内，更长文本复用堆缓冲），减少束插入时的 `std::string` 堆操作；缩写组句 `relax_sentence_edge()` 同步复用预检查与无分支去重。ARM 同机三轮基准（ELF 2，`taskset -c 7`，优化前基线对比）默认全拼平均 10.83–10.93 → 9.82–9.84 µs、p95 37.1–37.4 → 34.13–34.42 µs、p99 42.6–43.2 → 37.92 µs，`--fuzzy 1023` 平均 57.23–57.35 → 50.86–51.18 µs、p95 313.5–313.8 → 271.25–273.0 µs、p99 543.9–544.2 → 470.47–475.42 µs；`SentenceText`、提前剪枝与缩写去重为 ELF 2 离线后追加的本地验证项，未计入上述 ARM 降幅（本地 x86 交替 10 轮 `SentenceText` 相对 `std::string` 默认平均 4.94 → 4.78 µs、模糊 1023 平均 24.71 → 23.50 µs）。隔离配置下本地 `ctest` 44/44 通过，`probe` 对 401 条输入在模糊 0 / 1023 下逐键候选文本、顺序与评分完全一致，`wmmtqgy` / `womenmtqgyba` / `wsyigexuesheng` 等缩写与混拼样本集合完全一致。

- **宽前缀 top-16 索引与长输入热路径优化**：主词典与简拼词典升级为自描述格式 v2（`QWDICT02`，`src/core/dict_format.h` / `scripts/build_dictionary.py`），在原有按编码排序的定宽索引与字符串区之后追加前缀段：对所有条目范围超过 128 条的宽前缀（主索引 10,913 个、简拼索引 4,937 个，共 15,850 个）预先按「词频降序、编码升序」保存 top-16 条目下标及前缀键；运行时二分查找前缀键后直接物化候选，窄前缀（范围不超过 128 条）以及 `limit > 16` 的调用仍走原有全区间堆扫描回退；`open()` 校验前缀段边界与表长度，查找和物化时再校验节点键偏移与条目下标。此前 `s` / `sh` / `zh` 等单键前缀每次按键都要扫描数万至十余万条索引（首键可达毫秒级），现降为约 1 µs；并列同频候选改为确定性的编码升序（同码再按文本升序）选择，最终输出仍按词频降序、文本升序、编码升序排列。对全部 64,529 个探测键逐一对比，`exact` / `has_prefix` / `has_code` / `longest_prefix_word` 以及 `limit=1/8/16/20` 前缀查询返回候选的词频序列完全一致；仅当同频并列跨过 top-k 边界时改为优先保留编码更靠前的词（不再依赖堆内任意顺序），零频长尾也按编码稳定选取。另将组句 DP 中每对候选重复计算的后缀量词桥接头（`bigram_bridge_head`）提到状态循环外只计算一次。`tools/engine_test.cpp` 新增宽前缀表与全区间扫描（`limit=8/16` 对比 `limit=17`）逐项一致、`sh → 是`、`zhong → 中` 回归。隔离环境 `ctest` 44/44、417 条 `qingwu-eval` 基线逐条无退步（总 top1 97.1%、top3 99.5%、top9 100%、MRR 0.983，首页候选构成审计与改动前完全一致）。同机固定核心交替运行 3 轮 `qingwu-bench`（新数据 vs 改动前二进制与旧数据）：默认 `--iterations 60` 平均按键延迟 312.5–346.4 → 108.3–112.4 µs，p50 166.3–174.2 → 37.0–38.8 µs，p95 1,332–1,683 → 377–401 µs，p99 2,183–2,616 → 510–538 µs，max 2.77–4.27 → 0.57–0.95 ms，峰值 RSS 59,008 → 48,256–48,384 KB；`--fuzzy 1023 --iterations 20` 平均 1,100.8–1,105.5 → 714.1–755.5 µs，p50 370.3–372.7 → 92.6–98.9 µs，p95 5,006–5,039 → 4,524–4,686 µs，p99 7,999–8,052 → 7,426–7,889 µs，max 8.54–9.95 → 8.01–9.93 ms，峰值 RSS 64,896 → 54,272 KB。两套构建产物随本次改动一并更新（主索引 72.8 MiB、简拼索引 53.9 MiB）。README / README.en 同步更新词典体积与回归说明。

## [0.2.1] - 2026-12-26

### 变更

- **arm64 官方安装包与构建验证**：GitHub Actions 新增 `ubuntu-24.04-arm` 原生 runner，与 amd64 一样为 Ubuntu 22.04 / 24.04 / 26.04 构建 Fcitx 5 `.deb` 并随 Release 发布（Ubuntu 20.04 仍仅提供 amd64）；本版本 Release 同时提供 4 个 amd64 与 3 个 arm64 安装包，已有 Release 可通过 `workflow_dispatch` 的 `release_tag`、临时 `vX.Y.Z-backfill` 标签或重新推送修正后的版本标签来重新构建，整体替换该 Release 的全部安装包并刷新发布说明，使 amd64 与 arm64 来自同一份源码。已在 Orange Pi 5 与飞凌 ELF 2（RK3588，Ubuntu 22.04 arm64，Fcitx 5.0.14）上完成原生 Release 构建、隔离环境 42/42 CTest、真实 Fcitx 5 + GTK3 会话测试（两套主题下输入 `nihao` 均正确上屏「你好」）与 `.deb` 打包验证，并在 ELF 2 上完成系统安装、启动 Fcitx 5 与青梧输入法实机打字验证。

- **会话测试脚本兼容 Fcitx 5.0.x**：`scripts/test-fcitx5-session.sh` 原先调用 Fcitx 5.0.14 不支持的 `fcitx5-remote --check`，在 Ubuntu 22.04 上会误报守护进程未启动；现改为检测守护进程存活并通过 `dbus-send` 查询 `org.fcitx.Fcitx5` 名称所有权（不触发 D-Bus 自动激活）。在 Orange Pi 5 与飞凌 ELF 2 上完成真实 Fcitx 5 + GTK3 会话验证：两套主题下键入 `nihao` 均正确上屏「你好」，候选窗正常渲染。

- **快捷键：应用快捷键放行与青梧组字快捷键**：空闲与组字时，常用应用快捷键 `Ctrl+C` / `Ctrl+V` / `Ctrl+X` / `Ctrl+A` / `Ctrl+S` / `Ctrl+F` 等原样交给应用，不被输入法消费；组字时新增青梧自有快捷键：`Ctrl+Z` 逐步撤销拼音编辑，`Ctrl+Y` / `Ctrl+Shift+Z` 重做，`Ctrl+,` / `Ctrl+.` 上一页 / 下一页（不插入标点），`Ctrl+Backspace` 清空未上屏拼音并关闭候选窗。拼音清空、上屏或取消后历史栈丢弃，`Ctrl+Z` 立即交还应用。快捷键为内置固定键位，未新增配置字段，不改变现有按键习惯，也不涉及全局键盘监听；`engine_regressions` 新增快捷键回归，`fcitx5_end_to_end` 在真实 Fcitx 5 插件内验证应用快捷键放行与组字快捷键（翻页、撤销 / 重做、清空），隔离环境 `ctest` 42/42 通过；README / README.en 与演示页同步更新。

- **专用词库扩充与网络梗清理**：`data/qingwu-extra.tsv` 从 41 条扩充到 1,504 条（308 条中文词条、1,196 条拉丁词条），删除网络梗与垃圾网络词 `显眼包`、`你说的对`、`泰裤辣`、`特种兵旅游`、`尊嘟假嘟`，补充词库只收录青梧品牌词和有长期意义的专用名词。新增覆盖 AI 模型 / 厂商与产品、编程语言与运行时、前端 / 后端框架、数据库 / 大数据与搜索、云原生 / DevOps、协议标准与安全、操作系统 / 桌面 / 浏览器、芯片与硬件、科技公司 / 云平台、数学算法与计算机科学术语，以及中文人工智能、系统与网络、现代硬件产业专用词；拉丁词条保持单个全小写 token、只进入全拼精确 / 前缀索引，汉字词条每字一音节并校验合法音节。构建期合并后主索引 1,909,940→1,911,189 条、简拼索引 1,906,333→1,906,400 条，零频 1,019,947→1,019,900（多字 981,991→981,944）、低频 1–999 共 643,781→643,729（多字 640,765→640,713）、≥1000 共 246,212→247,560；主索引 72.0 MiB、简拼索引 53.6 MiB。上游原库中个别同名词条仍保持极低频，不再由补充词库抬高。隔离环境重跑 417 条 `qingwu-eval` 基线逐条无退步（总 top1 97.1%、top3 99.5%、top9 100%、MRR 0.983；整句 192 条 top1 96.4%、top3 100%、top9 100%），`ctest` 42/42 通过；`tools/engine_test.cpp` 新增 `deepseek → DeepSeek`、`python → Python`、`jushenzhineng → 具身智能`、`zhipuqingyan → 智谱清言` 首选回归。README / README.en 与演示页同步更新。

- **离线排序 v3.1：bigram 单字同音救援、通用搭配扩充与已知限制转正**：`data/qingwu-bigrams.tsv` 从 507 条扩充到 517 条人工整理的通用常用搭配，新增 `很多 → 词/词语/句子/汉字/例子/选择/收获/挑战`、`所愿 → 皆`、`皆 → 成真`（通用修饰与祝愿搭配，未由评测语料派生）。`BigramModel` 新增只针对单字目标的反向索引（`incoming_single_` / `single_char_sources_` 及 `has_single_char_transition` / `has_transition_from_any` 查询）；`compose_sentences()` 在保持每个单音节跨度常规词频前 4 个选项不变的前提下，仅当当前束中已活跃的上一词（含跨量词桥接词）存在指向该单字的搭配时，才从最多 64 个同音候选中接回排在前 4 之外的低频单字（`所愿 → 皆 → 成真` 使 `yuannisuoyuanjiechengzhen → 愿你所愿皆成真`；`很多 → 词` 使 `zhegecikuliyouhenduoci → 这个词库里有很多词`）。同音救援只对原始拼写变体启用，模糊音变体仍走常规 top4 扫描，反向索引只收录单字目标，避免拖慢普通全拼、前缀补全与模糊音。原先两条已知限制从 `tests/eval_known_limits.tsv` 转入 `tests/eval_cases.tsv`（415→417 条），`tests/eval_baseline.tsv` 同步追加，`eval_known_limits.tsv` 仅保留简拼词频歧义 `dsj`（`大数据` 当前第 8，首选仍为 `电视剧`）。`tools/engine_test.cpp` 新增单字反向索引 / 单字目标判定 API 回归与两条自然句首选、关闭 bigram 不再首选的回归。隔离环境 `ctest` 42/42 通过；417 条评测基线逐条无退步：总 top1 97.1%、top3 99.5%、top9 100%、MRR 0.983（整句 192 条 top1 96.4%、top3 100%、top9 100%）；`qingwu-bench --iterations 60` 同机实测普通全拼平均约 315–323µs、`--fuzzy 1023` 平均约 1123–1142µs，与改动前同机基线波动基本持平（普通全拼 p50 167–170µs、模糊 p50 379–385µs）。README / README.en 与演示页同步更新。

- **简拼 / 混拼整句组句（统一缩写 DP）**：非全拼前缀且不含显式 `'` 的完整编码现在由统一缩写组句 DP 处理，同时生成多字简拼词边（按首字母索引，词字数等于消耗字母数）与完整音节词典词边，共用全拼组句的词频、完整编码词组、句末语气词、word bigram（含跨量词桥接）与去重规则，并按实际消耗的输入字母数统一归一化评分；缩写层评分位于精确词 / 前缀 / 简拼索引之下（`7.5e9 - i`），不会挤掉已有精确词。纯简拼可组多词句：`wmmtqgy` → 「我们明天去公园」、`wmmtqgyba` → 「我们明天去公园吧」、`wmdgsh` → 「我们的故事会」、`zhrmghgcl` → 「中华人民共和国成立」、`nmtqgy` → 「你明天去公园」、`bjdxjsjxy` → 「北京大学计算机学院」；混拼可组全音节与首字母混合句：`womenmtqgy` → 「我们明天去公园」、`womenmtqgyba` → 「我们明天去公园吧」、`womenyiqiqugy` → 「我们一起去公园」、`wsyigexuesheng` → 「我是一个学生」。`enable_sentence` 控制组句总开关，纯简拼组句受 `enable_initials` 控制，混拼组句受 `enable_mixed` 控制，`enable_mixed=0` 时纯简拼仍可组句、`enable_initials=0` 时混拼整句仍可用；完整全拼、未输完的普通全拼前缀（`is_pinyin_prefix`）、双拼、显式 `'` 分隔与 `v` 快捷模式不进入缩写组句。`data/qingwu-bigrams.tsv` 从 498 条扩充到 507 条人工整理的通用常用搭配（新增 `我/你/他/她/我们/你们 → 明天`、`故事 → 会`、`计算机 → 学院`、`中华人民共和国 → 成立`，未由评测语料派生）；`engine_regressions` 新增纯简拼 / 混拼整句、开关组合、`enable_sentence` 与关闭 bigram 回落「我们的故事或」回归，`ctest` 42/42 通过，415 条评测基线逐条无退步（总 top1 97.1%、top3 99.5%、top9 100%、MRR 0.983），词库规模保持 1,909,940 条。README / README.en 与演示页同步更新。

- **混拼拼音**：新增独立配置 `enable_mixed`（默认开启），支持同一编码中完整音节与首字母混输：`wsyige` → 「我是一个」、`wshi` → 「我是」、`wzenm` → 「我怎么」、`xianzc` → 「现在才」。引擎在 `PinyinTable` 中增加合法音节判断与按首字母索引的音节表，在 `Dictionary` 中增加前缀存在性探测，`Engine::mixed_pinyin_candidates()` 将查询切分为完整音节与单字母首字母（要求两者同时出现），在节点与候选码上限约束下展开为完整拼音并用词典前缀剪枝后查主词典，按词频排序并以与前缀补全同层的评分并入候选；完整全拼与未输完的普通全拼前缀（`is_pinyin_prefix`）以及纯首字母简拼不进入混拼路径，显式 `'` 分隔、双拼与 `v` 快捷模式互不干扰，`enable_mixed` 与 `enable_initials` 独立且可热加载。同步 `qingwu-config`（帮助、`DEFAULTS`、校验）、`qingwu-tray` 菜单与备份导出 / 合并 / 替换 / 非布尔值校验。`engine_regressions` 新增混拼与开关 / 冲突回归，`config_backup` 覆盖 `enable_mixed`，新增 CTest `dictionary_mixed`（`ctest` 总计 42 项）；415 条评测基线逐条无退步（总 top1 97.1%、top3 99.5%、top9 100%、MRR 0.983），词库规模保持 1,909,940 条，未新增词库或外部数据。README / README.en 与演示页同步更新。

- **离线排序 v3：跨量词 bigram 桥接、通用搭配扩充与现代词频校正**：`data/qingwu-bigrams.tsv` 从 271 条扩充到 498 条人工整理的通用常用搭配（含 `放 在`、`在 包里`、`的 菜`、`每天 练习`、`半个 小时`、`收到 了` 等），未由评测语料派生；`src/core/engine.cpp` 的组句动态规划新增跨短数量短语桥接：遇到「一杯 / 一碗 / 一瓶 / 一本 / 一下 / 半个」等完整多字数量短语（独立成词，或作为「喝一杯」的后缀附着在前词上）时，将前后实词之间的 word bigram 继续用于转移加分，例如 `woxiangheyibeikafei` 可用 `喝 → 咖啡` 把「我想喝一杯咖啡」从第 6 名提升到第 1；桥接列表只含完整多字数量短语，不把 `个` / `年` / `天` 等单字当作跳板，避免把 `这/个/是` 借用 `这 是` 等错配，未收录词对仍加 0 分。`data/qingwu-extra.tsv` 新增 8 条现代科技词频补充（`大数据`、`人工智能`、`机器学习`、`云计算`、`区块链`、`深度学习`、`物联网`、`数据科学`）。415 条评测基线在隔离环境重跑并刷新后逐条无退步：总 top1 95.7%→97.1%、top3 98.8%→99.5%、top9 100%、MRR 0.974→0.983（整句 top1 93.7%→96.3%、top3 100%、top9 100%、MRR 0.980；word 100%、initials 97.4%、prefix 97.7%、conflict 97.1%、lowfreq 85.7% / top3 100%）；除 `woxiangheyibeikafei` 外，`zhejiacantingdecaihenhaochi`、`wofangzaibaolile`、`meitianlianxibangexiaoshi`、`woyijingshoudaole` 与简拼 `jqxx`（`机器学习`）也从第 2–4 名升至第 1，`tests/eval_baseline.tsv` 同步刷新以锁定改善。`tools/engine_test.cpp` 同步更新 `woxiangheyibeikafei` 断言（启用 bigram 第 1、关闭第 6），并新增单字量词 `年` 不桥接与现代词频 `jqxx` 首选 `机器学习` 回归；`tests/eval_known_limits.tsv` 的 3 条已知限制说明更新为最新实际结果（`大数据` 第 8、仍未首选），`ctest` 41/41 通过。词库规模保持 1,909,940 条。
- **模糊音与整句组句性能优化**：针对开启全部模糊音时长输入延迟升高的问题，保持候选文本、顺序与评分完全不变做了三方面优化——词典精确查询新增有界（4096 条）索引记忆，重复编码不再反复二分查找，且只有命中时才构造候选向量与文本；音节表改用哈希集合，逐键组句的精确匹配路径跳过未进束候选的字符串拼接与重复排序（束内有序插入，保留同分先后关系）；整句候选按 `kMaxCandidates` 余量提前停止生成后续模糊变体的 DP / 逐音节兜底，零频过滤就地复用向量，句子去重改用哈希集合。`qingwu-bench` 新增 `--fuzzy MASK`（0–1023）复测参数与 CTest `bench_fuzzy_smoke`（总计 41 项），`engine_regressions` 增加重复精确查询与索引记忆淘汰回归。本地同机 `qingwu-bench --iterations 20`：默认配置平均按键延迟 79.06 → 55.28 µs、p99 488.77 → 471.11 µs；`--fuzzy 1023` 平均 453.81 → 162.72 µs、p50 103.85 → 56.08 µs、p95 2967.78 → 836.99 µs、p99 5296.35 → 1005.83 µs、max 5774.80 → 1230.94 µs。随机与评测输入逐字候选对比、415 条评测基线均无变化。
- **桌面托盘、对话框与系统深浅色跟随实机修复**：托盘菜单改为全平铺结构（GNOME 顶栏 AppIndicator 扩展不支持嵌套子菜单），多选项改为顶层菜单项 + 即时生效的单选 / 复选对话框（点选即写配置并热加载，没有确定按钮，只有「关闭」）；「输入法」对话框只列出已启用输入法（过滤 `keyboard-*`），中英文切换由「中 / 英切换」完成。Fcitx 5 下托盘首次启动自动通过 `Controller1.SetAddonsState` 禁用 `notificationitem`（写入 `[Behavior/DisabledAddons]`）并重启一次，同时在启动 / 重启 / `--setup` 后短延迟批量 `XUnmapWindow` 隐藏 classic-ui 的 XEmbed 回退窗 `Fcitx5 Tray Window` 并每 2 秒轮询兜底，系统托盘只保留一个青梧「凤羽」图标、不再与 Fcitx 自带托盘重复；接管状态记录在 `~/.config/qingwu/tray-takeover.json`。`--setup` / `--undo-setup` 改为走同一 `SetAddonsState` 路径并清理旧版无效的用户级覆盖文件；GNOME 顶栏菜单夺走焦点导致 fcitx `State=0` 时，「中 / 英切换」会等焦点回到应用后再切换。对话框按鼠标所在显示器（否则主屏）工作区限高限宽，X11 map 后再次夹取居中；正文使用占位滚动条（小屏 1024×600 下 13 项皮肤可滚动到底并点选最后一项），底部按钮固定在滚动区外；文件选择框默认 900×600 并修正 `get_size()` 兜底避免被压成 360×360；消息 / 确认框与诊断信息框使用可滚动正文 + 固定按钮。深浅色跟随改为 portal → GNOME `color-scheme` 显式值 → `Gtk.Settings` 实际主题名 / `prefer-dark`（含 XFCE xfconf `/Net/ThemeName`）→ GNOME `gtk-theme` 回退，GNOME `default` 不再误判为浅色，未知时保持当前；皮肤对话框提供「默认 + 12 套青梧皮肤」共 13 项、跟随开关与浅 / 深映射下拉，每 5 秒轮询，手动选皮肤取消跟随。已在 Orange Pi 5（XFCE/X11）与飞凌 ELF 2（GNOME/X11，1920×1080 + 1024×600 双屏）完成真实桌面 E2E：单 SNI / 无 Fcitx SNI、XEmbed unmapped、真实鼠标点击顶栏图标与切换中英、平铺 16 项菜单、双屏全部对话框与导出 / 导入文件选择框几何、导出 / 导入（无后缀自动补 `.json`）、清理用户词库确认 / 取消 / 清空、GNOME / XFCE 深浅色跟随与手动取消、真实打字 / 标点直接上屏 / CapsLock / `=` 翻页 / 横竖排候选窗；`tools/theme_follow_test.py` 覆盖主题跟随判断与报告，测试后已恢复两台设备原始配置与 Fcitx 5 profile。README / README.en、安装后提示与演示页同步更新。

## [0.2.0] - 2026-12-24

### 变更

- **桌面体验与发布准备（P7）**：`qingwu-tray` 菜单新增「清理用户词库…」与「诊断信息…」。清理前二次确认，经 `qingwu-config --clear-user` 暂存清空 `user.tsv`（自定义短语与整句记忆不受影响），并由托盘显式触发热加载；诊断信息复用 `--check` 的无界面报告（框架 / 当前 IM 与状态 / Fcitx 5 托盘接管状态 / 配置 JSON / 皮肤与跟随设置 / 图标 / 依赖），在对话框中展示并可一键复制。`theme_follow` 测试补充 `check_report` 与清理词库成功 / 失败 / 缺少工具的回归。新增 CTest `theme_audit`（总计 40 项），以只读方式审计 12 套 Fcitx 4 皮肤与 Fcitx 5 主题：中英文名称与描述、UTF-8 无 BOM、`RespectDPI` / `ScaleWithDPI`、9-patch 边距与 `ShadowPad + PanelRadius` / 胶囊圆角 / `ContentMargin` 几何一致，以及文本对比度——Fcitx 5 正文、拼音与首候选胶囊最低分别为 10.45、4.52、5.12，Fcitx 4 输入文字与提示均 ≥ 4.5；主题视觉未改动。项目版本更新至 `0.2.0`。新增 `.github/ISSUE_TEMPLATE/`（中文问题反馈表单，含版本、发行版、Fcitx 版本、`qingwu-tray --check`、`qingwu-config --show`、复现步骤、日志与隐私提醒；功能建议；引导链接）。处理器架构说明：当前 CI 与官方 `.deb` 仅 amd64；源码与打包脚本使用 `CMAKE_LIBRARY_ARCHITECTURE` / `dpkg --print-architecture` 等宿主架构信息，可在 arm64 主机原生构建，但尚未纳入 CI，暂不提供 arm64 官方安装包。README / README.en、演示页与截图同步更新。
- **离线排序 v2：整句记忆与轻量 word bigram 重排（P6）**：新增独立配置 `enable_memory`（默认开启）与 `enable_bigram`（默认开启），并同步 `qingwu-config`、`qingwu-tray`、备份导入导出与引擎热加载。整句记忆：完整输入拼音并选择组句候选上屏后，按规范编码把「编码<TAB>文字<TAB>次数」写入 `~/.local/share/qingwu/memory.tsv`；下次同编码以注释「记」优先展示（评分 `9.9e9 + count`，高于普通精确词 `9e9`、低于自定义短语 `10e9 + 2`），重复选择会累加次数。记忆上限为每编码 5 条、全局 5000 个编码，加载或新增超限时按总次数淘汰最弱编码桶（同次数按编码稳定决胜）；只记录完整输入的组句层候选（`句` / `记`），快捷工具 / 日期 / 计算器、自定义短语与部分选词不写入；空缓存不创建空文件；繁体模式下保存简体原文，预览与上屏再按当前设置转换，关闭 `enable_memory` 后既不显示也不记录。离线上下文重排：新增 `BigramModel` 解析 `data/qingwu-bigrams.tsv`（`前词<TAB>后词<TAB>权重`，跳过 UTF-8 BOM 与非法行、重复词对取较大权重、上限 200000 对），随包附带 271 条人工整理的通用常用搭配（代词与动词、虚词、日常动作、处所、祝福语等，非由评测语料生成）；组句动态规划在相邻词之间加入 `1.2 × log10(1+权重)` 转移加分，未收录词对加分为 0，不参与精确匹配 / 前缀补全 / 简拼，表缺失、为空或损坏时自动忽略坏行或退回纯词频模型，关闭 `enable_bigram` 热加载回退。`data/qingwu-bigrams.tsv` 随 CMake 复制到构建数据目录并安装到 `/usr/share/qingwu/data`。默认开启 bigram 后，415 条评测基线保持总 top1 95.7%、top3 98.8%、top9 100%、MRR 0.974（整句 top1 93.7%），逐条名次无任何退步，`woxiangheyibeikafei`（我想喝一杯咖啡）从第 6 名提升到第 4 名；`tests/eval_known_limits.tsv` 的已知歧义样本仍单独保留、不计入门禁。`engine_regressions` 新增 bigram 解析（BOM / 坏行 / 重复 / 缺表）与开关热重载、整句记忆（命中 / 落盘 / 重载 / 自增 / 关闭不写盘 / 繁体存简体并转换预览 / 5000 编码上限裁剪与最弱淘汰）回归，`config_backup` 覆盖 `enable_memory` / `enable_bigram` 的导出、合并、替换与非布尔值拒绝；`ctest` 39/39 通过，Debug + ASan/UBSan 关键测试通过，用户现有 `~/.config/qingwu/config.json` 未被修改。
- **可复现评测扩充、基线与候选治理（P5）**：`tests/eval_cases.tsv` 从 P4 的 105 条扩充到 415 条（94 条全拼词、190 条自然整句、39 条简拼、43 条前缀补全、35 条冲突、14 条低频/零频保留），保留原有 105 条并新增日常词与自然句；拼音按自然读音校正（`密码错误请重试` 的 `重试` 为 `chongshi`、`长江是中国最长的河流` 的 `最长` 为 `zuichang`，西安等用 `'` 显式分隔）；纯词频模型仍有歧义的 `zhegecikuliyouhenduoci`、`yuannisuoyuanjiechengzhen` 与简拼 `dsj` 单独放在 `tests/eval_known_limits.tsv` 不参与门禁；对已知存在同音或分词歧义的 top1 用例，在 note 中如实标注当前首选与预期名次。`qingwu-eval` 新增 `--baseline` / `--write-baseline`（逐条比较名次，任一条变差或缺失即失败）、`--json`（机器可读报告）与 `--min-top1-category 分类=比例`（分类下限），仓库随附 `tests/eval_baseline.tsv`；CTest `lexicon_eval` 要求全部目标进入前 9、任一条名次不退步、总 top1 ≥ 95%、整句 top1 ≥ 93%，并写出 `eval_report.json`。当前 415 条实测：总 top1 95.7%、top3 98.8%、top9 100%、MRR 0.974（整句 top1 93.7%、top3 98.4%、top9 100%；全拼词 top1 100%；简拼 top1 94.9%；前缀 top1 97.7%；冲突 top1 97.1%；低频保留组 top1 85.7%、top9 100%）。词库规模保持 1,909,940 条（零频 1,019,947，其中多字 981,991；低频 1–999 共 643,781，其中多字 640,765；≥1000 共 246,212）；415 条语料的首页 3,561 个候选槽位中高频 1,771、低频 304、零频 34、句内合成 1,452，零频多字条目共 31 槽（25 个用例）；在原 105 条语料上零频多字首页槽位从 26 降到 15，总 top1 / top3 / top9 / MRR 保持 97.1% / 99.0% / 100% / 0.981。
- **候选层级排序、零频治理与显式分词组句（P5）**：同码存在正频词时，零频多字变体在精确层最多保留 2 条、前缀层与简拼层不保留；同码没有正频词时原样保留，确保 `zuonvrennan → 做女人难` 等零频整词仍可查。首页候选按层级评分重排：正频完整编码 `9e9 + freq`、正频前缀/简拼 `8e9 + freq`、词频 DP 整句 `7.5e9 - i`、逐音节兜底 `7.4e9`、零频多字精确/前缀 `7.3e9`、单字 `6e9`；修复前缀补全被组句压制（`beijingdaxu → 北京大学`、`zhongguokexueyua → 中国科学院`、`shijiehepin → 世界和平`），同时保持 `nishishui → 你是谁` 与 `mingtiandeshi` 中 `明天的是` / `明天的事` 的先后顺序。DP 组句保留候选从 4 增至 12（beam 宽度 8），整句精确扫描上限从 16 增至 64；输入中的 `'` 作为显式音节边界参与组句编辑距离，修复 `woxiangquxi'anlvyou → 我想去西安旅游`、`xi'anyouhenduolishiyiji → 西安有很多历史遗迹`。
- **稳定性与回归覆盖（P5）**：`engine_regressions` 补充前缀/全拼层级、零频候选治理与整词保留、`'` 整句分词、截断与全零词典头拒绝（fail closed）用例；新增 `qingwu-bench` 轻量探针（初始化耗时、按键延迟 avg/p50/p95/p99/max、峰值 RSS）及 CTest `bench_smoke` 冒烟测试。Debug + AddressSanitizer/UndefinedBehaviorSanitizer 构建通过词典、引擎、评测与 Fcitx5 前端相关测试（GTK/Python 桌宠测试 `pet_ui` 未在该 sanitizer 构建下运行）。
- **按词频动态规划组句与可复现排序评测（P4）**：整句组句从贪心最长前缀改为按词频打分的动态规划，遍历全部可达音节边界，只接受纯汉字且字数与音节数一致的词条；正频词按 `log10(1+freq) + 9.5 × (音节数-1)` 评分，完整编码整词与句末单音节语气词（`吧` / `吗` / `呢` 等）获得小加成。零频补充词仍保留精确整词检索，可作完整编码兜底（`zuonvrennan → 做女人难`），但不再参与句内拼接，避免「明天的事 + 接」这类零频长词劫持整句；输入本身是完整编码词时只保留首选整句，不让额外切分把精确同音词挤出第一页。新增 `qingwu-eval` 与版本化语料 `tests/eval_cases.tsv` 初版（105 条）。P4 阶段 105 条语料相对基线 `cc67f7c` 的总 top1 从 94.3% 升至 97.1%，top3 从 95.2% 升至 99.0%，top9 从 96.2% 升至 100%，MRR 从 0.949 升至 0.981（整句 top1 92.9% → 97.6%，低频组 top9 75% → 100%）；P5 保留这 105 条并扩充到 415 条，改以新的逐条名次基线守护。
- **本地工具箱与以词定字**：全拼模式下沿用 `v` 快捷码新增四类纯本地工具——`vjs`（别名 `vcalc`）接算式实时求值，支持 `+ - * / ^ % ( )`、小数与括号（`^` 右结合、`%` 为后缀百分比，除零或格式错误不显示候选；计算器内 `-` / `=` 作为运算符而不翻页，`=` 直接上屏，空格选候选，UUID 候选也可用数字选择）；`vrmb` 将金额转为人民币大写（最多 12 位整数、2 位小数，`vrmb1234.56 → 壹仟贰佰叁拾肆元伍角陆分`）；`vuni` 将十六进制码位转为字符（支持 `0x` / `u+` 前缀，拒绝代理区、控制字符与超范围码位，`vuni4e2d → 中`）；`vuuid` 生成随机 UUID v4。以上结果均不写入用户词频，双拼下停用；Fcitx 4 / Fcitx 5 前端仅在计算器激活时把 `-` / `=` 作为字符送入引擎，退出后仍保留翻页行为。另新增以词定字：输入拼音出现多字中文候选后，按 `[` 取当前页首选词首字、按 `]` 取末字（`nihao[ → 你`、`nihao] → 好`），单字候选仍按成对标点处理，繁体模式下先按词组转换再取字（`toufa] → 髮`）。
- **繁体中文输出**：新增独立配置 `traditional`（默认关闭，托盘菜单可勾选「繁体中文」，也可用 `qingwu-config --set traditional 1` 或备份导入开启）。开启后候选预览与上屏文本统一按 OpenCC 简转繁规则转换，词组优先于单字（`头发→頭髮`、`发展→發展`、`软件→軟件`、`周日→週日`），英文、标点、Emoji 与未映射字符原样保留；候选排序、去重与用户词频学习仍按简体记录，自定义短语模板先展开再转换。转换数据来自随包附带的 OpenCC 1.1.3 `STCharacters` / `STPhrases` 映射（Apache-2.0，见 `vendor/licenses/data/OpenCC-Apache-2.0.txt` 与 `THIRD_PARTY_NOTICES.txt`），不依赖系统安装 OpenCC 库；`qingwu-config` / 备份校验 / 托盘菜单 / 热加载均已同步，切换开关无需重启。
- **数字选词与快捷模式边界修正**：数字键只选择当前页实际显示的候选；最后一页候选不足，或 `page_size` 不足 10 时按 `0` 等越界数字，会保留当前拼音与候选，不再把原始编码连同数字一起上屏（`page_size=10` 时 `0` 正常选择第 10 项）。快捷模式只对内置快捷码或分类的前缀（`v`、`v1`–`v9`、`vrq`、`vzt`、`vsj`、`vxq` 等）生效，`vip` 这类 `v` 开头编码不再被空候选劫持，可继续作为自定义短语触发；`vni` 等无效快捷码回落到普通管线并在空格时原样上屏。真实 Fcitx 5 端到端测试补充了越界数字保留组合的回归。
- **音节切分与模糊音补全**：`PinyinTable::split()` 在末尾还有未输完整的音节时保留前面已完整的音节（`nih` → `ni` + `h`、`zhongg` → `zhong` + `g`），未输完时也能继续给出首音节单字的部分选择候选；模糊音改为先按音节切分再生成每个音节的全部组合（`sisi` 在 `s/sh` 下得到 `sisi` / `sishi` / `shisi` / `shishi`），声母规则按整体处理 `zh` / `ch` / `sh`、`n/l` 只改声母、`an/ang` 等只改韵母，不再产生 `zhh` / `zhol` 之类跨位替换，并保持原拼写排在首位、变体总数有界。
- **模糊音扩容与韵母规则修正**：新增 `f_h`（f/h）、`ian_iang`（ian/iang）、`uan_uang`（uan/uang）三组，共 10 组可选，`fuzzy` 掩码范围扩至 `0–1023`；`qingwu-config` 支持新组名并校验 `0..1023`，`qingwu-tray` 菜单同步为 10 组复选，备份导入同样拒绝越界掩码。模糊音改为按音节拆分声母 / 韵母后分别套用规则，韵母规则整段匹配，修复 `an/ang` 误把 `jiang` 改成 `jian`、`guang` 改成 `guan` 的问题；未输完的尾音节只套声母规则，同音节内声母与韵母变体可组合，变体上限提高到 24。
- **用户词库管理**：`qingwu-config` 新增 `--list-user`（按选中次数列出已学习词条）、`--remove-user 词语` 与 `--clear-user`，误选的词不用再手工编辑 `user.tsv`。移除、清空与 `--import` 的改动暂存到 `user.import.tsv`，写完会通知运行中的输入法热加载：引擎收到重载后立即应用到内存词频、落盘 `user.tsv` 并删除暂存文件；未运行时则在下次启动时应用，避免运行中的旧引擎退出时用内存旧表覆盖。`--remove-user` 只追加 `#remove` 增量指令，热加载时保留当前会话中其他词尚未保存的学习计数；`--clear-user` 与 `--import --replace` 使用 `#replace` 权威快照；暂存文件按行顺序重放，移除后再合并导入可恢复词条。`--show` / `--list-user` / `--export` 会按顺序应用暂存指令，重启前即可确认结果。
- **快捷符号 / 日期模式**：全拼模式下以 `v` 开头触发内置快捷表——`v1`–`v9` 分类列出中文标点、括号、数学符号、箭头图形、序号与单位、常用标记、希腊字母、制表符与方块、常用 Emoji，也可按数字选词与翻页；`vrq` 日期、`vrqcn` 中文日期、`vsj` 时间、`vrqsj` 日期时间、`vxq` 星期、`vn` / `vy` / `vd` 年月日，以及 `vzt` 昨天、`vjt` 今天、`vmt` 明天、`vht` 后天、`vqt` 前天（本地日期，按 `YYYY-MM-DD` 输出），空格或数字选取即提交，结果不写入用户词频。双拼方案占用 `v` 键，因此双拼下自动停用。
- **中文标点成对处理**：新增 `paired_punctuation`（默认开启，托盘菜单可勾选、`qingwu-config --set paired_punctuation 0` 可关闭）。输入 `(`、`[`、`{`、`<` 或单双引号时成对插入对应中文标点并把光标回移到中部；随后按匹配的右半键或引号直接右移跳过已存在的闭合符号，不重复输入，支持括号嵌套。Fcitx 5 与 Fcitx 4 前端均实现提交后的 `Left` / `Right` 光标回移；关闭中文标点或该选项后恢复普通标点映射。
- **测试补强**：新增 `quick_symbols`（`v1` 符号分类与数字选词）、`paired_punctuation`（成对提交与匹配跳过）、`fuzzy_z_zh` / `fuzzy_f_h` / `fuzzy_ian_iang` / `fuzzy_uan_uang`（模糊音）用例；`engine_regressions` 覆盖 `v6`–`v9` 分类、Emoji 翻页、相对日期、数字选词边界与 10 组模糊音变体（声母 / 韵母分拆、整韵母匹配、尾部仅声母、24 条上限）；`fcitx5_end_to_end` 扩到真实插件内验证快捷符号（含 `v7` 希腊字母与 `v9` Emoji）、本地工具箱（计算器 `-` / `=` 按键映射与退出后翻页、人民币大写、Unicode、UUID）、以词定字、成对括号、双拼与模糊音（含 f/h、ian/iang、uan/uang）热切换、繁体输出热切换（候选列表与提交）、暂存用户词库热加载；新增 `quick_toolbox_calc` / `quick_toolbox_rmb` / `quick_toolbox_unicode` / `word_char_extract` 与 `traditional_output` / `traditional_phrase` 用例，`engine_regressions` 覆盖本地工具箱边界与以词定字、繁体词组优先转换、非中文保留、短语模板先展开后转换、词频仍按简体保存与热切换；`config_backup` 覆盖 `paired_punctuation`、`traditional` 与 10 位模糊音掩码的导出 / 导入及越界 / 非布尔值拒绝，`user_dict` 覆盖词库管理、`#remove` 增量移除及移除后合并导入顺序重放；README / README.en 测试覆盖表补齐 `user_dict` 等行。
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
- **12 套候选窗主题统一重做**：面板改为干净的圆角玻璃质感（烘焙投影、1px
  主题色描边、顶部微高光），首候选改为实色胶囊高亮并自动选取可读字色；
  背景移除会被 9-patch 拉伸的键帽/猫爪、星点/天际线、蕨叶与花瓣纹样，
  四套概念主题只保留配色（键猫保留原创 22px 猫头 logo）。同步修正
  Fcitx 4 的 9-patch 边距与翻页箭头位置、Fcitx 5 翻页箭头的点击区，以及
  `HighlightBackgroundColor` 在拼音音节后留下色块的问题。
- **修复 Fcitx 5 候选窗匹配不到鼠标翻页**：点击翻页箭头或滚动滚轮此前
  无效，只能靠键盘翻页选到第二页的单字（例如「bi」的「臂」）。候选列表
  现在持有完整候选并按绝对索引选词，同时把列表当前页回写引擎，鼠标
  翻页、滚轮、数字键与空格选词保持一致。
- **字库全量扩充与补齐**：构建脚本不再按 `freq >= 100` 丢弃低频多字词，也
  不再因 `meaningful()` 只认 U+4E00–U+9FFF 而误删 CJK 扩展区（含 `〇` 与扩展
  A/B 等）生僻字；同时从单字全拼补齐上游 `spellings` 漏掉的 6 个合法音节
  （`rua` / `cei` / `fiao` / `biang` / `nia` / `nun`，共 418 个）。新增
  `data/qingwu-extra.tsv` 补充青梧品牌词与现代词（`青梧`、`青梧输入法`、
  `青梧桌面`、`梧小喵`、`开源输入法`、`大模型`、`大语言模型`、`你说的对`、
  `特种兵旅游`、`信创`、`统信`、`申威`、`兆芯`、`Linux`、`Ubuntu`、`Fcitx`、
  `OpenAI`、`ChatGPT`、`DeepSeek` 等），拉丁词条只进全拼索引、不生成简拼键。
  新增 `scripts/generate_full_lexicon.py`，用 pypinyin 0.55.0 为上游
  `code=100` 的 981,634 条未标注中文词组标注完整拼音，生成并提交
  `data/qingwu-full.tsv.gz`（构建期直接合并；pypinyin 只在重新生成该文件时
  使用，MIT 声明见 `vendor/licenses/`）。主索引现为 1,909,940 条（191.0 万），
  简拼索引 1,906,333 条（190.6 万），两个二进制词典共约 126 MiB。
- **检索与排序**：去掉前缀扫描 4 万条截断，改为全区间扫描加有界堆，短前缀
  （如 `sh`、`y`、`z`）不再漏掉「说」「与」「子」等高频词；索引内原地比较，
  只为进入结果的词条构造文本。最长前缀匹配遍历完整输入长度，不再卡在
  24 字节，可命中「全面建设小康社会」这类 29 字节编码；自学习权重改为
  `min(count, 9) × 1e8`，选一次即可在同层候选内提到首位，同时封顶低于层间
  1e9 间隔，不会越过精确匹配层；整词组句候选优先于逐音节直拼链。全拼前缀
  与简拼同属一层、由词频决定先后（`nh` 由「你好」等常用简拼排在低频全拼
  补全之前），前缀补全最多 8 条，单字部分选择保持在第一页。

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

- 拼音词库（当时约 72.5 万条，后续扩充至 191 万条），支持全拼、首字母简拼、
  7 组模糊音与逐音节组句。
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
- 词库中部分多音字词条的读音来自上游标注或 pypinyin 自动标注，个别读音可能与语境略有出入。
- 安装包体积主要来自二进制词典的压缩（当前约 54 MB）。
