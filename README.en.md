# 🧧 Qingwu IME · New Year 2027

[简体中文](README.md) · [English](README.en.md)

[![Qingwu New Year 2027 · limited edition](docs/images/qingwu-newyear-banner.png)](https://zizhennini.github.io/qingwu-ime/)

**A Chinese pinyin input method for the Linux desktop** — 1.91-million-entry dictionary · native Fcitx 4 / Fcitx 5 plugins · 13 candidate-window themes · cursor editing inside the pinyin buffer · instant tray configuration.

[![platform](https://img.shields.io/badge/Linux-Fcitx%204%20%2F%205-2d6a4f?style=flat-square&logo=linux&logoColor=white)](#-dual-framework)
[![release](https://img.shields.io/github/v/release/zizhennini/qingwu-ime?include_prereleases&style=flat-square&logo=github&color=2dd4ee)](https://github.com/zizhennini/qingwu-ime/releases)
[![license](https://img.shields.io/github/license/zizhennini/qingwu-ime?style=flat-square&color=34d399)](LICENSE)
[![demo](https://img.shields.io/badge/demo-GitHub%20Pages-1677ff?style=flat-square&logo=githubpages&logoColor=white)](https://zizhennini.github.io/qingwu-ime/)
[![stars](https://img.shields.io/github/stars/zizhennini/qingwu-ime?style=flat-square&color=fbbf24)](https://github.com/zizhennini/qingwu-ime/stargazers)
[![New Year 2027](https://img.shields.io/badge/%E9%9D%92%E6%A2%A7%E6%96%B0%E5%B2%81-2027-b91c1c?style=flat-square&labelColor=7f1d1d)](docs/qingwu-ime-linux.html)
[![2027 Limited](https://img.shields.io/badge/2027%20%E9%99%90%E5%AE%9A-%E9%9F%B3%E7%AC%A6%20%2B%20%E7%83%9F%E8%8A%B1-d4a458?style=flat-square&labelColor=7f1d1d)](docs/qingwu-ime-linux.html)

> 🏮 **Qingwu New Year 2027 · limited edition**: a lacquer-scarlet gradient, a 1px gold border and a gilded first candidate; keys launch notes near the caret and commits set off small fireworks.<br>
> Pick “青梧新岁” under the tray's theme menu, and tune the effect in the top-level “2027 新岁特效” submenu.

> 🎯 **Project**: Qingwu IME ([`zizhennini/qingwu-ime`](https://github.com/zizhennini/qingwu-ime)) · 🏷️ **Latest release**: [**v0.3.0**](https://github.com/zizhennini/qingwu-ime/releases/tag/v0.3.0) · 📦 **Packages**: GitHub Releases (Ubuntu 20.04–26.04 amd64; Ubuntu 22.04+ also arm64) · 🖥️ **Live demo**: [zizhennini.github.io/qingwu-ime](https://zizhennini.github.io/qingwu-ime/)

- 🧩 **Dual native frameworks**: one engine with a thin adapter for Fcitx 4 and Fcitx 5; key handling, candidates, configuration and the user dictionary are identical
- ⌨️ **Large dictionary + real sentence composition**: 1.91 million pinyin entries, full pinyin / initials / mixed pinyin / 10 fuzzy groups / 5 double-pinyin schemes / frequency-scored DP sentence composition / partial selection / custom phrases / `v` quick symbols and dates / local toolbox
- ✍️ **Paired punctuation and quick input**: brackets and quotes auto-close with the caret inside; the matching closing key skips ahead. In full pinyin, `v1`–`v9` pick symbol sets (including Greek letters, box drawing and emoji), `vrq` / `vsj` / `vzt` insert date and time, `vjs` calculates, `vrmb` writes RMB uppercase, `vuni` looks up Unicode and `vuuid` generates a UUID; `[` / `]` take the first / last character of a candidate word
- 🎨 **Configurable candidate window**: horizontal or vertical, 1–10 candidates per page, 13 themes (8 exclusive to Qingwu), mouse selection and paging
- 🧠 **Offline ranking v3**: complete-sentence commits are remembered per pinyin code as a top「记」candidate; a 517-pair lightweight general word-bigram table reranks dynamic-programming composition, bridges across short numeral+measure phrases (so `喝一杯咖啡` still hits `喝 → 咖啡`) and rescues lower-ranked single-character homophones (`愿你所愿皆成真`); full-pinyin, pure-initials and mixed-pinyin sentences share the same composition scoring, and both features can be disabled independently
- 🔤 **Simplified / traditional output**: enable `traditional` to convert candidate previews and commits to traditional Chinese using bundled simplified-to-traditional mapping tables, while frequency learning stays keyed by simplified words
- ⚡ **No restart for settings**: `qingwu-config`, the tray menu, inotify and DBus hot reload; theme changes take effect immediately

---

## ✨ Features

### ⌨️ Typing

| Capability | Details |
| --- | --- |
| **Full pinyin / initials** | Complete pinyin and first-letter initials, with prefix completion while typing |
| **Mixed pinyin** | Combines complete syllables with single-letter initials in one code: `wsyige` → 「我是一个」, `wshi` → 「我是」, `wzenm` → 「我怎么」. Pure-initials and mixed-pinyin sentences are composed too (`wmmtqgyba` → 「我们明天去公园吧」, `womenmtqgy` → 「我们明天去公园」, `bjdxjsjxy` → 「北京大学计算机学院」). The query is expanded locally and looked up in the main dictionary with no extra lexicon data, leaving exact-word and prefix-completion ordering unchanged; disable with `enable_mixed` |
| **Double pinyin** | Xiaohe, Ziranma, Microsoft, Sogou and ABC schemes, switchable at any time |
| **Fuzzy pinyin** | 10 optional groups: `z/zh`, `c/ch`, `s/sh`, `n/l`, `f/h`, `an/ang`, `en/eng`, `in/ing`, `ian/iang`, `uan/uang`; each complete syllable splits into initial and final before matching whole finals (so `an/ang` never rewrites `jiang` or `guang`), all syllable combinations are generated, and an unfinished trailing syllable only applies initial rules |
| **Frequency-scored DP sentence composition** | Type a whole sentence's pinyin at once and the composer walks every reachable syllable boundary using word frequencies (`mingtiandeshijie → 明天的世界`), with small bonuses for whole-code phrases, sentence-final particles (`吧` / `吗`) and lightweight word-bigram collocations (including bridges across short numeral+measure phrases). Full-pinyin, pure-initials (`wmmtqgyba → 我们明天去公园吧`) and mixed-pinyin (`womenmtqgy → 我们明天去公园`, `womenyiqiqugy → 我们一起去公园`) sentences share the same scoring. Zero-frequency supplement entries stay available for exact whole-word lookup but never join internal sentence edges, so a long phrase such as `明天的事` can no longer hijack the sentence as `明天的事` + `接`. You can still select one syllable to keep typing |
| **Offline context reranking** | Sentence composition reads the bundled lightweight general collocation table `qingwu-bigrams.tsv` (`previous<TAB>next<TAB>weight`, 517 pairs) and adds a small `1.2 × log10(1+weight)` transition bonus between adjacent words, bridging across complete short measure phrases such as `一杯` / `一碗` / `一本书` (for example `woxiangheyibeikafei` moves from rank 6 to rank 1), and can rescue a lower-frequency single-character homophone outside the plain top four (`所愿 → 皆 → 成真`, `yuannisuoyuanjiechengzhen → 愿你所愿皆成真`); it never affects exact matches, prefix completion or initials-index ordering, but does help full-pinyin, pure-initials and mixed-pinyin sentence composition (`wmdgsh → 我们的故事会`, `zhrmghgcl → 中华人民共和国成立`); missing pairs add zero, and a missing or damaged table falls back to the unigram model; disable with `enable_bigram` |
| **Sentence memory** | After committing a full-input composed sentence, the engine remembers the code-to-text result in `~/.local/share/qingwu/memory.tsv` (`code<TAB>text<TAB>count`); the same code shows a「记」candidate at the top, above ordinary exact words but below custom phrases. Up to 5 entries per code and 5,000 codes overall, evicting the least-used code buckets; only complete-input sentence results are recorded, not quick tools/dates, custom phrases or partial selections; in traditional mode the simplified original is stored and converted on preview/commit; disable with `enable_memory` |
| **Custom phrases** | Emit long text from a code, with `{date}` / `{time}` / `{weekday}` templates expanded on commit; manage from the tray or `qingwu-config` |
| **Quick symbols / dates** | In full-pinyin mode a leading `v` opens built-ins: `v1`–`v9` list symbol categories (Chinese punctuation, brackets, math, arrows/shapes, circled numbers/units, common marks, Greek letters, box drawing/blocks, emoji); `vrq` date, `vsj` time, `vrqsj` date-time, `vxq` weekday, `vzt` yesterday, `vjt` today, `vmt` tomorrow, `vht` day after tomorrow, `vqt` day before yesterday and more. Only built-in quick prefixes trigger it, so other `v`-starting codes still work as custom phrases (`vjs` / `vcalc`, `vrmb`, `vuni` and `vuuid` are reserved too). Selections are not learned into the user dictionary; disabled in double-pinyin schemes |
| **Local toolbox** | Uses the same full-pinyin `v` quick codes: candidates show live results, Space commits and `=` commits immediately in the calculator (a UUID candidate can also be picked by digit), nothing is learned and double-pinyin disables it. `vjs` (or `vcalc`) + expression: `vjs12+3*4` → `24`, `vcalc(1+2)^3` → `27`, supporting `+ - * / ^ % ( )`, decimals and parentheses (`^` is right-associative, `%` is postfix percent, malformed input or division by zero shows no candidate, and `-` / `=` act as operators instead of paging inside the calculator); `vrmb` + amount: `vrmb1234.56` → `壹仟贰佰叁拾肆元伍角陆分` (up to 12 integer digits and 2 decimals); `vuni` + hex codepoint: `vuni4e2d` → `中`, `vuni0x1f600` / `vuniu+1f600` → `😀` (surrogates, control codes and out-of-range values are rejected); `vuuid` generates a random UUID v4 |
| **Take character from word** | After typing pinyin with a multi-character Chinese candidate, `[` commits the first character of the first visible candidate and `]` commits the last (for example `nihao[` → `你`, `nihao]` → `好`, `zhongguo]` → `国`). With a single-character candidate, `[` / `]` keep their paired / normal punctuation behavior. In traditional mode the phrase is converted first and then split (`toufa]` → `髮`) |
| **Cursor editing** | `←` / `→` move the cursor, `Home` / `End` jump to either end, `Delete` removes the character after it |
| **Shortcuts** | Common application shortcuts are never swallowed: while idle or composing, `Ctrl+C` / `Ctrl+V` / `Ctrl+X` / `Ctrl+A` / `Ctrl+S` / `Ctrl+F` and friends go to the application. While composing, Qingwu handles its own: `Ctrl+Z` undoes the last spelling edit, `Ctrl+Y` / `Ctrl+Shift+Z` redo, `Ctrl+,` / `Ctrl+.` page backward / forward, and `Ctrl+Backspace` clears the pending pinyin. Framework-level `Ctrl+Space` activate/deactivate, `Ctrl+Shift` switch input method and `Shift` toggle Chinese/English are managed by Fcitx |
| **Caps Lock** | In Chinese mode Caps Lock commits uppercase English; `Shift+Caps Lock` commits lowercase, flushing any pending pinyin first |
| **Punctuation / full shape** | Chinese punctuation and full-width characters toggle independently; `nihao，` commits the raw pinyin and then the punctuation |
| **Paired punctuation** | `paired_punctuation` (on by default): typing `(`, `[`, `{`, `<` or a quote inserts the paired Chinese punctuation and moves the caret inside; pressing the matching closing key or quote skips over the closing mark instead of duplicating it. Can be turned off in configuration |
| **Chinese / English** | Fcitx 4 uses the engine's built-in English submode; Fcitx 5 follows the framework-global `Shift` / `Ctrl+Space` |
| **Frequency learning** | Selection adjusts word frequencies, stored in the XDG data directory and kept across reinstalls |
| **Traditional output** | Optional `traditional` switch (off by default): candidate previews and commits are converted to traditional Chinese with phrase-first mapping rules (for example `头发→頭髮`, `发展→發展`, `软件→軟件`, `周日→週日`), while Latin text, punctuation and emoji stay untouched. Ranking, deduplication and frequency learning keep using simplified text, and the switch applies immediately. Uses bundled character/phrase mapping tables |

### 🎨 Candidate window

- **Horizontal / vertical**: `qingwu-config --set layout horizontal`, or one click in the tray
- **1–10 candidates per page**: number keys, Space and mouse clicks select; number keys only pick candidates actually shown on the current page and out-of-range digits are ignored without flushing the pending pinyin; `-` / `=` and `PageUp` / `PageDown` page through results
- **Raw commit on Enter**: Enter commits the current raw code, useful for rare pinyin or English
- **Highlighting**: the first candidate, user words and the code each have their own color; 13 themes cover light and dark setups

### 🖥️ Tray and configuration

- `qingwu-tray` starts at login and shows the phoenix-feather icon **only while Qingwu is active** (jade when active, muted gray-green when unfocused)
- Quick tray menu: restored old-style nested submenus switch input method, candidates per page, layout, double pinyin, fuzzy pinyin, input options, backup / restore, themes and the 2027 effect directly; the root stays compact so GNOME Shell 42's AppIndicator menu height limit does not make submenus disappear. On RK3588 boards or workareas under 720px tall it automatically falls back to the flat menu (feature toggles one click away, layout switching in one click, instant dialogs only for page size / double pinyin / fuzzy pinyin / themes / pet look / 2027 effect, and a “词库与备份…” immediate action dialog for phrases / clearing / export / import so the whole menu fits a 1920x1080 workarea); `QINGWU_TRAY_MENU=flat|nested` overrides the choice
- On Fcitx 5 the tray automatically disables `notificationitem` and hides classic-ui's XEmbed fallback tray window, so only one Qingwu feather icon appears and it never duplicates Fcitx's own tray icon
- The theme submenu / dialog lists “Default” plus 13 Qingwu skins (14 entries) and “Follow system light/dark”, with separate light and dark skin selectors; the top-level “2027 新岁特效” submenu (or the “皮肤…” dialog in flat fallback mode) picks the effect mode; picking a skin manually turns following off
- Dialogs are clamped to the work area of the monitor under the pointer (or the primary monitor), with scrollable bodies on small screens and action buttons always visible
- It detects the running framework (Fcitx 4 / Fcitx 5) and hot reloads settings immediately; no `fcitx -r` needed

### 🐱 Desktop pet

- `qingwu-pet` sits in the bottom-right corner after login and only reacts to typing **inside Qingwu** — breathing and blinking when idle, eyes and head following the pointer with 2.4x amplified motion, the matching paw landing on the key that was actually pressed, a tail flick on commit, and a nap after a long pause
- **Two looks that switch automatically**: the default is the classic black cat 梧小喵; when the active input-method skin is `qingwu-2027` (青梧新岁), it switches to the new kitten 梧小咪·青梧新岁 — a cinnabar hood with a cream-white muzzle and chest bib (so the head and body read as one chubby kitten), red left ear, gold right ear and tail tip, gold forehead marks and tail ring, jade eyes and a warm fine outline, a cinnabar keyboard with red-bordered keys and red Enter/Esc keys, and a red mouse; switching to any other skin restores 梧小喵. Use `QINGWU_PET_THEME=default|newyear` to force a look; `qingwu-pet --check` reports `theme=` / `skin=` / `pet_skin=`. The tray menu and the pet’s right-click menu both have a “桌宠形象” submenu (a “桌宠形象…” dialog in the flat tray fallback) listing 16 open-source kitten skins from the KuroCat Skin Workshop community (芝麻酥, 齐司礼, 糯米团, pink小咪, 白手套小黑猫 and more — see the acknowledgements), the separately rendered whale-girl 鲸鱼娘·大肥鱼 and 14 keyboard-free pure whale-girl looks under “纯鲸鱼娘（无键盘）” (four community art styles plus ten Mimi outfits); a manual choice is saved as `skin` in `pet.json`, switches the running pet over `pet.sock` immediately and pauses auto-switching; “自动（随输入法皮肤）” restores auto mode (the whale and pure pets are manual-only and never change the `qingwu-2027` auto switching), and `qingwu-pet --set-skin <auto|black|mimi|whale|whale-classic|whale-pillow|whale-pixel|whale-watercolor|mimi-knit-home|mimi-school-uniform|mimi-winter-scarf|mimi-rain-coat|mimi-pajama|mimi-summer-dress|mimi-festive-red|mimi-sporty|mimi-maid-blue|mimi-star-night|id>` switches it too (`dafeiyu` aliases `whale`; the pure whale-girls also accept short aliases such as `canghai`, `pillow`, `pixel`, `watercolor`, `针织`, `制服`, `围巾`, `雨衣`, `睡衣`, `连衣裙`, `红裙`, `运动服`, `蓝女仆` and `披风`)
- **Whale-girl 鲸鱼娘·大肥鱼**: a separate render branch (never part of the `.kurocat` cat system) using four MIT sprites (idle / blink / shy / happy in `data/pet/whale/`) with procedurally drawn maid sleeves, round hands and a blue whale tail over the shared red-gold keyboard and mouse; her eyes follow the pointer, her round hands land on keys while typing, the tail slaps right-edge keys with ripples and water splashes, sustained fast typing raises cheek blush and a happy mood, commits trigger a happy reaction, click / petting triggers shy (repeated petting turns happy), and she blinks randomly when idle — reacting only to Qingwu input, never global keyboard input
- **Pure whale-girls (no keyboard) 纯鲸鱼娘（无键盘）**: 14 keyboard-free whale-girl looks backed by permissively licensed community 二创 art, grouped by style: - **Community art styles (4 distinct looks)** — classic maid 鲸鱼娘·沧海（经典女仆） (`whale-classic`: reuses the MIT sprites in `data/pet/whale/` with procedural maid sleeves, whale tail, Live2D eye gaze and blush), hoodie-with-pillow 鲸鱼娘·抱枕（连帽卫衣） (`whale-pillow`: Er1c0v0 `dsh-whale-pet`, CC BY 4.0, six poses — awake / blink / drowsy / sleep / startle / wave), pixel animation 鲸鱼娘·像素（像素动画） (`whale-pixel`: lhh010, BSD-3-Clause, 69×66 pixel frames rendered at 4× nearest, with idle / look / spout / thinking / sleep / waking / tickle / happy / thumbs-up and `05-typing` with its keyboard excluded), and hand-drawn cup 鲸鱼娘·水彩（手绘捧杯） (`whale-watercolor`: Gjs9178U, BSD-3-Clause, OleapCrow artist mark, only `deepsea.png` included with no recolour variants). - **Mimi outfits (10 looks)** — ten outfits from `mekos2772/dsh-plugin-mimi` (MIT, © 2026 milkuovo): knit home, school uniform, winter scarf, rain coat, pajama, summer dress, festive red, sporty, blue maid and star-night cape, each with a 61-frame idle loop and 12-frame wave / shy actions. They share one state machine: breathing, bounce, tilt, random blinking, key-press bounce, click / petting shy (repeated petting turns happy), commit happy hop with hearts and sparkles, the same 2.8 s typing-heat window as the whale-girl for cheek blush and a happy mood, and a doze with floating Zs after about 24 s idle; they react only to Qingwu input and never listen to the global keyboard. Switch them live from the tray / right-click “桌宠形象” → “纯鲸鱼娘（无键盘）” submenu (4 styles + “Mimi 换装（10 套）” submenu) or `qingwu-pet --set-skin`. Full source URLs, commit hashes, licenses and change notes are in `data/pet/pure/NOTICE.txt` and each pack’s license files.
- The kitten is drawn through KuroCat's open-source renderer and official `.kurocat` / `.kurokb` skin format (`data/pet/qingwu-mimi.kurocat` / `.kurokb`, adapted and recoloured from KuroCat's MIT-licensed official example `skins/samples/curve-regions-demo.kurocat`, using U-shaped curved regions, outline and a chubby kitten shape rather than hand-drawn anatomy, with no hat); the window, dragging, menu and input plumbing are Qingwu's own. Full attribution and licenses are in the acknowledgements at the end of this file
- The renderer caches static keycap masks at the output scale, and pointer queries and transparent click regions refresh on demand, reducing resident CPU and per-frame drawing cost
- Drag to move, click to pet it; the right-click menu offers 75% / 100% / 125% sizes, pause and quit
- The tray「桌宠」toggle shows or hides it at any time, and「桌宠形象」/ the pet right-click menu switch looks live; position, size and look live in `~/.config/qingwu/pet.json`
- On GNOME Wayland it positions itself through XWayland (the same mechanism as the candidate window), so fractional scaling may look slightly soft; pointer tracking uses the bundled GNOME Shell extension “Qingwu Pointer Bridge”, which `qingwu-pet` installs and enables on first run (log out and back in once to activate it; it can be disabled in Extensions), falling back to X11 queries when unavailable; X11 sessions are fully native

<p align="center">
  <img src="docs/images/qingwu-pet.png" width="240" alt="Qingwu New Year 2027 desktop pet 梧小咪" />
  <img src="docs/images/qingwu-pet-whale.png" width="240" alt="Open-source desktop pet whale-girl 鲸鱼娘·大肥鱼" />
</p>
<p align="center">
  <img src="docs/images/qingwu-pet-pure-classic.png" width="150" alt="Pure whale-girl classic maid" />
  <img src="docs/images/qingwu-pet-pure-pillow.png" width="150" alt="Pure whale-girl hoodie with pillow" />
  <img src="docs/images/qingwu-pet-pure-pixel.png" width="150" alt="Pure whale-girl pixel animation" />
  <img src="docs/images/qingwu-pet-pure-watercolor.png" width="150" alt="Pure whale-girl hand-drawn watercolour" />
  <img src="docs/images/qingwu-pet-pure-mimi.png" width="150" alt="Pure whale-girl Mimi outfit" />
</p>
<p align="center">
  <img src="docs/images/qingwu-pet-pure-whale-sheet.png" width="900" alt="All 14 pure whale-girl looks: four art styles and ten Mimi outfits" />
</p>

---

## 🖼️ Demo

[View the live demo](https://zizhennini.github.io/qingwu-ime/) · [Demo source](docs/qingwu-ime-linux.html)

The demo is a standalone static HTML page (typing animation, candidate window, desktop pet, theme carousel and tray menu) dressed in the lacquer-red / gold Qingwu New Year 2027 look with notes, fireworks and a gold seal; under the Qingwu New Year 2027 skin the red-gold kitten “梧小咪” taps along while typing, and the scene rotates through 鲸鱼娘·大肥鱼, 糯米团, pink小咪 and the 14 pure whale-girl looks (four art styles + Mimi outfits) along with the tray “桌宠形象” menu, with no build step. Pushing to `main` publishes `docs/` to GitHub Pages through GitHub Actions.

### ⌨️ Typing and candidates

[![Full pinyin, initials, the candidate window and the 梧小咪 desktop pet](docs/images/input.webp)](https://zizhennini.github.io/qingwu-ime/)

> Screenshots are frozen frames from the demo, generated by `bash scripts/capture-screenshots.sh`. The real candidate window is drawn by Fcitx classic-ui, so fonts and scaling may vary slightly by desktop.

---

## 🧧 Qingwu New Year 2027 · Limited Edition

> 🏮 **Scarlet lacquer, gilded highlights; one-click festive makeover.**

| New Year highlight | Details |
| --- | --- |
| 🎨 **Limited skin** | `qingwu-2027` “青梧新岁”: lacquer-scarlet gradient, 1px gold border and gilded first candidate in Fcitx 4 / Fcitx 5 formats |
| 🎆 **Key effects** | Keys launch notes near the caret and commits fire small fireworks; choose Off / Notes / Fireworks / Notes + Fireworks (default Notes + Fireworks) |
| 🏮 **One-click switch** | Pick “青梧新岁” under the tray's theme menu; tune the effect in the top-level “2027 新岁特效” submenu, or run `qingwu-config --set theme_effect both` |

[![Qingwu New Year 2027: key notes and commit fireworks](docs/images/qingwu-2027-fx.gif)](https://zizhennini.github.io/qingwu-ime/)

---

## 🎨 Themes (13)

All 13 skins ship in both Fcitx 4 and Fcitx 5 formats. Five are classic ported palettes (every image and layout metric is redrawn by Qingwu's script); eight are Qingwu originals (including the 2027 New Year limited edition). All themes share one clean rounded-glass panel: a baked shadow, a 1px theme-tinted border, a subtle top highlight and a solid capsule behind the first candidate. The background no longer carries any decorative motif that a 9-patch would stretch; the four concept themes and the 2027 edition differ only in palette, border and highlight (Keycat additionally keeps an original 22px cat-head logo).

[![The 13 candidate-window themes and both layouts](docs/images/themes.webp)](https://zizhennini.github.io/qingwu-ime/)

| Theme id | Appearance | Origin |
| --- | --- | --- |
| `qingwu` | **Qingwu Ink Jade**: ink-teal gradient, jade first candidate (recommended dark theme) | Qingwu |
| `qingwu-liuguang` | **Qingwu Flowing Light**: pale cyan-to-blue gradient, teal-green accent | Qingwu |
| `qingwu-zhuying` | **Qingwu Bamboo Shade**: warm white-to-bamboo gradient, bamboo-green accent | Qingwu |
| `qingwu-keycat` | **Qingwu Keycat**: warm cream-orange, solid highlight and a cat-head logo | Qingwu |
| `qingwu-starport` | **Qingwu Starport**: deep night blue, neon highlight | Qingwu |
| `qingwu-moss` | **Qingwu Moss**: moss-green dark palette, amber highlight | Qingwu |
| `qingwu-sakura` | **Qingwu Sakura Mist**: pale pink mist, rose highlight | Qingwu |
| `qingwu-2027` | **Qingwu New Year 2027**: limited-edition lacquer-scarlet gradient, gold border and gilded highlight, with key notes / commit fireworks | Qingwu |
| `qingwu-qingjian` | Qingwu Qingjian Green: pale green background, dark green text | Classic palette, Qingwu artwork |
| `qingwu-qingjian-light` | Qingwu Qingjian Light: white background, black text | Classic palette, Qingwu artwork |
| `qingwu-qingjian-dark` | Qingwu Qingjian Dark: black background, white text | Classic palette, Qingwu artwork |
| `qingwu-qingjian-orange` | Qingwu Qingjian Orange: warm orange background, dark brown text | Classic palette, Qingwu artwork |
| `qingwu-qingjian-blue` | Qingwu Qingjian Blue: clear blue background, dark blue text | Classic palette, Qingwu artwork |

- **Fcitx 5**: open the tray's “皮肤：…” (Themes) dialog to switch directly — “Default” plus the 13 Qingwu skins (14 entries; any other installed Fcitx themes are listed too); selecting writes `Theme=` and sends `ReloadAddonConfig("classicui")` for an immediate repaint. Alternatively set `Theme=qingwu` in `~/.config/fcitx5/conf/classicui.conf` and restart fcitx5
- **Fcitx 4**: choose it under “Appearance → Skin” in `fcitx-config-gtk3`, or set `[Appearance] SkinName=qingwu` in `~/.config/fcitx/config` and run `fcitx -r`; the tray's “皮肤与主题” dialog works too
- **Follow the desktop light/dark preference**: enable “Follow system light/dark” in the tray's theme dialog, then choose the skins used for “When light” and “When dark” (defaults: `qingwu-zhuying` / `qingwu`). Every 5 seconds the tray resolves the preference in this order: XDG portal `org.freedesktop.appearance/color-scheme` → GNOME `color-scheme` → the active GTK / XFCE theme name and `prefer-dark` → GNOME `gtk-theme` (GNOME's `default` is not treated as light). If the preference cannot be determined, the current skin is kept. Picking a skin manually turns following off. Following only works while `qingwu-tray` is running; the config keys are `theme_follow_system`, `theme_light` and `theme_dark`.
- **`qingwu-2027` key effects**: only while `qingwu-2027` is the active skin and `qingwu-tray` is running, keys launch bouncing gilded / cinnabar / cloud-jade / amber notes near the caret and a commit fires a small firework burst. The tray starts a separate XWayland child process on demand for a transparent, click-through, never-focused popup that can be positioned accurately without fighting the Wayland tray surface (zero-width X11 caret rects are treated as valid caret positions); it hides itself (stopping the timer) when idle. Pick “2027 新岁特效: Off / Notes / Fireworks / Notes + Fireworks” from the tray's top-level “2027 新岁特效” submenu (or in the “皮肤…” dialog in flat fallback mode), or run `qingwu-config --set theme_effect notes|fireworks|both|off` (default `both`).

Fcitx 5 themes are generated from the Fcitx 4 skins by `scripts/generate_fcitx5_themes.py` and committed under `data/fcitx5-themes/`: the skin's `input.png` becomes a 9-patch background, with 9-patch margins and `ContentMargin` derived from `ShadowPad` / `PanelRadius` in `[SkinInfo]`; the first-candidate capsule reuses the new `highlight.png`, `HighlightColor` uses the theme accent, `HighlightCandidateColor` is chosen automatically for contrast on the capsule, and `HighlightBackgroundColor` is fully transparent so pinyin syllables do not get a colored box; page arrows set no `ClickMargin` so the full hit area stays clickable. Every skin id is prefixed with `qingwu` so it coexists with other IMEs' themes without overwriting them. The five classic-palette skins follow the ported `fcitx_skin.conf` structure and palette, while every image is redrawn by the script; sources and licenses are listed in the acknowledgements at the end. To rebuild only the eight Qingwu originals:

```bash
python3 scripts/generate_skin.py qingwu qingwu-liuguang qingwu-zhuying \
    qingwu-keycat qingwu-starport qingwu-moss qingwu-sakura qingwu-2027
```

---

## 🚀 Quick start

### Installation

Download the `.deb` for your distribution and architecture from [Releases](https://github.com/zizhennini/qingwu-ime/releases): Ubuntu 20.04 is amd64 only (Fcitx 4); Ubuntu 22.04 / 24.04 / 26.04 ship both amd64 and arm64 (Fcitx 5):

```bash
# The file name includes the distribution and architecture; replace it with the one you downloaded
sudo apt install ./deb-ubuntu-24.04_qingwu-ime_0.3.0_amd64.deb        # amd64; resolves dependencies
sudo apt install ./deb-ubuntu-22.04-arm64_qingwu-ime_0.3.0_arm64.deb  # arm64 (e.g. RK3588 boards)
fcitx5 -r                                                             # use fcitx -r on Fcitx 4
```

> 💡 If your system's default framework is not Fcitx, run `im-config -n fcitx` and log in again. The tray autostart entry also needs a **fresh login**; for the current session, run `qingwu-tray &` manually.

### First use

1. Press `Ctrl+Space` to activate the input method
2. Press `Ctrl+Shift` to switch to “Qingwu IME”
3. Type `nihao` and press Space or a number to select; `Shift` toggles Chinese/English

### What gets installed

| Path | Contents |
| --- | --- |
| `/usr/lib/<triplet>/fcitx/fcitx-qingwu.so` | Fcitx 4 input method addon |
| `/usr/lib/<triplet>/fcitx5/libqingwu.so` | Fcitx 5 input method addon |
| `/usr/share/fcitx/addon/fcitx-qingwu.conf` | Fcitx 4 addon description |
| `/usr/share/fcitx/inputmethod/qingwu.conf` | Fcitx 4 input method registration |
| `/usr/share/fcitx5/addon/qingwu.conf` | Fcitx 5 addon description (OnDemand) |
| `/usr/share/fcitx5/inputmethod/qingwu.conf` | Fcitx 5 input method registration (Label=青) |
| `/usr/share/fcitx5/themes/qingwu*` | Fcitx 5 classic-ui themes ×13 |
| `/usr/share/fcitx/skin/qingwu*/` | Fcitx 4 classic skins ×13 |
| `/usr/share/qingwu/data/` | Dictionary, syllable table, double-pinyin schemas, factory config |
| `/usr/bin/qingwu-config` / `qingwu-tray` | Configuration and tray tools |

User data follows XDG: configuration lives in `~/.config/qingwu/config.json` (shared by both frameworks), learned words in `~/.local/share/qingwu/user.tsv`. Removing the deb does not delete user data.

---

## 🧩 Dual framework

One source tree and one engine (`src/core/`), with a thin adapter for each framework:

| Frontend | Source | Artifact | Install path |
| --- | --- | --- | --- |
| Fcitx 4 | `src/fcitx/qingwu_addon.cpp` | `fcitx-qingwu.so` | `/usr/lib/<triplet>/fcitx/` |
| Fcitx 5 | `src/fcitx5/qingwu_addon.cpp` | `libqingwu.so` | `/usr/lib/<triplet>/fcitx5/` |

```text
key (Fcitx KeySym)
   │  src/fcitx/qingwu_addon.cpp     —— Fcitx 4 adapter
   │  src/fcitx5/qingwu_addon.cpp    —— Fcitx 5 adapter (keyEvent → engine → commit/preedit)
   ▼
src/core/engine.cpp     —— session state, candidates, composition, learning, punctuation
   ├── dictionary.cpp   —— mmap read-only indexes (full pinyin / initials)
   ├── pinyin.cpp       —— syllable splitting, fuzzy variants, double-pinyin conversion
   ├── traditional.cpp  —— simplified-to-traditional mappings (optional)
   ├── bigram.cpp       —— offline word-bigram collocation parser and scorer
   ├── toolbox.cpp      —— local toolbox (calculator / RMB / Unicode / UUID)
   └── config.cpp       —— XDG configuration (JSON)
   ▲
data/                   —— binary dictionaries generated from the base lexicon at build time + lightweight bigram table
```

The build detects the framework SDKs available on the host (`QINGWU_ENABLE_FCITX4` / `QINGWU_ENABLE_FCITX5`, `AUTO` by default): an Fcitx 5 machine builds only the Fcitx 5 addon, an Fcitx 4 machine only the Fcitx 4 addon; with both installed, both are built and the deb's `Depends` picks `fcitx-bin | fcitx5` based on the actual artifacts. CI overrides auto-detection with `QINGWU_FRONTEND` so each distribution ships only its target framework.

`src/core/` does not depend on Fcitx, X11 or GLib, so `tools/query.cpp` (`qingwu-query`) can replay key sequences without a graphical session; that is what lets `ctest` exercise the core logic as regression tests.

> 🕰️ **Why Fcitx 4 first**: the target machine (Ubuntu 20.04) ran `fcitx 4.2.9.7` by default, and the fcitx5 package was still a 2020 snapshot; supporting Fcitx 4 meant “install, `fcitx -r`, done”. Once the engine was fully decoupled from the framework, the Fcitx 5 adapter followed, and the same code works on both.

---

## ⚙️ Configuration

```bash
qingwu-config --show
qingwu-config --set page_size 9
qingwu-config --set fuzzy 5             # bitmask 0–1023: z_zh=1 c_ch=2 s_sh=4 ... f_h=128 ian_iang=256 uan_uang=512
qingwu-config --set shuangpin xiaohe    # empty string = full pinyin
qingwu-config --set layout horizontal   # horizontal candidates (default vertical)
qingwu-config --set theme_follow_system 1
qingwu-config --set theme_light qingwu-zhuying
qingwu-config --set theme_dark qingwu
qingwu-config --set theme_effect both        # qingwu-2027 effects: off / notes / fireworks / both
qingwu-config --set chinese_punctuation 1
qingwu-config --set paired_punctuation 1  # paired punctuation auto-close (default 1)
qingwu-config --set enable_memory 1     # sentence memory (default 1)
qingwu-config --set enable_bigram 1     # offline word-bigram sentence reranking (default 1)
qingwu-config --set enable_mixed 0      # disable mixed pinyin (default 1)
qingwu-config --set traditional 1       # traditional Chinese output (default 0)
qingwu-config --add-phrase zg 中国
qingwu-config --add-phrase rq "今天是{date}"
qingwu-config --list-phrases
```

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `page_size` | 1–10 | `9` | Candidates per page |
| `layout` | `vertical` / `horizontal` | `vertical` | Candidate window orientation |
| `fuzzy` | bitmask 0–1023 | `0` | Any combination of the 10 fuzzy groups |
| `shuangpin` | empty / `xiaohe` / `ziranma` / `microsoft` / `sogou` / `abc` | empty | Empty string means full pinyin |
| `chinese_punctuation` | 0 / 1 | `1` | Chinese punctuation |
| `full_shape` | 0 / 1 | `0` | Full-width characters |
| `enable_initials` | 0 / 1 | `1` | First-letter initials |
| `enable_mixed` | 0 / 1 | `1` | Mixed pinyin: complete syllables mixed with single-letter initials (`wsyige` → 我是一个) |
| `enable_sentence` | 0 / 1 | `1` | Syllable-by-syllable sentence composition |
| `enable_phrases` | 0 / 1 | `1` | Custom phrases |
| `enable_memory` | 0 / 1 | `1` | Local sentence memory: remember complete-input sentence results and rank them first for the same code |
| `enable_bigram` | 0 / 1 | `1` | Offline word-bigram context reranking: lightweight general collocation table for composition, falling back automatically when absent |
| `paired_punctuation` | 0 / 1 | `1` | Auto-close paired Chinese punctuation (brackets / quotes) |
| `traditional` | 0 / 1 | `0` | Traditional Chinese output: previews and commits use bundled simplified-to-traditional mappings; frequency learning stays simplified |
| `default_english` | 0 / 1 | `0` | Fcitx 4 only |
| `theme_follow_system` | 0 / 1 | `0` | Follow the desktop light/dark preference (handled by the tray) |
| `theme_light` | skin id | `qingwu-zhuying` | Skin used when the desktop prefers light |
| `theme_dark` | skin id | `qingwu` | Skin used when the desktop prefers dark |
| `theme_effect` | `off` / `notes` / `fireworks` / `both` | `both` | `qingwu-2027` key effects: off / key notes / key fireworks / key notes + commit fireworks |

Only `qingwu-config` or manual editing writes the config; the engine never writes it back (on framework exit it saves learned words to `user.tsv` and local sentence memory to `memory.tsv`). After writing, `qingwu-config` detects the running framework and requests a hot reload: Fcitx 5 via `Controller1.ReloadAddonConfig("qingwu")` (the addon also watches `~/.config/qingwu/` with inotify as a fallback), Fcitx 4 via `ReloadConfig`. Both take effect immediately without restarting the framework.

### ✍️ Custom phrases

Phrases live in `~/.config/qingwu/phrases.tsv`, one “code<TAB>text” per line; the code may contain 1–16 letters. The same code may appear on several lines and is shown in file order. Once the full code is typed, phrases are pinned to the first candidates; extra spaces, duplicate entries and invalid lines are ignored. A code starting with `v` also works as long as it is not a built-in quick code or one of its prefixes (for example `vip`); reserved prefixes such as `vx`, `vn`, `vzt`, `vj`, `vc`, `vr`, `vu` and `v1`–`v9` stay owned by quick mode.

```bash
qingwu-config --add-phrase zg 中国          # typing zg makes 中国 the first candidate
qingwu-config --add-phrase rq "今天是{date}" # the date is expanded at commit time, never stale
qingwu-config --add-phrase dz 第一
qingwu-config --add-phrase dz 第二          # same code: 第一, 第二 side by side in order
qingwu-config --remove-phrase dz            # remove every phrase with this code
qingwu-config --list-phrases
```

Supported templates: `{date}` (2026-12-14), `{cn_date}` (2026年12月14日), `{time}` (20:53), `{datetime}`, `{year}`, `{month}`, `{day}`, `{weekday}` (周日…周六). The candidate window previews the template literally and expands it only on commit. Phrases match the **exact code** and do not participate in prefix completion; the code may be full pinyin or initials, but avoid clashing with a common full-pinyin prefix (for example `zg` shadows the dictionary candidate 中国). The tray's “Edit custom phrases…” item opens the file directly.

### 🧠 Sentence memory and offline context reranking

**Sentence memory** (`enable_memory`, on by default): after typing a complete pinyin string and committing a composed-sentence candidate, the engine stores “canonical pinyin code → committed text” in `~/.local/share/qingwu/memory.tsv`, one `code<TAB>text<TAB>count` row per line. On the next input of the same code, remembered entries appear at the top with the「记」comment, above ordinary exact words and below custom phrases; selecting one again increments its count. To keep the cache bounded, each code keeps at most 5 entries and the whole cache at most 5,000 codes, evicting the least-used code buckets on load or insertion (ties broken deterministically by code). Only complete-input sentence-tier selections are recorded; quick symbols, dates, calculator/toolbox results, custom phrases and partial selections are not. An empty cache does not create an empty memory file. In traditional mode the simplified original is stored and converted on preview/commit according to the current `traditional` setting, so switching scripts never loses memory. Disabling `enable_memory` hides「记」candidates and stops recording.

**Offline context reranking** (`enable_bigram`, on by default): the engine reads `qingwu-bigrams.tsv` from its data directory, formatted as `previous<TAB>next<TAB>weight`. The bundled table contains 517 hand-curated general collocations (pronoun/verb, function words, daily actions, places, greetings, adjectives and nouns), not generated or trained from the evaluation corpus. Sentence DP adds a `1.2 × log10(1+weight)` transition bonus between adjacent words, and bridges across complete short numeral+measure phrases such as `一杯`, `一碗`, `一瓶`, `一本`, `一下` or `半个` (whether the measure phrase is a separate token or attached to the preceding word, as in `喝一杯`), so expressions such as `喝一杯咖啡` gain context support. Bridging only recognises complete multi-character measure phrases, never bare characters such as `个` / `年` / `天`. Unlisted pairs add zero and are never penalized, so existing frequency choices are not overridden without evidence. For a single-syllable span, while the plain top four unigram options stay unchanged, an active previous word in the beam (including a measure-phrase bridge context word) with a stored pair to a single character can rescue that character from the 64-hit homophone scan (for example `所愿 → 皆` and `皆 → 成真` make `yuannisuoyuanjiechengzhen → 愿你所愿皆成真`, and `很多 → 词` makes `zhegecikuliyouhenduoci → 这个词库里有很多词`); rescue only runs for the original spelling variant, and its reverse index stores single-character targets only, so ordinary full pinyin, prefix completion and fuzzy-pinyin latency stay unchanged. The table does not affect exact matches, prefix completion or initials-index ordering; pure-initials and mixed-pinyin sentence composition share the same DP and context reranking as full-pinyin sentences, so it also resolves `wmdgsh → 我们的故事会` (falling back to 「我们的故事或」 when disabled) and `zhrmghgcl → 中华人民共和国成立`. A missing, empty or malformed file ignores bad rows or falls back to the unigram model without affecting input. Disable with `qingwu-config --set enable_bigram 0` or the tray's context-reranking toggle; it hot-reloads.

**Mixed pinyin** (`enable_mixed`, on by default): a single code can mix complete syllables with single-letter initials, for example `wsyige` (`w` + `s` + `yi` + `ge`) → 「我是一个」, `wshi` → 「我是」, `wzenm` → 「我怎么」 or `xianzc` → 「现在才」. The engine expands legal mixed tokenizations into complete pinyin and looks them up in the main dictionary entirely offline, with no extra lexicon or external data; multi-word mixed sentences use the unified abbreviation sentence DP described below. Complete full pinyin, unfinished full-pinyin prefixes (such as `zhongg`) and pure first-letter initials never enter the single-word mixed path, so ordinary full-pinyin, prefix-completion and initials-index results are unchanged (when only the final initial is incomplete, prefix completion already covers it, e.g. `xianz` → 「现在」). Explicit `'` separators keep manual syllable boundaries and do not trigger mixed lookup; double-pinyin keys are first expanded into complete pinyin and do not use mixed lookup; `v` quick mode is unaffected. `enable_mixed` is independent of `enable_initials` and can be disabled with `qingwu-config --set enable_mixed 0` or the tray's mixed-pinyin toggle; it hot-reloads.

**Initials / mixed sentence composition** (requires `enable_sentence`; pure initials additionally need `enable_initials`, mixed pinyin additionally needs `enable_mixed`): complete codes that are not full-pinyin prefixes and contain no explicit `'` enter one unified abbreviation sentence DP. It emits both multi-character initials-index edges (word length equals consumed letters) and complete-syllable dictionary edges, sharing full-pinyin composition's word frequency, whole-code phrase, final-particle, bigram (including measure-phrase bridge) and deduplication rules, normalized by the number of consumed input letters. These candidates sit below exact words, prefix completion and initials-index results (`7.5e9 - i`), so they never crowd out existing exact matches. Pure initials compose multi-word sentences: `wmmtqgy → 我们明天去公园`, `wmmtqgyba → 我们明天去公园吧`, `wmdgsh → 我们的故事会`, `zhrmghgcl → 中华人民共和国成立`, `nmtqgy → 你明天去公园`, `bjdxjsjxy → 北京大学计算机学院`; mixed pinyin composes full syllables with initials: `womenmtqgy → 我们明天去公园`, `womenmtqgyba → 我们明天去公园吧`, `womenyiqiqugy → 我们一起去公园`, `wsyigexuesheng → 我是一个学生`. Complete full pinyin, unfinished full-pinyin prefixes (`is_pinyin_prefix`), double pinyin, explicit `'` separators and `v` quick mode never enter abbreviation sentence composition; with `enable_mixed=0` mixed sentences are disabled while pure-initials sentences remain available, and with `enable_initials=0` pure-initials sentences are disabled while mixed sentences remain available.

### 🧹 Learned word management

After you pick a word, the engine writes its count to `~/.local/share/qingwu/user.tsv` (more picks move it up within its own tier). You can inspect or remove accidentally learned words from the command line:

```bash
qingwu-config --list-user            # list learned words by use count
qingwu-config --remove-user 你好     # remove one learned word
qingwu-config --clear-user           # clear the whole learned dictionary
```

Removal, clearing and imports all stage their changes in `~/.local/share/qingwu/user.import.tsv` and **try to hot-reload a running input method immediately**: when the engine receives the reload it applies the staged edits to its in-memory counts, persists `user.tsv` and deletes the staged file. If no input method is running (or the notification fails), the staged file stays in place and is applied on the next start. `--remove-user` appends a single `#remove` directive, so a hot reload only drops the named word and **keeps counts learned during the current session for every other word**; `--clear-user` and `--import --replace` use an authoritative `#replace` snapshot. This takes effect immediately while still preventing an old instance from overwriting the edit with its stale counts on exit. `--list-user` and `--show` replay the staged directives in order, so you can verify before restarting. The tray's “清理用户词库…” entry asks for confirmation, calls `qingwu-config --clear-user` and explicitly asks the framework to hot reload; it only clears learned word counts in `user.tsv` and **does not touch custom phrases or sentence memory**.

### 💾 Backup and migration

`--export` packs the configuration, phrases and learned word counts into one JSON file; `--import` restores it on another machine. The default is **merge** (backup values win for known keys, phrases are appended with duplicates removed, matching word counts are overwritten); `--replace` restores the backup exactly. Word counts are again staged in `~/.local/share/qingwu/user.import.tsv`: a running input method hot-reloads, applies and persists them immediately; otherwise they are merged on the next start and persisted right away, so a running old instance cannot overwrite the import when it exits. Export reads the `user.tsv` already on disk; learning from the current session is written when the input method exits, so quit it first for a complete backup.

```bash
qingwu-config --export                       # writes qingwu-backup-<time>.json in the current directory
qingwu-config --export ~/qingwu-backup.json
qingwu-config --import ~/qingwu-backup.json  # merge
qingwu-config --import ~/qingwu-backup.json --replace
qingwu-config --export - | ssh other 'qingwu-config --import -'
```

The tray's “Export config and dictionary… / Import config and dictionary…” items provide native file choosers and ask for confirmation before importing.

---

## 🧰 Tray settings

`qingwu-tray` is an AppIndicator tray applet (started at login via `/etc/xdg/autostart/qingwu-tray.desktop`). It detects the running framework by DBus service name (`org.fcitx.Fcitx5` / `org.fcitx.Fcitx`). **When the input method switches to Qingwu**, a single phoenix-feather icon appears in the system tray (jade when active, muted gray-green when unfocused). The menu uses the original **nested submenus** by default (opening beside the main menu instead of in separate dialog windows); only on RK3588 boards or workareas under 720px tall does it automatically fall back to the **flat menu** — feature toggles stay one click away, layout switches in one click, page size / double pinyin / fuzzy pinyin / themes / 2027 effect use instant dialogs, and phrase editing / clearing / export / import are grouped in the “词库与备份…” immediate action dialog so restart / quit stay on screen at 1080p (`tray_menu=` in `qingwu-tray --check` reports the active mode; `QINGWU_TRAY_MENU=flat|nested` overrides it). The default nested menu is:

```text
中 / 英切换                     Chinese / English toggle
输入法                          ▸ enabled input methods (current one marked ●)
候选词个数                      ▸ 1..10 radio
候选窗布局                      ▸ vertical / horizontal radio
双拼                            ▸ full / Xiaohe / Ziranma / Microsoft / Sogou / ABC radio
模糊音                          ▸ 10 checkboxes
输入选项                        ▸ Chinese punctuation / full shape / initials / mixed pinyin /
                                  sentence composition / custom phrases / sentence memory /
                                  context reranking / default English / paired punctuation / traditional
编辑自定义短语…                 Edit custom phrases…
清理用户词库…                   Clear learned words…
备份与恢复                      ▸ Export / import config and dictionary
桌宠                            Desktop pet (show / hide)
桌宠形象                        ▸ Auto (follow input-method skin) / 梧小喵 black cat /
                                  梧小咪 New Year kitten / 鲸鱼娘·大肥鱼 whale-girl /
                                  Pure whale-girls (no keyboard) ▸ 4 art styles +
                                  Mimi outfits (10) ▸ 10 outfits /
                                  Open-source kittens (16)
皮肤                            ▸ Default + 13 Qingwu skins (14 entries), light/dark following,
                                  light/dark mappings
2027 新岁特效                    ▸ Off / Notes / Fireworks / Notes + Fireworks
诊断信息…                       Diagnostics…
重新启动 Fcitx5 / Fcitx4        Restart Fcitx5 / Fcitx4
退出托盘                        Quit tray
```

Nested submenu items and check items apply **immediately** by writing the config and requesting a hot reload. The compact root moves the 11 feature toggles into the “输入选项” submenu, keeping the old side-opening menu while avoiding GNOME Shell 42's AppIndicator issue where an overly tall menu makes submenus disappear. The RK3588 / tiny-workarea flat fallback keeps every feature toggle one click away and the layout item switching in one click; only page size, double pinyin, fuzzy pinyin, themes, pet look and the 2027 effect use **instant-apply** radio / checkbox dialogs, and phrase editing / clearing / export / import live in the “词库与备份…” immediate action dialog (no OK button, only “Close”), so the flat menu (24 rows) fits within a 1080p workarea and the bottom restart / quit entries stay visible. Message / error / confirmation dialogs and the diagnostics window use a scrollable body with fixed buttons. Dialogs are limited to and centred in the work area of the monitor under the pointer (falling back to the primary monitor); on small screens such as 1024×600 the body scrolls with a visible scrollbar and the buttons stay on screen.

Clicking an item writes `~/.config/qingwu/config.json` and requests a hot reload, so it applies **immediately**; themes write `SkinType=` on Fcitx 4 and `Theme=` on Fcitx 5 and also send `ReloadAddonConfig("classicui")` to repaint at once. With “Follow system light/dark” enabled, the tray picks a skin from the light/dark mappings; picking a skin manually turns following off.

**Fcitx 5 single-icon takeover**: on first start the tray disables `notificationitem` via `Controller1.SetAddonsState` (written to `[Behavior/DisabledAddons]`) and restarts Fcitx5 once. classic-ui then enables its XEmbed fallback tray window `Fcitx5 Tray Window`; `qingwu-tray` unmaps that window in short bursts on startup, after Fcitx5 restarts and after `--setup`, then polls `XUnmapWindow` every 2 seconds as a fallback. Only the Qingwu feather icon remains, with no duplicate Fcitx keyboard icon. Takeover state lives in `~/.config/qingwu/tray-takeover.json` so logins do not restart Fcitx5 repeatedly; `--check` reports `notificationitem_enabled`, `marker` and any legacy override file.

**Light/dark following**: every 5 seconds the tray resolves the desktop preference in this order: XDG portal `org.freedesktop.appearance/color-scheme` → GNOME `org.gnome.desktop.interface color-scheme` (`prefer-dark` / `prefer-light`) → the active `Gtk.Settings` theme name and `gtk-application-prefer-dark-theme` (also XFCE xfconf `/Net/ThemeName`) → GNOME `gtk-theme` as a fallback. GNOME's `default` means “unspecified” and is not treated as light; theme names containing `dark` / `black` / `night` / `midnight` count as dark. If the preference cannot be determined the current skin is kept. Following only works while `qingwu-tray` is running; the config keys are `theme_follow_system`, `theme_light` and `theme_dark`.

[![Tray menu and command-line hot reload](docs/images/tray.webp)](https://zizhennini.github.io/qingwu-ime/)

```bash
qingwu-tray --check        # headless check: framework / current IM / state / config / skins / takeover state / dependencies
qingwu-tray --setup        # manually disable Fcitx 4's tray + Sogou dbusmenu, or Fcitx 5's notificationitem
qingwu-tray --undo-setup   # restore the Fcitx 4 / Fcitx 5 built-in tray
```

The tray's “诊断信息…” entry shares the same headless report as `qingwu-tray --check` (framework, current IM and state, Fcitx 5 tray takeover status, config JSON, skins and light/dark follow mapping, 2027 effects, tray menu mode, icon paths and dependency availability), shows it in a dialog with one-click “Copy and close” for issue reports.

`--setup` / `--undo-setup` use the same takeover mechanism as auto-start: on Fcitx 4 they disable the built-in `notificationitem` and Sogou dbusmenu addon with user-level override files; on Fcitx 5 they call D-Bus `Controller1.SetAddonsState` to write `DisabledAddons` and restart Fcitx5 (and restore it on `--undo-setup`), cleaning up the legacy ineffective `~/.local/share/fcitx5/addon/notificationitem.conf` override.

> 🧪 **Implementation note**: if `~/.local/share/dbus-1/services/` lacks `org.kde.StatusNotifierWatcher.service`, the tray creates it at startup. In long-running sessions dbus-daemon answers activation of that name with `ServiceUnknown`, which makes libappindicator silently give up and the icon never appears (a libappindicator dbus-glib bug; worked around on Ubuntu 20.04 on 2026-11-13). The file is harmless in healthy environments.

---

## 🛠️ Build and test

Requirements: CMake ≥ 3.15, a C++17 compiler, Python 3, `dpkg-deb`, and either Fcitx 4 or Fcitx 5. Development headers can be downloaded and unpacked into `.deps/sysroot` without root; an installed Fcitx 5 development package is used directly. Fcitx 5.1.19 and later use `std::span` in their headers, so those targets switch to C++20 automatically; Fcitx 4 and older Fcitx 5 remain on C++17.

```bash
bash scripts/fetch-sdk.sh     # only needed for the first build when no SDK is installed
bash scripts/build-deb.sh     # configure -> build -> ctest -> staging -> dpkg-deb
```

Force a single frontend for CI or a one-framework package:

```bash
QINGWU_FRONTEND=fcitx4 bash scripts/build-deb.sh
QINGWU_FRONTEND=fcitx5 bash scripts/build-deb.sh
```

To try the latest local changes in your desktop session:

```bash
bash scripts/install-local.sh               # build -> install -> restart fcitx and the tray
bash scripts/install-local.sh --build-only  # build only, do not install
bash scripts/install-local.sh --no-restart  # install without restarting the IME
```

The local package version looks like `0.3.0+local.20261224.1200.e9e4ff7`, sorts above the latest release, and is still upgradable by a later official package; uncommitted changes add a `.dirty` suffix. Installation uses passwordless `sudo` when available and otherwise opens a desktop authorization prompt, then restarts fcitx and `qingwu-tray` and prints a short status summary.

Packaging uses `cmake --install` into a staging directory followed by `dpkg-deb -b -Zgzip -z1`: CPack's default xz compression takes too long on the ~127 MiB binary dictionaries, while fast gzip takes seconds. The artifact is `dist/qingwu-ime_<version>_<arch>.deb`.

Build and test directly:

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

`qingwu-eval` drives the real `Engine` in an isolated temporary profile with an empty user dictionary across the full corpus (417 cases: words / natural sentences / initials / prefixes / initials-vs-full-pinyin conflicts / zero- and low-frequency retention). It reports per-category top-1 / top-3 / top-9 and MRR, dictionary zero/low-frequency distribution, and a top-page candidate audit. The current baseline is overall top-1 97.1%, top-3 99.5%, top-9 100% and MRR 0.983 (192 sentences top-1 96.4%, top-3 100%, top-9 100%). With offline ranking v3 enabled by default (measure-phrase bigram bridging, expanded general collocations and refreshed modern-word frequencies), those 417 cases have no rank regressions: `woxiangheyibeikafei` (我想喝一杯咖啡) moves from rank 6 to rank 1, while `zhejiacantingdecaihenhaochi`, `wofangzaibaolile`, `meitianlianxibangexiaoshi`, `woyijingshoudaole` and initials `jqxx` (机器学习) move from ranks 2–4 to rank 1; former known limits `zhegecikuliyouhenduoci → 这个词库里有很多词` and `yuannisuoyuanjiechengzhen → 愿你所愿皆成真` are fixed, promoted into the formal corpus and locked in the baseline. `--baseline` compares every case's rank and fails on any regression or missing case, `--write-baseline` refreshes it, `--json` writes a machine-readable report, `--min-top1-category CATEGORY=RATIO` sets per-category top-1 floors, and `--require-top N` requires every target within the first N candidates. `tests/eval_known_limits.tsv` separately records the one still-unresolved initial-frequency ambiguity (`dsj` moves `大数据` from rank 13 to rank 8 but still picks `电视剧` first); it is not gated. `qingwu-bench` reports initialization time, average / p50 / p95 / p99 / max key latency and peak RSS as a probe, without a timing gate; `--fuzzy MASK` (0–1023) reruns the same probe with a fuzzy-pinyin mask (for example `qingwu-bench --data build/data --fuzzy 1023`). Sentence memory is on by default, but `qingwu-eval` uses an isolated empty profile, so local memory never affects it.

`qingwu-query` key escapes: `\B` Backspace, `\D` Delete, `\<` / `\>` move left/right, `\H` line start, `\]` line end, `\R` Enter, `\E` Esc, `\S` Space, `\N` / `\P` page, `\T` toggle Chinese/English; `--expect` / `--expect-commit` assert results.

Force a single frontend (simulating a one-framework machine):

```bash
cmake -S . -B build-fc4 -DQINGWU_ENABLE_FCITX5=OFF   # Fcitx 4 machine
cmake -S . -B build-fc5 -DQINGWU_ENABLE_FCITX4=OFF   # Fcitx 5 machine
```

### Test coverage

| Test | Coverage |
| --- | --- |
| `engine_regressions` | Cursor editing, shortcuts (idle and composing `Ctrl+C` / `Ctrl+V` / `Ctrl+X` / `Ctrl+A` / `Ctrl+S` / `Ctrl+F` pass through to the application, `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` undo / redo spelling edits, `Ctrl+,` / `Ctrl+.` page, `Ctrl+Backspace` clears the composition, and `Ctrl+Z` returns to the application afterwards), Caps Lock, config reload, paging, initials, punctuation, paired bracket/quote caret movement and skipping, `v` quick symbols and dates (`v1`–`v9` categories, emoji paging, relative dates, `v`-prefixed custom phrase fallback), local toolbox (arithmetic / parentheses / powers / percent, RMB uppercase edge cases, Unicode codepoints and rejected values, UUID v4, digits extending expressions, `=` commit, no frequency learning), take-character-from-word (first / last character, single-character fallback to paired punctuation, traditional phrase context), out-of-range digit selection keeping the composition, custom phrases, staged dictionary hot reload (`#replace` plus incremental `#remove` keeping other unsaved counts), syllable splitting and 10 fuzzy groups (initial/final split, whole-final matching, initial-only tails, 24-variant cap), traditional conversion (phrase priority, non-Chinese preserved, preview / commit / phrase templates, simplified frequency storage, live toggle), Chinese/English switching, frequency-scored DP sentence composition (zero-frequency fragments cannot hijack sentences, sentence-final particles win over homophones, zero-frequency whole words stay searchable, and full-word inputs do not bury exact homophones), prefix completions outranking composition, explicit `'` syllable boundaries in sentence composition, zero-frequency candidate governance, rejection of truncated or zeroed dictionary headers, wide-prefix top-16 table agreement with the full-range scan, P6 checks for bigram parsing (BOM, bad-row skipping, duplicate max weight, missing-table empty fallback), live option reload and sentence memory (hit / persistence / reload / increment on selection / disabled writes nothing / simplified storage with traditional preview conversion / 5,000-code cap pruning and least-used eviction), offline ranking v3 bridge checks (`woxiangheyibeikafei` rises from rank 6 to 1, bare measure character `年` is not used as a jump, and modern-word refresh ranks `机器学习` first for `jqxx`), and mixed-pinyin checks (`wsyige` → 我是一个, `wshi` → 我是, trailing-initial `wsyig`, `xianzc` → 现在才, ordinary prefix completion for `xianz` / `zhongg`, unchanged pure full pinyin / initials, hidden when `enable_mixed` is off, and no conflict with `enable_initials` / fuzzy pinyin / double pinyin / explicit `'` separators), and unified abbreviation sentence composition (pure initials `wmmtqgy` → 我们明天去公园, `wmmtqgyba` → 我们明天去公园吧, `wmdgsh` → 我们的故事会, `zhrmghgcl` → 中华人民共和国成立, `nmtqgy` → 你明天去公园, `bjdxjsjxy` → 北京大学计算机学院; mixed `womenmtqgy` → 我们明天去公园, `womenmtqgyba` → 我们明天去公园吧, `womenyiqiqugy` → 我们一起去公园, `wsyigexuesheng` → 我是一个学生; `enable_mixed` / `enable_initials` / `enable_sentence` switches and bigram-off fallback to 「我们的故事或」), and bigram single-character homophone rescue (reverse index records single-character targets only, out-of-top-four `皆` is rescued via `所愿 → 皆`, `愿你所愿皆成真` and `这个词库里有很多词` rank first, and disabling bigram removes that top hit) |
| `lexicon_eval` | Reproducible corpus `tests/eval_cases.tsv` (417 cases: words / sentences / initials / prefixes / initials-vs-full-pinyin conflicts / zero- and low-frequency retention); reports per-category top-1 / top-3 / top-9 / MRR, dictionary zero/low-frequency distribution and top-page candidate audit; compares every case against `tests/eval_baseline.tsv` (any rank regression or missing case fails) and writes `eval_report.json`; requires every target in the top 9, overall top-1 ≥ 95% and sentence top-1 ≥ 93%; ambiguous known limits live in `tests/eval_known_limits.tsv` |
| `bench_smoke` / `bench_fuzzy_smoke` | `qingwu-bench` isolated-profile smoke runs (default and `--fuzzy 1023`): open the dictionary and time a few keys, reporting initialization time, latency percentiles and peak RSS |
| `dictionary_*` / `shuangpin_*` / `fuzzy_z_zh` / `fuzzy_f_h` / `fuzzy_ian_iang` / `fuzzy_uan_uang` | Dictionary indexes, sentence composition, initials, mixed pinyin (`dictionary_mixed`: `wsyige` → 我是一个), Xiaohe loading and partial selection, double-pinyin conversion and end-to-end `z/zh`, `f/h`, `ian/iang` and `uan/uang` fuzzy pinyin |
| `quick_symbols` / `paired_punctuation` | `v1` symbol category and digit selection; `(` / `)` paired commit and matching-key skip |
| `quick_toolbox_calc` / `quick_toolbox_rmb` / `quick_toolbox_unicode` | End-to-end `vjs12+3*4=` → `24`, `vrmb1234.56` → RMB uppercase, `vuni4e2d` → `中` |
| `word_char_extract` | `nihao]` takes the last character `好` from the first candidate `你好` |
| `traditional_output` / `traditional_phrase` | End-to-end traditional preview and commit with `traditional` enabled (`中国→中國`), plus phrase-first mapping (`头发→頭髮`) |
| `config_backup` | `qingwu-config` JSON export / merge import / exact replace / stdin-stdout, including follow-system, 2027 effect style, paired-punctuation, traditional, `enable_memory`, `enable_bigram`, `enable_mixed` and ten-bit fuzzy mask keys, with invalid values rejected |
| `user_dict` | `qingwu-config --list-user / --remove-user / --clear-user`, incremental `#remove` directives and `#replace` snapshots, ordered replay after removal plus merge import, pending semantics and empty-dictionary messages |
| `theme_follow` | Tray light/dark skin selection, nested / flat menu structure (the flat menu stays within a 1080p workarea and has no nested submenus), plus the shared `--check` report used by “诊断信息…” and the success / failure / missing-tool paths for clearing the user dictionary; skipped when Gtk / AppIndicator is unavailable |
| `theme_audit` | Read-only audit of the 13 Fcitx 4 skins and Fcitx 5 themes: UTF-8 without BOM, Chinese/English names and descriptions, `RespectDPI` / `ScaleWithDPI`, 9-patch margins matching `ShadowPad + PanelRadius` / pill corners / `ContentMargin`, and contrast ≥ 4.5 for Fcitx 5 normal text, preedit and selected pill plus Fcitx 4 input text and hints; skipped when Pillow is unavailable |
| `skin_fx_notify` | `qingwu-2027` effect channel: key / commit datagrams carry the cursor rect and are silently dropped when the tray is not running |
| `skin_fx` | 2027 effects: fx.sock protocol, zero-width X11 caret rects plus cursor-rect fallback and screen clamping, `qingwu-2027`-only gating, all four styles, particle lifetime / cap / deterministic Cairo frames, click-through and socket cleanup; skipped without Gtk / AppIndicator / Cairo |
| `pet_notify` | Pet event channel: one datagram per key (with keysym) and per commit, silent when no pet is listening |
| `pet_ui` | Renderer binding (keys / pointer / commit, arbitrary `.kurocat` loading), position / scale / look config, frame-boundary pointer sampling and click-region throttling, Qingwu New Year 2027 skin detection and the 梧小咪 look, the 16-kitten catalog and switching menus, whale sprite loading / four expressions / gaze / commit happy / pet shy-happy / right-edge tail slap and splashes / typing blush, the 14 pure whale-girl looks’ asset / license inventory checks, matte-cutout / pixel-frame / quantized-frame / classic sprite rendering, four expressions / key bounce / commit hearts & sparkles / petting and typing blush, the no-keyboard renderer check, `--set-skin` (`whale` / `dafeiyu` plus all 14 pure whale-girls and aliases) and `--check`, socket and shutdown; skipped without Gtk |
| `fcitx_candidate_abi` | Fcitx 4 candidate ABI contract (Fcitx 4 builds only) |
| `fcitx5_end_to_end` | Real fcitx5 addon in-process end to end: activation, composition, number/mouse selection, paging, Backspace, Esc, punctuation, quick symbols, local toolbox (`-` / `=` as calculator operators while still paging outside it, RMB uppercase, Unicode, UUID), take-character-from-word, paired brackets, Caps Lock, live double-pinyin and fuzzy-pinyin switching, traditional output live toggle (candidate list and commits), config hot reload (inotify and `reloadConfig` paths), staged user-dictionary hot reload, shortcuts (application shortcut passthrough plus composing undo / redo / paging / clear), `Ctrl+Space` deactivation/reactivation |

Optional full-stack manual verification (needs Xvfb and xdotool; does not touch the user session):

```bash
apt-get download xdotool && dpkg-deb -x xdotool*.deb /tmp/xdotool-bin
xvfb-run -a bash scripts/test-fcitx5-session.sh   # real fcitx5 daemon +
                                                  # GTK input module + XTEST typing,
                                                  # screenshots to verify theme rendering
```

---

## 📦 Releases and CI

`.github/workflows/build-deb.yml` builds the following packages with a container matrix on Ubuntu 24.04 (amd64) and Ubuntu 24.04 arm64 runners:

| Distribution | Architecture | Frontend | Notes |
| --- | --- | --- | --- |
| Ubuntu 20.04 | amd64 | Fcitx 4 | builds only `fcitx-qingwu.so` |
| Ubuntu 22.04 | amd64 / arm64 | Fcitx 5 | builds only `libqingwu.so` |
| Ubuntu 24.04 | amd64 / arm64 | Fcitx 5 | builds only `libqingwu.so` |
| Ubuntu 26.04 | amd64 / arm64 | Fcitx 5 | builds only `libqingwu.so` |

Pushes to `main`, pull requests and manual runs execute configure → build → ctest → dpkg-deb and upload seven `.deb` files (four amd64 + three arm64) as Actions artifacts. Pushing a `v*` tag also creates a GitHub Release with all seven packages attached. An existing Release can be refreshed by passing its tag (for example `v0.3.0`) as the `release_tag` input of a manual run, by pushing a temporary `v0.3.0-backfill` tag, or by re-pushing the corrected tag: the workflow rebuilds all seven packages from the tag's source, replaces every asset on that Release and refreshes its notes, so the amd64 and arm64 packages always come from the same source revision. The temporary tag can be deleted afterwards.

To publish a new version, create and push a tag (the version is the tag without its leading `v`; non-tag builds use `project(qingwu-ime VERSION ...)` in `CMakeLists.txt`):

```bash
# First add the matching ## [x.y.z] section to CHANGELOG.md
git tag v0.3.0
git push origin v0.3.0
```

The Release “What's changed” text comes from the `CHANGELOG.md` section matching the tag version, written for users. If that section is missing, the workflow falls back to listing commits between the two tags.

**Processor architecture**: CI and the official `.deb` files cover both **amd64 (x86_64)** and **arm64 (aarch64)**: Ubuntu 20.04 is amd64 only (Fcitx 4), while Ubuntu 22.04 / 24.04 / 26.04 ship both architectures (Fcitx 5). arm64 packages are built natively by GitHub Actions on `ubuntu-24.04-arm` runners inside arm64 containers and run the same 44 CTest checks; they have also been verified on Orange Pi 5 and Forlinx ELF 2 (RK3588, Ubuntu 22.04 arm64) with native builds, real Fcitx 5 + GTK3 session checks (including `qingwu-2027` notes / fireworks placement and the flat tray menu) and `.deb` installation. The source uses `CMAKE_LIBRARY_ARCHITECTURE` for Fcitx library paths and takes the package architecture from the host's `dpkg --print-architecture`; no architecture is hardcoded.

Downloads: <https://github.com/zizhennini/qingwu-ime/releases>

---

## 🐛 Known limitations and troubleshooting

### 🔤 Why does a light tap on Shift deactivate the whole input method in Fcitx 5?

That is not a Qingwu bug. Fcitx 5 follows the framework-global convention: a light tap on Shift (the global `AltTriggerKeys`, `Shift_L` by default) or `Ctrl+Space` toggles the entire input method at the core level, exactly like other Fcitx 5 input methods. The Qingwu addon does not implement an English submode on Fcitx 5; `default_english` only applies to Fcitx 4.

### 🧩 Which wins when initials and full pinyin conflict?

Initial keys are generated from **the first letter of every Chinese character**: `办公室` → `bgs`, `中华人民共和国` → `zhrmghg`, `一年` → `yn`. When the same input can be read both as a full-pinyin prefix and as initials (for example `sh` is both a prefix of 「是」… and the initials of 「说话」), the two share one tier and frequency decides: `sh` still leads with common full-pinyin words such as 「是」, while common initials such as `nh` → 「你好」「女孩」 rank above rare zero-frequency full-prefix completions. The build script also re-segments the base dictionary's `syllable_ids` by character count: it occasionally split `gong` as `g:o:n:g` (办公室 once produced `bongs`) or merged two syllables into one (图案's `tuan`); those initial keys are now fixed. Full pinyin and sentence composition are unaffected.

### 🖥️ The tray icon does not appear?

1. After installing the deb, autostart needs a **fresh login**; for the current session run `qingwu-tray &` manually
2. The tray icon only appears while Qingwu is active; without qingwu-tray the tray shows only Fcitx's own icon, whose right-click menu naturally has no Qingwu theme entry
3. `qingwu-tray --check` shows the current framework, input method state, config and skin list

### 📦 Why is the package about 54 MB?

Mostly the two binary dictionaries totalling about 127 MiB (72.8 MiB / 1,911,189 main index entries and 53.9 MiB / 1,906,400 initials index entries, including the wide-prefix top-16 index tables), gzip-compressed to a package of about 54 MB. The dictionaries are mmap'ed read-only and paged in on demand rather than loaded whole into resident memory.

### 🐞 Reporting issues

Please open an [issue](https://github.com/zizhennini/qingwu-ime/issues); Chinese bug-report and feature-request forms are provided. Include the output of `qingwu-tray --check` (or the tray's “诊断信息…”), your distribution and your Fcitx version; that makes diagnosis much easier. Remove private information before uploading logs, configs or screenshots.

---

## 🗂️ Project layout

```text
qingwu-ime/
├── src/
│   ├── core/              # engine: dictionary / composition / double pinyin / punctuation / config (no Fcitx dependency)
│   ├── fcitx/             # Fcitx 4 adapter
│   └── fcitx5/            # Fcitx 5 adapter
├── data/
│   ├── qingwu-extra.tsv   # curated Qingwu brand, AI, developer-tool and technology terms (1,504 entries, merged at build time)
│   ├── qingwu-full.tsv.gz # full untagged phrases with generated readings (merged at build time)
│   ├── qingwu-bigrams.tsv # offline general word-bigram collocation table (copied to data dir at build time)
│   ├── skins/             # 13 Fcitx 4 skins (committed generated artifacts)
│   └── fcitx5-themes/     # matching Fcitx 5 themes (converted by script)
├── scripts/               # build, packaging, dictionary/skin generation, screenshots, qingwu-config / qingwu-tray
├── tools/                 # qingwu-query, engine regressions and fcitx5 end-to-end tests
├── packaging/             # deb control / postinst / postrm
├── docs/                  # GitHub Pages demo and README screenshots
├── vendor/                # base dictionary and third-party license notices
└── CMakeLists.txt
```

---

## 📄 License

This port keeps the upstream **GPL-3.0-only** license; dictionary data comes from rime-ice (GPL-3.0-only), full-phrase pinyin annotations used pypinyin (MIT, see `vendor/licenses/data/pypinyin-MIT.txt`), and optional traditional output uses OpenCC 1.1.3 simplified-to-traditional mappings (Apache-2.0, see `vendor/licenses/data/OpenCC-Apache-2.0.txt`). See `vendor/licenses/`, the upstream `NOTICE` and `THIRD_PARTY_NOTICES.txt` for full notices. Fcitx 4 / Fcitx 5 headers and link stubs come from system packages and are used for building only; they are not distributed in the deb.

Skins are partly derived from [qingjian](https://github.com/qingjian-team/qingjian) (GPL-3.0-or-later; see the headers of `scripts/generate_skin.py` and `scripts/generate_fcitx5_themes.py` and the third-party notices).

---

## 🧧 Qingwu New Year 2027 · Acknowledgements

> 🏮 Qingwu stands on these open-source projects; thanks to their authors and communities. All reference projects, upstream sources and third-party acknowledgements are collected here.

| Project | Role in Qingwu |
| --- | --- |
| [Zhiyi IME (Windows)](https://github.com/dd1000001000/zhiyi_ime) | Pinyin dictionary, double-pinyin schemas, reference for composition / initials / punctuation behavior |
| [Zhiyi IME Linux port](https://github.com/xinwf/zhiyi-ime-linux) | Direct upstream and branch base of this project |
| [Fcitx](https://github.com/fcitx/fcitx) / [Fcitx 5](https://github.com/fcitx/fcitx5) | Input method framework, classic-ui theme format, testfrontend end-to-end test infrastructure |
| [Qingjian IME](https://github.com/qingjian-team/qingjian) | Source of the five classic-palette skins (`qingwu-qingjian*`); its rounded-card style also inspired the Qingwu originals |
| [KuroCat](https://github.com/chanke17/KuroCat) | MIT Cairo renderer, CatPhysics and `.kurocat` / `.kurokb` skin parsing for the desktop pet; 梧小咪 is recoloured from that MIT example `curve-regions-demo.kurocat` (attribution in `third_party/kurocat/NOTICE.txt` and `data/pet/NOTICE.txt`) |
| [qianyiai/KuroCat](https://github.com/qianyiai/KuroCat) | MIT dafeiyu sprites (`notail_*.webp`) and renderer implementation (DaFeiYuRenderer) for the whale-girl 鲸鱼娘·大肥鱼; Qingwu converts the sprites to PNG and ports the behaviour as an independent render branch (see `data/pet/whale/NOTICE.txt`) |
| [PC2005-cloud/dsh-pet](https://github.com/PC2005-cloud/dsh-pet) | Source animation assets and character design notes for the whale-girl 大肥鱼 / 溟月 (MIT runtime sprites) |
| [QCYTSN/dsh-dafeiyu](https://github.com/QCYTSN/dsh-dafeiyu) | Repackaged `dsh-pet` MIT runtime sprites (`assets/pet/`, excluding restricted `legacy/` frames) and upstream license notice |
| [rime-ice](https://github.com/iDvel/rime-ice) | Dictionary data source (GPL-3.0-only) |
| [nlohmann/json](https://github.com/nlohmann/json) | JSON parsing in `src/core/config.cpp` (MIT) |
| [Fcitx5 Material Color](https://github.com/hosxy/Fcitx5-Material-Color) | Design reference for spacing, corners and solid capsule highlight hierarchy in the Qingwu originals (MIT, no assets reused) |
| [Catppuccin](https://github.com/catppuccin/catppuccin) / [Nord](https://github.com/nordtheme/nord) | Color-reference inspiration for dark themes such as “Qingwu Ink Jade” (MIT, no assets reused) |
| [BongoCat](https://github.com/ayangweb/BongoCat) | Inspiration for the cat-head logo and warm cream palette of “Qingwu Keycat” (Apache-2.0, no models or artwork reused) |
| [Tokyo Night](https://github.com/enkia/tokyo-night-vscode-theme) / [Everforest](https://github.com/sainnhe/everforest) / [Rosé Pine](https://github.com/rose-pine/rose-pine-theme) | Color-reference inspiration for “Qingwu Starport / Moss / Sakura Mist” (MIT, no assets reused) |
| [Noto Sans CJK](https://github.com/notofonts/noto-cjk) | Font used to generate skins / tray icons (SIL OFL-1.1, build time only) |
| [pypinyin](https://github.com/mozillazg/python-pinyin) | Full-pinyin readings for upstream `code=100` phrases (MIT, used only to generate `data/qingwu-full.tsv.gz`; no code redistributed) |
| [OpenCC](https://github.com/BYVoid/OpenCC) | Simplified-to-traditional character/phrase mapping data for optional traditional output (Apache-2.0, see `vendor/licenses/data/OpenCC-Apache-2.0.txt`) |

### Community kitten skins (KuroCat Skin Workshop)

These 16 `.kurocat` desktop-pet skins are community submissions from [KuroCat Skin Workshop](https://workshop.kurocat.cc/skins/); each remains the work of its author and is redistributed unchanged with the Qingwu pet. Sources, author links and a copy of the upstream license are in `data/pet/skins/NOTICE.txt`:

| Skin | Author | Skin | Author |
| --- | --- | --- | --- |
| 芝麻酥 | 刀剑领域大神 | 齐司礼 | 笨鸟小姐 |
| 燕尾服奶牛猫 | 江河 | 心动奶牛猫 | LLL0419 |
| 拉普兰德 | 章鱼猫 | 最屌的jiojio | 嗨海苔 |
| 白手套小黑猫 | Ningning | 元咪 | 木木鸟木 |
| pink小咪 | 绻绻 | 喜马拉雅猫 | jojo |
| 糯米团 | 枪破层云 | 蓝山双布偶猫 | 干饭小猫 |
| 怪物猎人：旅人・伊卡鲁 | ichenpipi | Togawa Sakicat | 602tuan |
| 星期日小不点猫猫 | youmeng | 奶蛙 | hh |

### Whale-girl 鲸鱼娘·大肥鱼 (大肥鱼 / 溟月)

The four sprites in `data/pet/whale/` (`notail_idle.png`, `notail_blink.png`, `notail_shy.png`, `notail_happy2.png`) are converted losslessly to PNG from the MIT-licensed dafeiyu sprites and implementation in [qianyiai/KuroCat](https://github.com/qianyiai/KuroCat); the source animation assets come from [PC2005-cloud/dsh-pet](https://github.com/PC2005-cloud/dsh-pet) and were repackaged by [QCYTSN/dsh-dafeiyu](https://github.com/QCYTSN/dsh-dafeiyu) (MIT runtime frames only, no restricted `legacy/` assets). The original character 溟月 was created by **上善无形 (@上善无形)** and the DeepSeek maid redesign by **ZipZipPipe (@ZipZipPipe)**; upstream marks the character-design statement as CC BY-NC-SA 4.0, while Qingwu uses only sprites explicitly released under MIT and keeps every attribution — if you redistribute or adapt the character, comply with both the upstream character-design statement and the MIT license. The full attribution chain, license and conversion notes are in `data/pet/whale/NOTICE.txt` and `data/pet/whale/LICENSE-MIT.txt`; Qingwu's own whale render branch and interaction code are distributed under the project's GPL-3.0-only license.

### Pure whale-girls (community 二创 art)

The 14 looks under “纯鲸鱼娘（无键盘）” come from four independent creators’ permissively licensed community fan art; Qingwu only converts formats and renders them without a keyboard. Each pack keeps the upstream license verbatim; full source URLs, commit hashes and modification notes are in `data/pet/pure/NOTICE.txt`:

- **Classic maid 鲸鱼娘·沧海（经典女仆）** (`whale-classic`): reuses the MIT sprites in `data/pet/whale/` (attribution chain above); no new sprite files, only the pure render branch’s procedural maid sleeves, whale tail, Live2D eye gaze, blush and particles.
- **Hoodie with pillow 鲸鱼娘·抱枕（连帽卫衣）** (`whale-pillow`): artwork from [Er1c0v0/dsh-whale-pet](https://github.com/Er1c0v0/dsh-whale-pet) (commit `2e10c80`) under **CC BY 4.0** (© Er1c0v0, `data/pet/pure/pillow/CC-BY-4.0.txt`), code MIT; Qingwu removed the edge-connected near-white background with alpha feathering and fringe unblending, cropped foregrounds, normalised the baseline and split the wave strip into two poses.
- **Pixel animation 鲸鱼娘·像素（像素动画）** (`whale-pixel`): pixel art by [lhh010/dsh-ui-whale](https://github.com/lhh010/dsh-ui-whale) under **BSD-3-Clause** (© 2026 lhh010), collected via [GHSYES/dsh-whale-girl-pet](https://github.com/GHSYES/dsh-whale-girl-pet) (commit `1147bae`) and [鲸娘像素表情集](https://dshtui.com/pets/whale-girl-emoji/); Qingwu decoded 552×528 GIFs (8× logical 69×66 pixels) to 69×66 PNG frames rendered at 4× nearest and **intentionally excluded `05-typing.gif` because it contains a keyboard**.
- **Hand-drawn watercolour 鲸鱼娘·水彩（手绘捧杯）** (`whale-watercolor`): from [Gjs9178U/dsh-pet-indesktop](https://github.com/Gjs9178U/dsh-pet-indesktop) (commit `2741aba`, **BSD-3-Clause** © 2026 Gjs9178U); the artwork carries an **OleapCrow** artist mark. Only `deepsea.png` (420×409) is included byte-for-byte; the other seven palette recolours are excluded.
- **Mimi outfits (10 looks)** (`mimi-*`): from [mekos2772/dsh-plugin-mimi](https://github.com/mekos2772/dsh-plugin-mimi) (commit `12c369d`, **MIT** © 2026 milkuovo); Qingwu resized the 256×384 WebP frames to 160×240 and quantized them to 256-colour PNGs with alpha preserved — idle uses every second of 122 frames (61 frames at 166 ms/frame), and wave / shy each sample 12 evenly spaced frames at 130 ms/frame.

### Assets reused from Zhiyi IME

| Asset | How it is used |
| --- | --- |
| Upstream pinyin dictionary (`pinyin.dict.db.zip`) | `scripts/build_dictionary.py` cleans it and rebuilds the initials keys at build time, merging `data/qingwu-extra.tsv` (1,504 curated Qingwu brand, AI, developer-tool and specialist technology terms) and the full phrase supplement `data/qingwu-full.tsv.gz` into 1,911,189 main entries and 1,906,400 initials entries, plus a top-16 candidate table for 15,850 wide prefixes |
| Untagged upstream phrases (`code=100`) | `scripts/generate_full_lexicon.py` annotates them with pypinyin readings and writes `data/qingwu-full.tsv.gz` (9.0 MiB, committed to the repository; pypinyin is only needed to regenerate that file), merged directly at build time |
| Pinyin / double-pinyin schemas `schemas/*.schema.json` | Installed as-is and parsed at runtime for double-pinyin mapping |
| Legal syllable set (`spellings` table) | Generates `qingwu.syllables` for syllable splitting |
| `default.json` / `themes.json` / `punctuation.json` / English word list | Installed as-is |
| Binary dictionary design (fixed-width POD + mmap + prefix / initials indexes) | Reimplemented as a self-describing format following `docs/dictionary.md` |
| Product behavior for composition, initials, fuzzy pinyin, learning, Chinese punctuation and double pinyin | Implemented from upstream documentation and schemas |

> ℹ️ **Not ported**: the Windows TSF/IMM frontend, named pipes + IOCP, Direct2D candidate window, Win32 settings UI, NSIS installer, WinHTTP/BCrypt updater, DirectML inference, Laya context recommendation model, offline translation, voice input, taskbar menu, auto-update, backup/migration GUI and IMM compatibility layer are outside this port. They are replaced by the Fcitx addon, the framework's candidate window, `qingwu-config` and the deb package. Qingwu ships its own optional local word-bigram reranker and sentence memory, unrelated to the Laya model.
