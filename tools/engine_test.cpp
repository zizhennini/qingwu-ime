// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Engine-level regression tests for behaviour that the CLI probe cannot reach
// easily: shuangpin loading/reloading, partial candidate selection and the
// page-size guard. Each scenario gets its own Engine because the config is
// read from XDG_CONFIG_HOME at initialize()/reload time.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "core/engine.h"

namespace {

int failures = 0;

#define CHECK_MSG(cond, msg)                                                  \
    do {                                                                      \
        if (!(cond)) {                                                        \
            std::fprintf(stderr, "FAIL(line %d): %s (%s)\n", __LINE__, #cond, \
                         msg);                                                \
            ++failures;                                                       \
        }                                                                     \
    } while (0)
#define CHECK(cond) CHECK_MSG(cond, "")

void write_config(const std::string& config_home, const std::string& json) {
    // XDG_CONFIG_HOME/qingwu may not exist in a fresh build tree.
    ::mkdir(config_home.c_str(), 0755);
    ::mkdir((config_home + "/qingwu").c_str(), 0755);
    std::ofstream out(config_home + "/qingwu/config.json", std::ios::trunc);
    out << json << "\n";
}

void write_phrases(const std::string& config_home, const std::string& text) {
    std::ofstream out(config_home + "/qingwu/phrases.tsv", std::ios::trunc);
    out << text;
}

qingwu::Key ch(char c) {
    qingwu::Key key;
    key.kind = qingwu::KeyKind::kChar;
    key.ch = c;
    return key;
}

std::string type(qingwu::Engine& engine, const std::string& keys) {
    std::string commits;
    for (char c : keys) commits += engine.process(ch(c)).commit;
    return commits;
}

std::string type_digit(qingwu::Engine& engine, char digit) {
    qingwu::Key key;
    key.kind = qingwu::KeyKind::kDigit;
    key.ch = digit;
    return engine.process(key).commit;
}

std::string type_space(qingwu::Engine& engine) {
    qingwu::Key key;
    key.kind = qingwu::KeyKind::kSpace;
    return engine.process(key).commit;
}

std::string type_punct(qingwu::Engine& engine, char c) { return type(engine, {c}); }

bool contains(const std::vector<qingwu::Candidate>& list, const std::string& text) {
    for (const auto& c : list) {
        if (c.text == text) return true;
    }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr,
                     "usage: %s DATA_DIR CONFIG_HOME USER_DIR\n", argv[0]);
        return 2;
    }
    const std::string data_dir = argv[1];
    const std::string config_home = argv[2];
    const std::string user_dir = argv[3];
    setenv("XDG_CONFIG_HOME", config_home.c_str(), 1);

    // ---- dictionary index properties --------------------------------------
    {
        qingwu::Dictionary dict;
        CHECK_MSG(dict.open(data_dir + "/qingwu.dict.bin"),
                  "open dictionary directly");
        // "sh" spans more than 40k sorted entries; the old fixed scan cap
        // silently dropped 说 from the prefix candidates.
        bool has_shuo = false;
        for (const auto& c : dict.prefix("sh", 16)) {
            if (c.text == "说") has_shuo = true;
        }
        CHECK_MSG(has_shuo, "wide prefix scan keeps 说");

        // A 29-byte code must still be found by the greedy sentence composer;
        // it used to probe only prefixes up to 24 bytes.
        const std::string long_code = "quanmianjianshexiaokangshehui";
        std::size_t consumed = 0;
        qingwu::DictCandidate best;
        CHECK_MSG(dict.longest_prefix_word(long_code, &consumed, &best),
                  "longest_prefix_word finds >24-byte code");
        CHECK_MSG(consumed == long_code.size(), "consumed the whole long code");
        CHECK_MSG(best.text == "全面建设小康社会", "long code text");
    }

    // ---- full pinyin still works ------------------------------------------
    write_config(config_home, "{}");
    {
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize");
        type(engine, "nihao");
        CHECK_MSG(contains(engine.visible_candidates(), "你好"), "full pinyin");
        CHECK_MSG(type_space(engine) == "你好", "space selects 你好");
    }

    // ---- supplementary lexicon, low-frequency words and rare characters --
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize lexicon");
        type(engine, "qingwu");
        CHECK_MSG(!engine.visible_candidates().empty() &&
                      engine.visible_candidates().front().text == "青梧",
                  "curated 青梧 outranks homophones");
        engine.reset();
        type(engine, "qingwushurufa");
        CHECK_MSG(!engine.visible_candidates().empty() &&
                      engine.visible_candidates().front().text == "青梧输入法",
                  "curated 青梧输入法 exact match");
        engine.reset();
        type(engine, "linux");
        CHECK_MSG(contains(engine.visible_candidates(), "Linux"),
                  "Latin supplement is searchable");
        engine.reset();
        type(engine, "aqin");
        CHECK_MSG(contains(engine.visible_candidates(), "吖嗪"),
                  "low-frequency valid word retained");
        engine.reset();
        type(engine, "cei");
        CHECK_MSG(contains(engine.visible_candidates(), "𤭢"),
                  "extension-plane character retained");
    }

    // ---- selecting a candidate once promotes it within its tier -----------
    {
        write_config(config_home, "{}");
        const std::string learn_dir = user_dir + "-learn";
        ::mkdir(learn_dir.c_str(), 0755);
        {
            std::ofstream fresh(learn_dir + "/user.tsv", std::ios::trunc);
        }
        std::string chosen;
        {
            qingwu::Engine first;
            CHECK_MSG(first.initialize(data_dir, learn_dir),
                      "initialize learning writer");
            type(first, "sh");
            const auto list = first.visible_candidates();
            CHECK_MSG(list.size() >= 4, "enough candidates to test ranking");
            chosen = first.select_visible(3);
            CHECK_MSG(!chosen.empty() && chosen != "是",
                      "selected a non-default candidate");
            CHECK_MSG(first.save(), "save learned count");
        }
        {
            qingwu::Engine second;
            CHECK_MSG(second.initialize(data_dir, learn_dir),
                      "initialize learning reader");
            type(second, "sh");
            const auto list = second.visible_candidates();
            CHECK_MSG(!list.empty() && list.front().text == chosen,
                      "one selection promotes the learned candidate");
        }
    }

    // ---- arrow keys edit the composition caret ----------------------------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize editing");
        type(engine, "nihao");
        CHECK_MSG(engine.cursor() == 5, "caret starts at the end");

        qingwu::Key left;
        left.kind = qingwu::KeyKind::kLeft;
        engine.process(left);
        engine.process(left);
        CHECK_MSG(engine.cursor() == 3, "left moves the caret");
        CHECK_MSG(engine.preedit() == "nihao", "moving keeps the spelling");

        // Insert a stray letter mid-composition and delete it again: this is
        // the "nihvoai" repair path. Candidates must be rebuilt from the
        // corrected spelling.
        type(engine, "x");
        CHECK_MSG(engine.preedit() == "nihxao", "letter inserted at caret");
        CHECK_MSG(engine.cursor() == 4, "caret follows the insertion");
        qingwu::Key backspace;
        backspace.kind = qingwu::KeyKind::kBackspace;
        engine.process(backspace);
        CHECK_MSG(engine.preedit() == "nihao", "backspace deletes at caret");
        CHECK_MSG(engine.cursor() == 3, "caret follows backspace");
        CHECK_MSG(contains(engine.visible_candidates(), "你好"),
                  "candidates refreshed after editing");

        // Home/End plus Delete: Delete removes the character after the caret,
        // unlike Backspace which removes the one before it.
        qingwu::Key home;
        home.kind = qingwu::KeyKind::kHome;
        engine.process(home);
        CHECK_MSG(engine.cursor() == 0, "home moves to the start");
        qingwu::Key del;
        del.kind = qingwu::KeyKind::kDelete;
        engine.process(del);
        CHECK_MSG(engine.preedit() == "ihao", "delete removes after caret");
        CHECK_MSG(engine.cursor() == 0, "delete keeps the caret");
        qingwu::Key end;
        end.kind = qingwu::KeyKind::kEnd;
        engine.process(end);
        CHECK_MSG(engine.cursor() == 4, "end moves to the end");

        // Navigation while idle belongs to the application, not the IME.
        engine.reset();
        const auto idle = engine.process(left);
        CHECK_MSG(!idle.consumed, "left is forwarded when not composing");
        CHECK_MSG(engine.preedit().empty(), "no composition after idle left");
    }

    // ---- Caps Lock commits literal Latin letters --------------------------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize caps lock");
        qingwu::Key caps;
        caps.kind = qingwu::KeyKind::kChar;
        caps.ch = 'n';
        caps.caps_lock = true;
        CHECK_MSG(engine.process(caps).commit == "N", "caps lock uppercase");
        CHECK_MSG(engine.preedit().empty(),
                  "caps lock leaves no composition");

        caps.shift = true;
        CHECK_MSG(engine.process(caps).commit == "n",
                  "shift+caps lock lowercases");

        // A pending spelling is flushed before the literal letter, just like
        // punctuation does.
        caps.shift = false;
        type(engine, "nihao");
        const auto flushed = engine.process(caps);
        CHECK_MSG(flushed.commit == "nihaoN",
                  "caps lock flushes the composition");
        CHECK_MSG(engine.preedit().empty(),
                  "composition cleared after caps lock");
    }

    // ---- shuangpin (xiaohe) loads and converts ----------------------------
    // "nihc" is n+i (ni) and h+c (hao) in xiaohe.
    write_config(config_home, "{\"shuangpin\": \"xiaohe\"}");
    {
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize xiaohe");
        type(engine, "nihc");
        CHECK_MSG(contains(engine.visible_candidates(), "你好"),
                  "xiaohe conversion");
        CHECK_MSG(type_space(engine) == "你好", "xiaohe commit");
    }

    // ---- partial selection must not underflow -----------------------------
    // "zhzh" is 张张 in xiaohe: two keys (z+h) expand to a five-letter
    // syllable, so the raw key count is smaller than the pinyin length. Picking
    // a single-character candidate used to compute raw_input_.size() -
    // remaining.size() and throw std::out_of_range.
    {
        qingwu::Engine probe;
        CHECK_MSG(probe.initialize(data_dir, user_dir), "initialize partial");
        type(probe, "zhzh");
        const std::size_t preedit = probe.preedit().size();
        const auto candidates = probe.visible_candidates();
        // consumed is measured in pinyin bytes; in shuangpin the pinyin is
        // longer than the raw keys, so compare against the largest candidate
        // span instead of the preedit length.
        std::size_t full_span = 0;
        for (const auto& c : candidates) {
            if (c.consumed > full_span) full_span = c.consumed;
        }
        std::size_t partial = candidates.size();
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].consumed > 0 && candidates[i].consumed < full_span) {
                partial = i;
                break;
            }
        }
        CHECK_MSG(partial < candidates.size(), "no partial candidate for zhzh");

        // 1) Candidate window click (CandidateWord::select -> select_visible).
        qingwu::Engine mouse;
        CHECK_MSG(mouse.initialize(data_dir, user_dir), "initialize mouse");
        type(mouse, "zhzh");
        const std::string clicked = mouse.select_visible(partial);
        CHECK_MSG(!clicked.empty(), "partial candidate commits (mouse)");
        CHECK_MSG(mouse.preedit().size() < preedit, "remainder kept (mouse)");

        // 2) Digit key (Engine::process path).
        qingwu::Engine keyboard;
        CHECK_MSG(keyboard.initialize(data_dir, user_dir), "initialize keyboard");
        type(keyboard, "zhzh");
        const char digit = partial < 9 ? static_cast<char>('1' + partial) : '0';
        const std::string typed = type_digit(keyboard, digit);
        CHECK_MSG(!typed.empty(), "partial candidate commits (digit)");
        CHECK_MSG(keyboard.preedit().size() < preedit, "remainder kept (digit)");
    }

    // ---- switching back to full pinyin drops the stale scheme -------------
    {
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize reload");
        type(engine, "zhzh");
        CHECK_MSG(engine.candidate_count() > 0, "xiaohe active before reload");
        write_config(config_home, "{\"shuangpin\": \"\"}");
        engine.reload_config();
        engine.reset();  // drop the "zhzh" composition left from the probe
        type(engine, "vv");
        // "vv" is zhui in xiaohe; as raw full pinyin it is not a syllable.
        CHECK_MSG(engine.candidate_count() == 0, "stale shuangpin table cleared");
        CHECK_MSG(type_space(engine) == "vv", "raw input still committable");
    }

    // ---- reloading a partial config restores defaults ---------------------
    {
        qingwu::Engine engine;
        write_config(config_home,
                     "{\"page_size\": 3, \"layout\": \"horizontal\","
                     " \"shuangpin\": \"xiaohe\"}");
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize partial");
        CHECK_MSG(engine.config().layout == "horizontal",
                  "horizontal after initialize");
        CHECK_MSG(engine.config().page_size == 3, "page_size after initialize");
        write_config(config_home, "{\"page_size\": 7}");
        engine.reload_config();
        CHECK_MSG(engine.config().layout == "vertical",
                  "absent layout falls back to vertical");
        CHECK_MSG(engine.config().page_size == 7, "present page_size applied");
        CHECK_MSG(engine.config().shuangpin.empty(),
                  "absent shuangpin falls back to full pinyin");
    }

    // ---- page_size 0 must not divide by zero ------------------------------
    {
        qingwu::Engine engine;
        write_config(config_home, "{\"page_size\": 0}");
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize page size");
        type(engine, "nihao");
        CHECK_MSG(engine.page_count() >= 1, "page count with clamped page size");
        CHECK_MSG(!engine.visible_candidates().empty(), "visible page");
    }

    // ---- an apostrophe forces syllable segmentation -----------------------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize apostrophe");
        type(engine, "xi'an");
        const auto page0 = engine.visible_candidates();
        CHECK_MSG(contains(page0, "西安"), "xi'an segments to 西安");
        CHECK_MSG(!page0.empty() && page0.front().text == "西安",
                  "segmented word ranks first");

        // Selecting a single character leaves the tail of the spelling (with
        // its separator) usable: type a letter and candidates must come back.
        std::size_t span = 0;
        for (const auto& c : page0) {
            if (c.consumed > span) span = c.consumed;
        }
        bool selected = false;
        for (int page = 0; page < engine.page_count() && !selected; ++page) {
            const auto list = engine.visible_candidates();
            for (std::size_t i = 0; i < list.size(); ++i) {
                if (list[i].consumed == 0 || list[i].consumed >= span) continue;
                selected = !engine.select_visible(i).empty();
                break;
            }
            if (selected) break;
            qingwu::Key next;
            next.kind = qingwu::KeyKind::kPageDown;
            engine.process(next);
        }
        CHECK_MSG(selected, "partial candidate across separator");
        CHECK_MSG(!engine.preedit().empty(), "tail spelling kept in preedit");
        CHECK_MSG(engine.preedit().front() != '\'',
                  "no leading separator in the remaining preedit");
        type(engine, "g");
        CHECK_MSG(engine.candidate_count() > 0,
                  "tail spelling still resolves after partial selection");
    }

    // ---- quotes keep independent open/close state -------------------------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize quotes");
        CHECK_MSG(type_punct(engine, '\'') == "‘", "open single quote");
        CHECK_MSG(type_punct(engine, '"') == "“", "open double quote");
        CHECK_MSG(type_punct(engine, '\'') == "’", "close single quote");
        CHECK_MSG(type_punct(engine, '"') == "”", "close double quote");
    }

    // ---- English toggle keeps the pending composition ---------------------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize toggle");
        type(engine, "nihao");
        qingwu::Key toggle;
        toggle.kind = qingwu::KeyKind::kToggleEnglish;
        const auto result = engine.process(toggle);
        CHECK_MSG(result.commit == "nihao", "toggle commits pending raw input");
        CHECK_MSG(engine.preedit().empty(), "composition cleared after toggle");
    }

    // ---- custom phrases: exact code wins, templates expand on commit ------
    {
        write_config(config_home, "{}");
        write_phrases(config_home,
                      "# comment\n"
                      "zg\t中华民国\n"
                      "rq\t今天是{cn_date}\n"
                      "dz\t第一\n"
                      "dz\t第二\n"
                      "bad1\t无效编码\n");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize phrases");
        type(engine, "zg");
        const auto page0 = engine.visible_candidates();
        CHECK_MSG(!page0.empty() && page0.front().text == "中华民国",
                  "phrase outranks the dictionary");
        CHECK_MSG(type_space(engine) == "中华民国", "phrase commits");

        qingwu::Engine template_engine;
        CHECK_MSG(template_engine.initialize(data_dir, user_dir),
                  "initialize template");
        type(template_engine, "rq");
        const std::string preview = template_engine.visible_candidates().front().text;
        CHECK_MSG(preview == "今天是{cn_date}", "template shown as-is");
        const std::string expanded = type_digit(template_engine, '1');
        CHECK_MSG(expanded.rfind("今天是", 0) == 0, "cn_date prefix");
        const std::string suffix = "日";
        CHECK_MSG(expanded.size() > suffix.size() &&
                      expanded.compare(expanded.size() - suffix.size(),
                                       suffix.size(), suffix) == 0,
                  "cn_date suffix");
        CHECK_MSG(expanded.find('{') == std::string::npos, "template expanded");

        qingwu::Engine order_engine;
        CHECK_MSG(order_engine.initialize(data_dir, user_dir),
                  "initialize phrase order");
        type(order_engine, "dz");
        const auto order = order_engine.visible_candidates();
        CHECK_MSG(order.size() >= 2 && order[0].text == "第一" &&
                      order[1].text == "第二",
                  "same-code phrases keep file order");
    }

    // ---- custom phrases honour the enable flag and reload -----------------
    {
        write_phrases(config_home, "zg\t中华民国\n");
        write_config(config_home, "{\"enable_phrases\": false}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize phrases off");
        type(engine, "zg");
        CHECK_MSG(!contains(engine.visible_candidates(), "中华民国"),
                  "disabled phrases are ignored");

        write_config(config_home, "{}");
        engine.reload_config();
        engine.reset();
        type(engine, "zg");
        CHECK_MSG(!engine.visible_candidates().empty() &&
                      engine.visible_candidates().front().text == "中华民国",
                  "reload picks the phrase up");
        write_phrases(config_home, "");
        engine.reload_config();
        engine.reset();
        type(engine, "zg");
        CHECK_MSG(!contains(engine.visible_candidates(), "中华民国"),
                  "reload drops a removed phrase");
    }

    // ---- a staged dictionary import is merged once, then removed ----------
    {
        write_config(config_home, "{}");
        const std::string import_dir = user_dir + "-import";
        ::mkdir(import_dir.c_str(), 0755);
        const std::string pending = import_dir + "/user.import.tsv";
        {
            std::ofstream out(pending, std::ios::trunc);
            out << "#replace\n这个\t1000000\n";
        }
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, import_dir), "initialize import");
        std::ifstream leftover(pending);
        CHECK_MSG(!leftover.good(), "staged dictionary consumed");
        type(engine, "zg");
        const auto page = engine.visible_candidates();
        CHECK_MSG(!page.empty() && page.front().text == "这个",
                  "imported frequency wins");
        // The merged snapshot is persisted at startup, not only on exit.
        std::ifstream saved(import_dir + "/user.tsv");
        CHECK_MSG(saved.good(), "import persisted to user.tsv");
    }

    if (failures) {
        std::fprintf(stderr, "%d engine assertion(s) failed\n", failures);
        return 1;
    }
    std::printf("engine tests passed\n");
    return 0;
}
