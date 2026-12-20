// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Engine-level regression tests for behaviour that the CLI probe cannot reach
// easily: shuangpin loading/reloading, partial candidate selection and the
// page-size guard. Each scenario gets its own Engine because the config is
// read from XDG_CONFIG_HOME at initialize()/reload time.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "core/engine.h"
#include "core/toolbox.h"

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

    // ---- syllable split and fuzzy variants ---------------------------------
    {
        qingwu::PinyinTable table;
        CHECK_MSG(table.load(data_dir + "/qingwu.syllables"),
                  "load syllable table");
        using Parts = std::vector<std::string>;
        const Parts ni_h{"ni", "h"};
        const Parts zhong_g{"zhong", "g"};
        const Parts zho{"zho"};
        CHECK_MSG(table.split("nih") == ni_h,
                  "split keeps complete leading syllables before a partial tail");
        CHECK_MSG(table.split("zhongg") == zhong_g,
                  "split keeps zhong before an incomplete final syllable");
        CHECK_MSG(table.split("zho") == zho,
                  "split keeps an incomplete first syllable whole");
        // Every minimal syllable boundary is reachable: nimenanjing offers
        // ni-men-an-jing (4 syllables) as well as ambiguous junctions.
        const auto min_counts = table.min_syllable_counts("nimenanjing");
        CHECK_MSG(min_counts.size() == 12 && min_counts[0] == 0 &&
                      min_counts[5] == 2 && min_counts[7] == 3 &&
                      min_counts[11] == 4,
                  "min_syllable_counts exposes every reachable boundary");

        auto has = [](const std::vector<std::string>& list,
                      const std::string& value) {
            return std::find(list.begin(), list.end(), value) != list.end();
        };
        const auto variants =
            table.fuzzy_variants("sisi", qingwu::kFuzzySSh);
        CHECK_MSG(!variants.empty() && variants.front() == "sisi",
                  "fuzzy variants keep the original first");
        CHECK_MSG(has(variants, "shishi") && has(variants, "shisi") &&
                      has(variants, "sishi"),
                  "fuzzy combines every syllable instead of one replacement");
        bool doubled_h = false;
        for (const auto& value : variants) {
            if (value.find("hh") != std::string::npos) doubled_h = true;
        }
        CHECK_MSG(!doubled_h, "fuzzy never corrupts zh/ch/sh into doubled h");
        CHECK_MSG(variants.size() <= 24, "fuzzy variants stay bounded");

        // Final rules match the whole final: an/ang must not rewrite an
        // iang or uang final, and the new ian/iang and uan/uang groups are
        // independent.
        const auto jiang_an =
            table.fuzzy_variants("jiang", qingwu::kFuzzyAnAng);
        CHECK_MSG(jiang_an.size() == 1 && jiang_an.front() == "jiang",
                  "an/ang leaves jiang intact (final is iang, not ang)");
        const auto jiang_ian =
            table.fuzzy_variants("jiang", qingwu::kFuzzyIanIang);
        CHECK_MSG(jiang_ian.size() == 2 && has(jiang_ian, "jian"),
                  "ian/iang turns jiang into jian");
        const auto jian_ian =
            table.fuzzy_variants("jian", qingwu::kFuzzyIanIang);
        CHECK_MSG(jian_ian.size() == 2 && has(jian_ian, "jiang"),
                  "ian/iang turns jian into jiang");
        const auto guang_uan =
            table.fuzzy_variants("guang", qingwu::kFuzzyUanUang);
        CHECK_MSG(guang_uan.size() == 2 && has(guang_uan, "guan"),
                  "uan/uang turns guang into guan");
        const auto guang_an =
            table.fuzzy_variants("guang", qingwu::kFuzzyAnAng);
        CHECK_MSG(guang_an.size() == 1 && guang_an.front() == "guang",
                  "an/ang leaves guang intact (final is uang, not ang)");
        const auto fan_fh = table.fuzzy_variants("fan", qingwu::kFuzzyFH);
        CHECK_MSG(fan_fh.size() == 2 && has(fan_fh, "han"),
                  "f/h swaps the whole initial");
        const auto he_fh = table.fuzzy_variants("he", qingwu::kFuzzyFH);
        CHECK_MSG(he_fh.size() == 2 && has(he_fh, "fe"),
                  "h/f swaps the whole initial");
        const auto zhang_all = table.fuzzy_variants(
            "zhang", qingwu::kFuzzyZZh | qingwu::kFuzzyAnAng);
        CHECK_MSG(zhang_all.size() == 4 && has(zhang_all, "zhang") &&
                      has(zhang_all, "zang") && has(zhang_all, "zhan") &&
                      has(zhang_all, "zan"),
                  "initial and final variants combine within a syllable");
        const auto partial_zhon =
            table.fuzzy_variants("zhon", qingwu::kFuzzyZZh);
        CHECK_MSG(partial_zhon.size() == 2 && has(partial_zhon, "zon"),
                  "incomplete tail still applies initial rules");
        const auto partial_fian =
            table.fuzzy_variants("fian", qingwu::kFuzzyIanIang);
        CHECK_MSG(partial_fian.size() == 1 &&
                      partial_fian.front() == "fian",
                  "incomplete tail skips final rules");
        const auto partial_fian_fh = table.fuzzy_variants(
            "fian", qingwu::kFuzzyFH | qingwu::kFuzzyIanIang);
        CHECK_MSG(partial_fian_fh.size() == 2 &&
                      has(partial_fian_fh, "hian"),
                  "incomplete tail combines only the initial rule");
        const auto many = table.fuzzy_variants(
            "zhangzhangzhang", qingwu::kFuzzyZZh | qingwu::kFuzzyAnAng);
        CHECK_MSG(many.size() == 24 && many.front() == "zhangzhangzhang",
                  "fuzzy variants cap at 24 with the original first");

        const auto nl = table.fuzzy_variants("zhongguo", qingwu::kFuzzyNL);
        CHECK_MSG(nl.size() == 1 && nl.front() == "zhongguo",
                  "n/l only changes syllable initials, not a final n");
        const auto zz = table.fuzzy_variants("zhongguo", qingwu::kFuzzyZZh);
        CHECK_MSG(zz.size() == 2 && has(zz, "zongguo"),
                  "z/zh rewrites the whole initial once");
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

    // ---- fuzzy pinyin across every syllable and partial-tail editing ------
    {
        write_config(config_home, "{\"fuzzy\": 4}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir),
                  "initialize fuzzy s/sh");
        type(engine, "sisi");
        CHECK_MSG(contains(engine.candidates(), "事实"),
                  "s/sh fuzzy maps both syllables of sisi to shishi");
        engine.reset();
        type(engine, "zhongg");
        CHECK_MSG(engine.preedit() == "zhongg",
                  "incomplete trailing syllable stays in the preedit");
        CHECK_MSG(contains(engine.candidates(), "中"),
                  "complete leading syllable still offers its single characters");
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

    // ---- P4 ranking: DP sentences, particles and zero-frequency audit ----
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir),
                  "initialize p4 ranking");
        auto top = [&](const std::string& keys) {
            engine.reset();
            type(engine, keys);
            const auto candidates = engine.display_candidates();
            return candidates.empty() ? std::string{} : candidates.front().text;
        };
        CHECK_MSG(top("mingtiandeshijie") == "明天的世界",
                  "DP sentence avoids zero-frequency 明天的事 + 接");
        CHECK_MSG(top("zhegedianyingzhenhaokan") == "这个电影真好看",
                  "DP sentence recovers natural word segmentation");
        CHECK_MSG(top("tamenzaikanshu") == "他们在看书",
                  "DP sentence chooses 他们 / 在 / 看书");
        CHECK_MSG(top("woshishui") == "我是谁",
                  "DP combines 我 + 是谁 instead of text-order 我是水");
        CHECK_MSG(top("womenyiqiqugongyuanba") == "我们一起去公园吧",
                  "sentence-final particle 吧 beats 把");
        CHECK_MSG(top("zuonvrennan") == "做女人难",
                  "zero-frequency whole-code word stays first");
        engine.reset();
        type(engine, "mingtiandeshi");
        CHECK_MSG(contains(engine.display_candidates(), "明天的事"),
                  "zero-frequency exact phrase remains searchable");
        // A full-word input keeps the exact tier right below its top
        // hypothesis; extra DP segmentations must not flood page one.
        engine.reset();
        type(engine, "shurufa");
        const auto shuru = engine.display_candidates();
        CHECK_MSG(shuru.size() >= 2 && shuru[0].text == "输入法" &&
                      shuru[1].text == "输入方法",
                  "DP does not push exact homophones off page one");
    }

    // ---- P5 ranking: prefix completions, zero-freq governance, separators --
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir),
                  "initialize p5 ranking");
        auto top = [&](const std::string& keys) {
            engine.reset();
            type(engine, keys);
            const auto candidates = engine.display_candidates();
            return candidates.empty() ? std::string{} : candidates.front().text;
        };
        CHECK_MSG(top("beijingdaxu") == "北京大学",
                  "positive prefix completion outranks synthesized 北京大许");
        CHECK_MSG(top("zhongguokexueyua") == "中国科学院",
                  "partial-syllable prefix completion outranks composition");
        CHECK_MSG(top("woxiangquxi'anlvyou") == "我想去西安旅游",
                  "apostrophe syllable boundary applies inside a sentence");
        CHECK_MSG(top("xi'anyouhenduolishiyiji") == "西安有很多历史遗迹",
                  "explicit xi'an segment splits the following syllables");
        engine.reset();
        type(engine, "nishishui");
        const auto nishi = engine.display_candidates();
        CHECK_MSG(!nishi.empty() && nishi.front().text == "你是谁",
                  "DP sentence beats text-order zero-frequency 你是水");
        bool has_zero_homophone = false;
        bool has_long_zero_variant = false;
        for (std::size_t i = 0; i < nishi.size() && i < 9; ++i) {
            if (nishi[i].text == "你是水") has_zero_homophone = true;
            if (nishi[i].text == "你是谁了" || nishi[i].text == "你是谁啊") {
                has_long_zero_variant = true;
            }
        }
        CHECK_MSG(has_zero_homophone,
                  "first zero-frequency exact homophone stays searchable");
        CHECK_MSG(!has_long_zero_variant,
                  "positive code drops zero-frequency prefix variations");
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

    // ---- quotes keep independent open/close state (auto-pair disabled) ----
    {
        write_config(config_home, "{\"paired_punctuation\": false}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize quotes");
        CHECK_MSG(type_punct(engine, '\'') == "‘", "open single quote");
        CHECK_MSG(type_punct(engine, '"') == "“", "open double quote");
        CHECK_MSG(type_punct(engine, '\'') == "’", "close single quote");
        CHECK_MSG(type_punct(engine, '"') == "”", "close double quote");
    }

    // ---- paired punctuation: auto-close, caret moves, skip closer ---------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize pairing");

        auto open = engine.process(ch('('));
        CHECK_MSG(open.commit == "（）", "opener inserts the pair");
        CHECK_MSG(open.cursor_left == 1 && open.consumed,
                  "caret moves inside the pair");
        auto close = engine.process(ch(')'));
        CHECK_MSG(close.commit.empty() && close.cursor_right == 1 &&
                      close.consumed,
                  "matching closer skips over the existing bracket");
        auto extra = engine.process(ch(')'));
        CHECK_MSG(extra.commit == "）" && extra.cursor_right == 0,
                  "another closer is committed normally");

        // Nested pairs skip innermost first.
        engine.reset();
        CHECK_MSG(engine.process(ch('(')).commit == "（）", "outer pair");
        CHECK_MSG(engine.process(ch('[')).commit == "【】", "inner pair");
        auto inner = engine.process(ch(']'));
        CHECK_MSG(inner.commit.empty() && inner.cursor_right == 1,
                  "inner closer skipped");
        auto outer = engine.process(ch(')'));
        CHECK_MSG(outer.commit.empty() && outer.cursor_right == 1,
                  "outer closer skipped");

        // Quotes use the same open/skip path.
        engine.reset();
        auto quote = engine.process(ch('"'));
        CHECK_MSG(quote.commit == "“”" && quote.cursor_left == 1,
                  "double quote pair");
        auto quote_skip = engine.process(ch('"'));
        CHECK_MSG(quote_skip.commit.empty() && quote_skip.cursor_right == 1,
                  "second quote key skips the closing quote");

        // A pending raw spelling is flushed before the pair; the pair then
        // becomes the composition cursor target.
        engine.reset();
        type(engine, "ni");
        auto flushed = engine.process(ch('('));
        CHECK_MSG(flushed.commit == "ni（）" && flushed.cursor_left == 1,
                  "pair flushes the raw spelling first");
        CHECK_MSG(engine.preedit().empty(), "pair clears the preedit");

        // Idle cursor movement disarms the pending pair expectation.
        engine.reset();
        CHECK_MSG(engine.process(ch('[')).commit == "【】", "arm bracket");
        qingwu::Key left;
        left.kind = qingwu::KeyKind::kLeft;
        engine.process(left);
        auto mismatched = engine.process(ch(']'));
        CHECK_MSG(mismatched.commit == "】" && mismatched.cursor_right == 0,
                  "moving the caret disarms paired skipping");

        // Turning the option off restores plain punctuation mapping.
        write_config(config_home, "{\"paired_punctuation\": false}");
        engine.reload_config();
        auto plain = engine.process(ch('('));
        CHECK_MSG(plain.commit == "（" && plain.cursor_left == 0,
                  "paired punctuation can be disabled");
    }

    // ---- digit selection stays inside the visible page --------------------
    {
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir),
                  "initialize digit boundaries");
        type(engine, "ni");
        const auto before = engine.visible_candidates();
        CHECK_MSG(before.size() == 9, "default page shows nine candidates");
        // "0" means the 10th slot, which page_size 9 never displays.
        CHECK_MSG(type_digit(engine, '0').empty(),
                  "0 with page_size 9 does not commit raw pinyin plus 0");
        CHECK_MSG(engine.preedit() == "ni",
                  "out-of-range digit keeps the composition");
        CHECK_MSG(engine.visible_candidates().size() == before.size(),
                  "out-of-range digit keeps the candidate page");
        CHECK_MSG(type_digit(engine, '9') == before[8].text,
                  "in-range digit still selects from the page");

        // Short final page: only its visible candidates are selectable.
        write_config(config_home, "{\"page_size\": 3}");
        qingwu::Engine short_page;
        CHECK_MSG(short_page.initialize(data_dir, user_dir),
                  "initialize short page");
        type(short_page, "nihao");
        CHECK_MSG(short_page.page_count() > 1, "nihao has multiple pages");
        short_page.set_page(short_page.page_count() - 1);
        const auto tail = short_page.visible_candidates();
        CHECK_MSG(tail.size() == 2, "last page of nihao has two candidates");
        CHECK_MSG(type_digit(short_page, '3').empty(),
                  "digit past the last visible candidate is ignored");
        CHECK_MSG(short_page.preedit() == "nihao" &&
                      short_page.visible_candidates().size() == 2,
                  "ignored digit keeps preedit and page");
        CHECK_MSG(type_digit(short_page, '2') == tail[1].text,
                  "visible digit on short page still selects");

        // page_size 10 exposes the 10th slot on "0".
        write_config(config_home, "{\"page_size\": 10}");
        qingwu::Engine ten;
        CHECK_MSG(ten.initialize(data_dir, user_dir),
                  "initialize page size ten");
        type(ten, "ni");
        const auto ten_page = ten.visible_candidates();
        CHECK_MSG(ten_page.size() == 10, "page_size 10 shows ten candidates");
        CHECK_MSG(type_digit(ten, '0') == ten_page[9].text,
                  "0 selects the tenth candidate when ten are shown");
    }

    // ---- quick mode: v + digits for symbols, v + code for dates ----------
    {
        write_config(config_home, "{}");
        write_phrases(config_home, "vip\t会员\n");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir), "initialize quick");
        type(engine, "v");
        type_digit(engine, '1');
        auto symbols = engine.visible_candidates();
        CHECK_MSG(!symbols.empty() && symbols.front().text == "，",
                  "v1 lists Chinese punctuation");
        CHECK_MSG(type_digit(engine, '1') == "，", "digit selects a symbol");
        CHECK_MSG(engine.preedit().empty(), "quick commit clears preedit");

        type(engine, "v");
        type_digit(engine, '2');
        symbols = engine.visible_candidates();
        CHECK_MSG(!symbols.empty() && symbols.front().text == "（",
                  "v2 lists brackets");
        qingwu::Key escape;
        escape.kind = qingwu::KeyKind::kEscape;
        engine.process(escape);
        CHECK_MSG(engine.preedit().empty(), "escape cancels quick mode");

        // Second page of a symbol category via paging keys.
        type(engine, "v");
        type_digit(engine, '1');
        qingwu::Key down;
        down.kind = qingwu::KeyKind::kPageDown;
        engine.process(down);
        auto page2 = engine.visible_candidates();
        CHECK_MSG(!page2.empty() && page2.front().text != "，",
                  "v1 pages past the first nine symbols");

        // Additional symbol categories v6..v9: common marks, Greek letters,
        // box drawing/blocks and emoji.
        struct CategoryCase {
            char digit;
            const char* first;
            const char* label;
        };
        const CategoryCase categories[] = {
            {'6', "©", "v6 lists common marks"},
            {'7', "α", "v7 lists Greek letters"},
            {'8', "─", "v8 lists box drawing"},
            {'9', "😀", "v9 lists emoji"},
        };
        for (const auto& item : categories) {
            engine.reset();
            type(engine, "v");
            type_digit(engine, item.digit);
            const auto list = engine.visible_candidates();
            CHECK_MSG(!list.empty() && list.front().text == item.first,
                      item.label);
            CHECK_MSG(!list.empty() &&
                          list.front().comment ==
                              std::string("v") + item.digit,
                      "new category comment shows its v code");
            CHECK_MSG(type_digit(engine, '1') == item.first,
                      "digit selects from the new category");
            CHECK_MSG(engine.preedit().empty(),
                      "new category commit clears preedit");
        }
        // Emoji spans multiple pages with the default nine-item page.
        engine.reset();
        type(engine, "v");
        type_digit(engine, '9');
        qingwu::Key emoji_down;
        emoji_down.kind = qingwu::KeyKind::kPageDown;
        engine.process(emoji_down);
        const auto emoji_page2 = engine.visible_candidates();
        CHECK_MSG(!emoji_page2.empty() && emoji_page2.front().text == "😅",
                  "v9 pages to the next emoji");
        CHECK_MSG(type_digit(engine, '1') == "😅",
                  "emoji from page two commits");

        // Date template renders the current local date.
        std::time_t now = std::time(nullptr);
        std::tm tm {};
        localtime_r(&now, &tm);
        char expected_date[32];
        std::strftime(expected_date, sizeof(expected_date), "%Y-%m-%d", &tm);
        engine.reset();
        type(engine, "vrq");
        auto dates = engine.visible_candidates();
        CHECK_MSG(!dates.empty() && dates.front().text == expected_date,
                  "vrq shows today's ISO date");
        CHECK_MSG(type_space(engine) == expected_date, "space commits date");

        // Relative date quick codes: yesterday/today/tomorrow/+2/-2.
        auto offset_date = [](int days) {
            std::time_t base = std::time(nullptr);
            std::tm part {};
            localtime_r(&base, &part);
            part.tm_hour = 12;
            part.tm_min = 0;
            part.tm_sec = 0;
            part.tm_isdst = -1;
            part.tm_mday += days;
            mktime(&part);
            char buffer[32];
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &part);
            return std::string(buffer);
        };
        struct RelativeCase {
            const char* code;
            int offset;
            const char* label;
        };
        const RelativeCase relatives[] = {
            {"vzt", -1, "vzt shows yesterday"},
            {"vjt", 0, "vjt shows today"},
            {"vmt", 1, "vmt shows tomorrow"},
            {"vht", 2, "vht shows the day after tomorrow"},
            {"vqt", -2, "vqt shows the day before yesterday"},
        };
        for (const auto& item : relatives) {
            engine.reset();
            type(engine, item.code);
            const auto list = engine.visible_candidates();
            const std::string expected = offset_date(item.offset);
            CHECK_MSG(!list.empty() && list.front().text == expected,
                      item.label);
            CHECK_MSG(!list.empty() &&
                          list.front().comment == std::string(item.code),
                      "relative date comment shows its v code");
            CHECK_MSG(type_space(engine) == expected,
                      "relative date commits expected value");
            CHECK_MSG(engine.preedit().empty(),
                      "relative date commit clears preedit");
        }

        // Backspace returns to the bare v prefix, then cancels.
        engine.reset();
        type(engine, "v");
        type_digit(engine, '1');
        qingwu::Key backspace;
        backspace.kind = qingwu::KeyKind::kBackspace;
        engine.process(backspace);
        CHECK_MSG(engine.preedit() == "v" &&
                      engine.visible_candidates().empty(),
                  "backspace returns to bare v");

        // A v-prefixed code that is not a built-in quick prefix falls through
        // to custom phrases instead of being swallowed by quick mode.
        engine.reset();
        type(engine, "vip");
        const auto phrase_candidates = engine.visible_candidates();
        CHECK_MSG(!phrase_candidates.empty() &&
                      phrase_candidates.front().text == "会员",
                  "v-prefixed custom phrase is not hijacked by quick mode");
        CHECK_MSG(type_space(engine) == "会员",
                  "v-prefixed phrase commits");

        // Reserved quick prefixes remain quick, and unknown codes commit raw.
        engine.reset();
        type(engine, "vx");
        CHECK_MSG(!engine.visible_candidates().empty() &&
                      engine.visible_candidates().front().comment == "vxq",
                  "vx stays a reserved weekday quick prefix");
        engine.reset();
        type(engine, "vni");
        CHECK_MSG(engine.preedit() == "vni" &&
                      engine.visible_candidates().empty(),
                  "non-quick v code has no quick candidates");
        CHECK_MSG(type_space(engine) == "vni",
                  "non-quick v code falls back to raw commit");
    }

    // ---- staged user dictionary edits apply on hot reload ----------------
    {
        write_config(config_home, "{}");
        const std::string reload_dir = user_dir + "-reload";
        ::mkdir(reload_dir.c_str(), 0755);
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, reload_dir), "initialize reload");
        const std::string pending = reload_dir + "/user.import.tsv";
        {
            std::ofstream out(pending, std::ios::trunc);
            out << "#replace\n上\t1000000\n";
        }
        engine.reload_config();
        std::ifstream leftover(pending);
        CHECK_MSG(!leftover.good(), "reload consumes staged dictionary");
        type(engine, "sh");
        const auto boosted = engine.visible_candidates();
        CHECK_MSG(!boosted.empty() && boosted.front().text == "上",
                  "reload applies staged frequency before retiring it");
        std::ifstream saved(reload_dir + "/user.tsv");
        std::string line;
        CHECK_MSG(std::getline(saved, line) && line.find("上\t") != std::string::npos,
                  "reload persists the merged dictionary");

        // A #replace snapshot also clears words learned in memory before the
        // reload, so --remove-user/--clear-user work without a restart.
        engine.reset();
        type(engine, "sh");
        CHECK_MSG(engine.select_visible(0) == "上",
                  "boosted word is top before clearing");
        {
            std::ofstream out(pending, std::ios::trunc);
            out << "#replace\n";
        }
        engine.reload_config();
        engine.reset();
        type(engine, "sh");
        const auto cleared = engine.visible_candidates();
        CHECK_MSG(!cleared.empty() && cleared.front().text == "是",
                  "reload clears learned counts");

        // Incremental #remove op: removes one learned word while keeping
        // unsaved counts this session added for every other word.
        engine.reset();
        type(engine, "nihao");
        CHECK_MSG(engine.select_visible(0) == "你好",
                  "learn unsaved word before removal");
        engine.reset();
        type(engine, "sh");
        CHECK_MSG(engine.select_visible(0) == "是",
                  "learn another unsaved word");
        {
            std::ofstream out(pending, std::ios::trunc);
            out << "#remove\t你好\n";
        }
        engine.reload_config();
        std::ifstream consumed(pending);
        CHECK_MSG(!consumed.good(), "reload consumes removal op");
        std::ifstream saved_after(reload_dir + "/user.tsv");
        std::string saved_line;
        bool has_shi = false;
        bool has_hello = false;
        while (std::getline(saved_after, saved_line)) {
            if (saved_line.rfind("是\t", 0) == 0) has_shi = true;
            if (saved_line.rfind("你好\t", 0) == 0) has_hello = true;
        }
        CHECK_MSG(has_shi, "removal op keeps unsaved counts of other words");
        CHECK_MSG(!has_hello, "removal op drops the requested word");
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

    // ---- traditional output: conversion tables, preview, commit, learning --
    {
        qingwu::TraditionalConverter converter;
        CHECK_MSG(converter.convert("头发") == "头发",
                  "unloaded converter leaves text unchanged");
        CHECK_MSG(converter.load(data_dir + "/opencc"),
                  "load OpenCC character and phrase tables");
        CHECK_MSG(converter.loaded(), "converter reports loaded");
        CHECK_MSG(converter.convert("头发发展软件汉字中国周日下午") ==
                      "頭髮發展軟件漢字中國週日下午",
                  "phrase mappings win over per-character fallback");
        CHECK_MSG(converter.convert("里面") == "裏面",
                  "phrase map for 里面");
        CHECK_MSG(converter.convert("Linux,头发!😀abc，测试") ==
                      "Linux,頭髮!😀abc，測試",
                  "ASCII, punctuation and emoji stay untouched");
        CHECK_MSG(converter.convert("") == "", "empty input converts to empty");

        const std::string trad_user = user_dir + "-traditional";
        ::mkdir(trad_user.c_str(), 0755);
        write_phrases(config_home, "rq\t周日是{date}\n");
        write_config(config_home, "{\"traditional\": true}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, trad_user),
                  "initialize traditional engine");
        type(engine, "zhongguo");
        const auto preview = engine.visible_candidates();
        CHECK_MSG(!preview.empty() && preview.front().text == "中國",
                  "traditional candidate preview");
        CHECK_MSG(!engine.candidates().empty() &&
                      engine.candidates().front().text == "中国",
                  "internal candidate text stays simplified");
        CHECK_MSG(type_space(engine) == "中國", "traditional commit");

        // A custom phrase previews the template in traditional script; its
        // date is expanded only at selection time and converted afterwards.
        qingwu::Engine phrase_engine;
        CHECK_MSG(phrase_engine.initialize(data_dir, trad_user),
                  "initialize traditional phrases");
        type(phrase_engine, "rq");
        const auto phrase_preview = phrase_engine.visible_candidates();
        CHECK_MSG(!phrase_preview.empty() &&
                      phrase_preview.front().text == "週日是{date}",
                  "traditional phrase template preview");
        const std::string phrase_commit = type_space(phrase_engine);
        CHECK_MSG(phrase_commit.rfind("週日是20", 0) == 0 &&
                      phrase_commit.find('{') == std::string::npos,
                  "traditional phrase template expands on commit");

        // Frequency learning keys off the simplified internal candidate.
        CHECK_MSG(engine.save(), "save traditional session");
        std::ifstream saved(trad_user + "/user.tsv");
        bool saved_simplified = false;
        bool saved_traditional = false;
        std::string line;
        while (std::getline(saved, line)) {
            if (line.rfind("中国\t", 0) == 0) saved_simplified = true;
            if (line.rfind("中國\t", 0) == 0) saved_traditional = true;
        }
        CHECK_MSG(saved_simplified && !saved_traditional,
                  "user frequency is stored under the simplified word");

        // Punctuation and raw ASCII commits are not run through OpenCC.
        qingwu::Engine raw_engine;
        CHECK_MSG(raw_engine.initialize(data_dir, trad_user),
                  "initialize traditional raw commits");
        CHECK_MSG(type_punct(raw_engine, ',') == "，",
                  "Chinese punctuation is unchanged in traditional mode");
        type(raw_engine, "abc");
        qingwu::Key return_key;
        return_key.kind = qingwu::KeyKind::kReturn;
        CHECK_MSG(raw_engine.process(return_key).commit == "abc",
                  "literal Latin input is unchanged in traditional mode");

        // Live reload switches output script both ways without a restart.
        qingwu::Engine toggle_engine;
        write_config(config_home, "{}");
        CHECK_MSG(toggle_engine.initialize(data_dir, user_dir),
                  "initialize toggle engine");
        write_config(config_home, "{\"traditional\": true}");
        toggle_engine.reload_config();
        type(toggle_engine, "zhongguo");
        CHECK_MSG(toggle_engine.visible_candidates().front().text == "中國",
                  "reload enables traditional output");
        type_space(toggle_engine);
        write_config(config_home, "{}");
        toggle_engine.reload_config();
        type(toggle_engine, "zhongguo");
        CHECK_MSG(toggle_engine.visible_candidates().front().text == "中国",
                  "reload disables traditional output");
    }

    // ---- local toolbox: calculator, RMB, Unicode, UUID ---------------------
    {
        CHECK_MSG(qingwu::evaluate_calculator("12+3*4") == "24",
                  "calculator respects multiplication precedence");
        CHECK_MSG(qingwu::evaluate_calculator("(1+2)^3") == "27",
                  "calculator parentheses and power");
        CHECK_MSG(qingwu::evaluate_calculator("10-3-2") == "5",
                  "calculator subtraction is left-associative");
        CHECK_MSG(qingwu::evaluate_calculator("50%") == "0.5",
                  "calculator postfix percent");
        CHECK_MSG(qingwu::evaluate_calculator("2^3^2") == "512",
                  "calculator power is right-associative");
        CHECK_MSG(qingwu::evaluate_calculator("2^-2") == "0.25",
                  "calculator allows signed exponent");
        CHECK_MSG(qingwu::evaluate_calculator("-2^2") == "-4",
                  "calculator unary minus wraps power");
        CHECK_MSG(qingwu::evaluate_calculator("0.1+0.2") == "0.3",
                  "calculator avoids binary float noise");
        CHECK_MSG(qingwu::evaluate_calculator("1/3") == "0.333333333333",
                  "calculator rounds to twelve significant digits");
        CHECK_MSG(qingwu::evaluate_calculator("1/0").empty(),
                  "calculator rejects division by zero");
        CHECK_MSG(qingwu::evaluate_calculator("2+").empty() &&
                      qingwu::evaluate_calculator("(1+2").empty() &&
                      qingwu::evaluate_calculator("2**3").empty() &&
                      qingwu::evaluate_calculator("abc").empty() &&
                      qingwu::evaluate_calculator("1e3").empty(),
                  "calculator rejects malformed expressions");
        CHECK_MSG(qingwu::evaluate_calculator("0-0") == "0",
                  "calculator normalises negative zero");

        CHECK_MSG(qingwu::rmb_uppercase("1234.56") ==
                      "壹仟贰佰叁拾肆元伍角陆分",
                  "RMB uppercase integer and fraction");
        CHECK_MSG(qingwu::rmb_uppercase("0") == "零元整",
                  "RMB uppercase zero");
        CHECK_MSG(qingwu::rmb_uppercase("0.05") == "伍分" &&
                      qingwu::rmb_uppercase("0.50") == "伍角" &&
                      qingwu::rmb_uppercase(".5") == "伍角",
                  "RMB uppercase zero integer part");
        CHECK_MSG(qingwu::rmb_uppercase("1.05") == "壹元零伍分",
                  "RMB uppercase zero jiao");
        CHECK_MSG(qingwu::rmb_uppercase("1001.01") == "壹仟零壹元零壹分",
                  "RMB uppercase internal zeros");
        CHECK_MSG(qingwu::rmb_uppercase("100010") == "壹拾万零壹拾元整",
                  "RMB uppercase zero across wan boundary");
        CHECK_MSG(qingwu::rmb_uppercase("100000001") == "壹亿零壹元整",
                  "RMB uppercase zero across yi boundary");
        CHECK_MSG(qingwu::rmb_uppercase("1000001000") == "壹拾亿零壹仟元整",
                  "RMB uppercase zero wan group between yi and qian");
        CHECK_MSG(qingwu::rmb_uppercase("999999999999.99") ==
                      "玖仟玖佰玖拾玖亿玖仟玖佰玖拾玖万玖仟玖佰玖拾玖元玖角玖分",
                  "RMB uppercase twelve integer digits");
        CHECK_MSG(qingwu::rmb_uppercase("1234567890123").empty() &&
                      qingwu::rmb_uppercase("1.234").empty() &&
                      qingwu::rmb_uppercase("1..2").empty() &&
                      qingwu::rmb_uppercase("12.").empty() &&
                      qingwu::rmb_uppercase(".").empty() &&
                      qingwu::rmb_uppercase("abc").empty(),
                  "RMB uppercase rejects malformed amounts");

        CHECK_MSG(qingwu::unicode_character("4e2d") == "中",
                  "Unicode hex to character");
        CHECK_MSG(qingwu::unicode_character("0x1f600") == "😀" &&
                      qingwu::unicode_character("u+4e2d") == "中" &&
                      qingwu::unicode_character("0041") == "A",
                  "Unicode accepts optional prefixes and leading zeros");
        CHECK_MSG(qingwu::unicode_character("d800").empty() &&
                      qingwu::unicode_character("110000").empty() &&
                      qingwu::unicode_character("7f").empty() &&
                      qingwu::unicode_character("xyz").empty() &&
                      qingwu::unicode_character("").empty(),
                  "Unicode rejects surrogates, out-of-range and control codes");

        const std::string uuid = qingwu::random_uuid_v4();
        CHECK_MSG(uuid.size() == 36 && uuid[8] == '-' && uuid[13] == '-' &&
                      uuid[18] == '-' && uuid[23] == '-',
                  "UUID has RFC 4122 hyphen layout");
        CHECK_MSG(uuid[14] == '4' &&
                      (uuid[19] == '8' || uuid[19] == '9' ||
                       uuid[19] == 'a' || uuid[19] == 'b'),
                  "UUID sets version 4 and variant bits");
        bool uuid_hex = true;
        for (std::size_t i = 0; i < uuid.size(); ++i) {
            if (i == 8 || i == 13 || i == 18 || i == 23) continue;
            const char c = uuid[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
                uuid_hex = false;
            }
        }
        CHECK_MSG(uuid_hex && qingwu::random_uuid_v4() != uuid,
                  "UUID is lowercase hex and freshly generated");

        write_phrases(config_home, "");
        write_config(config_home, "{}");
        const std::string toolbox_user = user_dir + "-toolbox";
        ::mkdir(toolbox_user.c_str(), 0755);
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, toolbox_user),
                  "initialize toolbox engine");

        type(engine, "vjs12+3");
        CHECK_MSG(engine.calculator_active(), "calculator mode is active");
        CHECK_MSG(engine.preedit() == "vjs12+3", "calculator preedit");
        CHECK_MSG(engine.visible_candidates().size() == 1 &&
                      engine.visible_candidates().front().text == "15",
                  "calculator shows live result");
        // A digit after a result has appeared must extend the expression.
        type(engine, "4");
        CHECK_MSG(engine.preedit() == "vjs12+34",
                  "calculator digit extends expression instead of selecting");
        CHECK_MSG(engine.visible_candidates().front().text == "46",
                  "calculator recomputes after appended digit");
        qingwu::Key backspace;
        backspace.kind = qingwu::KeyKind::kBackspace;
        engine.process(backspace);
        CHECK_MSG(engine.visible_candidates().front().text == "15",
                  "calculator backspace recomputes");
        const auto equals_result = engine.process(ch('='));
        CHECK_MSG(equals_result.commit == "15" && engine.preedit().empty(),
                  "calculator '=' commits the result");
        CHECK_MSG(!engine.calculator_active(),
                  "calculator mode ends after '='");

        type(engine, "vcalc2^8");
        const auto calc_alias = engine.process(ch('='));
        CHECK_MSG(calc_alias.commit == "256",
                  "vcalc alias commits evaluated result");

        type(engine, "vjs10-3");
        CHECK_MSG(type_space(engine) == "7",
                  "calculator space selects the result candidate");

        type(engine, "vjs8/0");
        CHECK_MSG(engine.visible_candidates().empty() &&
                      engine.preedit() == "vjs8/0",
                  "calculator keeps invalid division in composition");
        const auto invalid_equals = engine.process(ch('='));
        CHECK_MSG(invalid_equals.commit.empty() &&
                      engine.preedit() == "vjs8/0",
                  "calculator '=' ignores an invalid expression");
        qingwu::Key escape;
        escape.kind = qingwu::KeyKind::kEscape;
        engine.process(escape);

        type(engine, "vrmb1234.56");
        CHECK_MSG(engine.visible_candidates().size() == 1 &&
                      engine.visible_candidates().front().text ==
                          "壹仟贰佰叁拾肆元伍角陆分",
                  "RMB quick tool previews uppercase amount");
        CHECK_MSG(type_space(engine) == "壹仟贰佰叁拾肆元伍角陆分",
                  "RMB quick tool commits uppercase amount");

        type(engine, "vuni4e2d");
        CHECK_MSG(engine.visible_candidates().front().text == "中",
                  "Unicode quick tool previews character");
        CHECK_MSG(type_space(engine) == "中",
                  "Unicode quick tool commits character");
        type(engine, "vuniu+1f600");
        CHECK_MSG(engine.visible_candidates().front().text == "😀",
                  "Unicode quick tool accepts streamed u+ prefix");
        CHECK_MSG(type_space(engine) == "😀",
                  "Unicode quick tool commits emoji");

        type(engine, "vuuid");
        const auto uuid_preview = engine.visible_candidates();
        CHECK_MSG(uuid_preview.size() == 1 && uuid_preview.front().text.size() == 36,
                  "UUID quick tool previews one UUID");
        engine.reload_config();
        CHECK_MSG(engine.visible_candidates().size() == 1 &&
                      engine.visible_candidates().front().text ==
                          uuid_preview.front().text,
                  "UUID quick tool keeps the same candidate across a refresh");
        CHECK_MSG(type_space(engine) == uuid_preview.front().text,
                  "UUID quick tool commits the previewed value");

        CHECK_MSG(engine.save(), "save toolbox session");
        std::ifstream toolbox_saved(toolbox_user + "/user.tsv");
        std::string toolbox_line;
        bool polluted = false;
        while (std::getline(toolbox_saved, toolbox_line)) {
            if (!toolbox_line.empty()) polluted = true;
        }
        CHECK_MSG(!polluted,
                  "toolbox results are not recorded in user frequencies");
    }

    // ---- take first/last character from the first candidate ----------------
    {
        write_phrases(config_home, "");
        write_config(config_home, "{}");
        qingwu::Engine engine;
        CHECK_MSG(engine.initialize(data_dir, user_dir),
                  "initialize word-character engine");
        type(engine, "nihao");
        CHECK_MSG(engine.visible_candidates().front().text == "你好",
                  "word-character uses first candidate");
        const auto first = engine.process(ch('['));
        CHECK_MSG(first.commit == "你" && engine.preedit().empty(),
                  "[ commits the first character of the word");
        type(engine, "nihao");
        const auto last = engine.process(ch(']'));
        CHECK_MSG(last.commit == "好" && engine.preedit().empty(),
                  "] commits the last character of the word");

        type(engine, "zhongguo");
        CHECK_MSG(engine.process(ch('[')).commit == "中",
                  "[ takes the first character of 中国");
        type(engine, "zhongguo");
        CHECK_MSG(engine.process(ch(']')).commit == "国",
                  "] takes the last character of 中国");

        // A single-character candidate keeps the old paired bracket behavior.
        type(engine, "ni");
        CHECK_MSG(engine.visible_candidates().front().text == "你",
                  "single-character candidate setup");
        const auto fallback = engine.process(ch('['));
        CHECK_MSG(fallback.commit == "ni【】" && fallback.cursor_left == 1,
                  "single-character candidate falls back to paired brackets");

        // Traditional phrase context is kept before splitting (頭髮 -> 髮).
        write_config(config_home, "{\"traditional\": true}");
        engine.reload_config();
        type(engine, "toufa");
        CHECK_MSG(engine.visible_candidates().front().text == "頭髮",
                  "traditional word-character candidate");
        CHECK_MSG(engine.process(ch(']')).commit == "髮",
                  "] takes the converted last character");
        type(engine, "toufa");
        CHECK_MSG(engine.process(ch('[')).commit == "頭",
                  "[ takes the converted first character");
    }

    // ---- truncated / invalid dictionary files fail closed -----------------
    {
        write_config(config_home, "{}");
        char temp_template[] = "/tmp/qingwu-bad-dict-XXXXXX";
        char* temp_dir = ::mkdtemp(temp_template);
        CHECK_MSG(temp_dir != nullptr, "create corrupt dictionary temp dir");
        if (temp_dir) {
            const std::string bad_data = temp_dir;
            {
                std::ofstream bad(bad_data + "/qingwu.dict.bin",
                                  std::ios::binary | std::ios::trunc);
                bad.write("QWDICT01", 8);
            }
            qingwu::Engine engine;
            CHECK_MSG(!engine.initialize(bad_data, user_dir),
                      "truncated dictionary is rejected");
            {
                std::ofstream bad(bad_data + "/qingwu.dict.bin",
                                  std::ios::binary | std::ios::trunc);
                std::string zeros(64, '\0');
                bad.write(zeros.data(),
                          static_cast<std::streamsize>(zeros.size()));
            }
            qingwu::Engine empty_header;
            CHECK_MSG(!empty_header.initialize(bad_data, user_dir),
                      "zeroed dictionary header is rejected");
            ::unlink((bad_data + "/qingwu.dict.bin").c_str());
            ::rmdir(bad_data.c_str());
        }
    }

    if (failures) {
        std::fprintf(stderr, "%d engine assertion(s) failed\n", failures);
        return 1;
    }
    std::printf("engine tests passed\n");
    return 0;
}
