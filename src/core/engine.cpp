// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "engine.h"

#include "toolbox.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <unordered_set>

namespace qingwu {
namespace {

std::string join_path(const std::string& dir, const std::string& name) {
    if (dir.empty()) return name;
    return dir.back() == '/' ? dir + name : dir + "/" + name;
}

bool ensure_dir(const std::string& path) {
    if (path.empty()) return false;
    std::string partial;
    for (std::size_t i = 0; i <= path.size(); ++i) {
        if (i == path.size() || path[i] == '/') {
            if (!partial.empty() && ::mkdir(partial.c_str(), 0700) != 0) {
                struct stat st {};
                if (::stat(partial.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
                    return false;
                }
            }
        }
        if (i < path.size()) partial.push_back(path[i]);
    }
    return true;
}

std::string user_data_dir() {
    const char* xdg = std::getenv("XDG_DATA_HOME");
    if (xdg && *xdg) return std::string(xdg) + "/qingwu";
    const char* home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/.local/share/qingwu";
}

std::string config_dir() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    std::string dir = (xdg && *xdg) ? std::string(xdg)
                                    : std::string(std::getenv("HOME")
                                                      ? std::getenv("HOME")
                                                      : ".") + "/.config";
    return dir + "/qingwu";
}

std::string config_file_path() { return config_dir() + "/config.json"; }

std::string phrases_file_path() { return config_dir() + "/phrases.tsv"; }

std::string trimmed(std::string value) {
    auto space = [](unsigned char ch) { return ch == ' ' || ch == '\t'; };
    while (!value.empty() && space(value.front())) value.erase(0, 1);
    while (!value.empty() && space(value.back())) value.pop_back();
    return value;
}

bool paired_opener(char ch, std::string* open, std::string* close) {
    switch (ch) {
        case '(': *open = "（"; *close = "）"; return true;
        case '[': *open = "【"; *close = "】"; return true;
        case '{': *open = "｛"; *close = "｝"; return true;
        case '<': *open = "《"; *close = "》"; return true;
        case '"': *open = "“"; *close = "”"; return true;
        case '\'': *open = "‘"; *close = "’"; return true;
        default: return false;
    }
}

bool paired_closer(char ch, std::string* close) {
    switch (ch) {
        case ')': *close = "）"; return true;
        case ']': *close = "】"; return true;
        case '}': *close = "｝"; return true;
        case '>': *close = "》"; return true;
        case '"': *close = "”"; return true;
        case '\'': *close = "’"; return true;
        default: return false;
    }
}

bool utf8_first_last(const std::string& text, std::string* first,
                     std::string* last) {
    std::size_t pos = 0;
    std::size_t count = 0;
    unsigned char first_lead = 0;
    unsigned char last_lead = 0;
    while (pos < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[pos]);
        std::size_t len = 1;
        if (lead < 0x80) {
            len = 1;
        } else if (lead >= 0xc2 && lead <= 0xdf) {
            len = 2;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            len = 3;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            len = 4;
        } else {
            return false;
        }
        if (pos + len > text.size()) return false;
        for (std::size_t i = 1; i < len; ++i) {
            if ((static_cast<unsigned char>(text[pos + i]) & 0xc0) != 0x80) {
                return false;
            }
        }
        if (count == 0) {
            first_lead = lead;
            *first = text.substr(pos, len);
        }
        last_lead = lead;
        *last = text.substr(pos, len);
        ++count;
        pos += len;
    }
    // Only multi-character candidates whose first and last characters are
    // non-ASCII CJK/full-width text take part in "take character from word".
    return count >= 2 && first_lead >= 0x80 && last_lead >= 0x80;
}

std::string utf8_to_fullwidth(char ch) {
    // Full-width ASCII starts at U+FF01 for '!' (0x21).
    if (ch < 0x21 || ch > 0x7e) return std::string(1, ch);
    const unsigned cp = ch == ' ' ? 0x3000u : 0xff00u + (static_cast<unsigned>(ch) - 0x20u);
    std::string out;
    out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    return out;
}

// Date/time/unit quick codes available after the leader "v" in full pinyin.
// quick_mode_active() only claims prefixes of these codes (and the bare "v" /
// "v1".."v9" categories), so other v-starting codes can still resolve custom
// phrases instead of producing an empty quick-symbol list. The "zt"/"jt"/
// "mt"/"ht"/"qt" entries are yesterday/today/tomorrow/the day after/the day
// before relative to the current local date.
const char* const kQuickDateCodes[] = {
    "rq", "rqcn", "rqsj", "sj", "xq", "n", "y", "d",
    "zt", "jt",   "mt",   "ht", "qt",
};

// Local toolbox codes after the leader "v". Calculator ("vjs" / "vcalc") and
// RMB ("vrmb") and Unicode ("vuni") take an inline tail; UUID ("vuuid") is a
// complete code whose candidate is generated when it is typed.
bool quick_tool_letter_prefix(const std::string& code) {
    static const char* const kCodes[] = {"js", "calc", "rmb", "uni", "uuid"};
    for (const char* full : kCodes) {
        const std::string key(full);
        if (code.size() <= key.size() &&
            key.compare(0, code.size(), code) == 0) {
            return true;
        }
    }
    return false;
}

bool calc_code_tail(const std::string& code, std::string* tail) {
    static const char* const kCodes[] = {"js", "calc"};
    for (const char* full : kCodes) {
        const std::string prefix(full);
        if (code.size() < prefix.size() ||
            code.compare(0, prefix.size(), prefix) != 0) {
            continue;
        }
        const std::string rest = code.substr(prefix.size());
        for (char c : rest) {
            if (!is_calculator_expression_char(c)) return false;
        }
        if (tail) *tail = rest;
        return true;
    }
    return false;
}

bool rmb_code_tail(const std::string& code, std::string* tail) {
    const std::string prefix("rmb");
    if (code.size() < prefix.size() ||
        code.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    const std::string rest = code.substr(prefix.size());
    for (char c : rest) {
        if (!is_rmb_amount_char(c)) return false;
    }
    if (tail) *tail = rest;
    return true;
}

bool quick_hex_digit(char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
           (ch >= 'A' && ch <= 'F');
}

bool unicode_code_tail(const std::string& code, std::string* tail) {
    const std::string prefix("uni");
    if (code.size() < prefix.size() ||
        code.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    const std::string rest = code.substr(prefix.size());
    if (!rest.empty() && rest != "u") {
        std::string hex = rest;
        if (hex.size() >= 2 &&
            (hex.compare(0, 2, "0x") == 0 || hex.compare(0, 2, "u+") == 0)) {
            hex.erase(0, 2);
        } else if (hex[0] == 'u') {
            return false;
        }
        if (hex.size() > 6) return false;
        for (char c : hex) {
            if (!quick_hex_digit(c)) return false;
        }
    }
    if (tail) *tail = rest;
    return true;
}

bool quick_code_prefix(const std::string& code) {
    if (code.empty()) return true;  // bare "v" still arms v1..v9
    if (code.size() == 1 && code[0] >= '1' && code[0] <= '9') return true;
    for (char c : code) {
        if (c < 'a' || c > 'z') return false;
    }
    for (const char* full : kQuickDateCodes) {
        const std::string key(full);
        if (key.size() >= code.size() &&
            key.compare(0, code.size(), code) == 0) {
            return true;
        }
    }
    return false;
}

std::string local_date_with_offset(int days) {
    std::time_t now = std::time(nullptr);
    std::tm tm {};
    if (localtime_r(&now, &tm) == nullptr) return {};
    // Anchor at local noon and let mktime() normalize month/year/DST before
    // formatting: calendar dates never overflow at a midnight DST jump.
    tm.tm_hour = 12;
    tm.tm_min = 0;
    tm.tm_sec = 0;
    tm.tm_isdst = -1;
    tm.tm_mday += days;
    if (mktime(&tm) == static_cast<std::time_t>(-1)) return {};
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &tm) == 0) {
        return {};
    }
    return std::string(buffer);
}

bool is_cjk_codepoint(std::uint32_t cp) {
    return cp == 0x3007 || (cp >= 0x3400 && cp <= 0x4dbf) ||
           (cp >= 0x4e00 && cp <= 0x9fff) || (cp >= 0xf900 && cp <= 0xfaff) ||
           (cp >= 0x20000 && cp <= 0x323af);
}

// Validate a UTF-8 string and count its Chinese characters. Sentence
// composition only uses pure-Han dictionary entries, so Latin supplements and
// malformed mappings cannot leak into a composed sentence.
bool count_han_codepoints(const std::string& text, std::size_t* count) {
    std::size_t pos = 0;
    std::size_t total = 0;
    while (pos < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[pos]);
        std::size_t len = 1;
        std::uint32_t cp = lead;
        if (lead < 0x80) {
            len = 1;
        } else if (lead >= 0xc2 && lead <= 0xdf) {
            len = 2;
            cp = lead & 0x1f;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            len = 3;
            cp = lead & 0x0f;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            len = 4;
            cp = lead & 0x07;
        } else {
            return false;
        }
        if (pos + len > text.size()) return false;
        for (std::size_t i = 1; i < len; ++i) {
            const unsigned char byte =
                static_cast<unsigned char>(text[pos + i]);
            if ((byte & 0xc0) != 0x80) return false;
            cp = (cp << 6) | (byte & 0x3f);
        }
        if ((len == 3 && cp < 0x800) ||
            (len == 4 && (cp < 0x10000 || cp > 0x10ffff)) ||
            !is_cjk_codepoint(cp)) {
            return false;
        }
        ++total;
        pos += len;
    }
    if (count) *count = total;
    return total > 0;
}

bool is_multi_han_word(const std::string& text) {
    std::size_t count = 0;
    return count_han_codepoints(text, &count) && count > 1;
}

// Zero-frequency supplement entries are useful for exact lookup and for the
// whole-code sentence fallback, but a long tail of same-code variants can
// crowd real words off the first page (nishishui lists 你是水 / 你是谁了 / ...).
// Once a code has a positive-frequency entry, keep only a small number of
// zero-frequency multi-character variants; codes with no positive entry (for
// example zuonvrennan -> 做女人难) are left untouched so rare exact words
// remain selectable.
std::vector<DictCandidate> limit_zero_frequency_variants(
    std::vector<DictCandidate> source, std::size_t max_zero_multi) {
    bool has_positive = false;
    for (const auto& hit : source) {
        if (hit.freq > 0) {
            has_positive = true;
            break;
        }
    }
    if (!has_positive) return source;
    std::size_t write = 0;
    std::size_t zero_multi = 0;
    for (std::size_t read = 0; read < source.size(); ++read) {
        auto& hit = source[read];
        if (hit.freq <= 0 && is_multi_han_word(hit.text)) {
            if (zero_multi >= max_zero_multi) continue;
            ++zero_multi;
        }
        if (write != read) source[write] = std::move(hit);
        ++write;
    }
    source.resize(write);
    return source;
}

constexpr double kSentenceLengthBonus = 9.5;
// A positive-frequency dictionary entry matching the complete input is an
// exact phrase candidate: give it a small tie-break over a segmentation that
// merely happens to use more frequent single characters (你是谁 vs 你是水).
constexpr double kSentenceWholeCodeBonus = 1.0;
// Sentence-final modal particles (公园吧, 有空吗) are much more likely at the
// end of an utterance than homophones such as 把/马. A small structural bonus
// resolves that ambiguity without overriding a clear word-frequency gap.
constexpr double kSentenceFinalParticleBonus = 0.8;
// A remembered phrase/sentence sits above ordinary exact words (9e9) but
// below explicit custom phrases (10e9 + 2) and explicit separator sentences
// (10e9 + 1), so a user's manual phrase always keeps its priority.
constexpr std::int64_t kMemoryScoreBase = 9900000000LL;
// A positive bigram transition adds a small bonus on top of unigram scores.
// The value is deliberately modest: it resolves common homophone and
// segmentation ties without overriding a clear frequency gap.
constexpr double kBigramWeight = 1.2;
constexpr std::size_t kMaxMemoryEntriesPerCode = 5;
constexpr std::size_t kMaxMemoryCodes = 5000;
// Allow a little headroom while reading a file, then prune to the cap by
// total selection count instead of silently keeping arbitrary early rows.
constexpr std::size_t kMaxMemoryLoadCodes = 20000;
constexpr std::size_t kMaxMemoryLoadLines = 100000;
// Keep 9.9e9 + count strictly below explicit separator sentences (10e9 + 1)
// and custom phrases (10e9 + 2), even for very frequently reused entries.
constexpr std::int32_t kMaxMemoryCount = 99999999;
constexpr std::size_t kSentenceBeamWidth = 8;
constexpr std::size_t kSentenceWordOptions = 4;
constexpr std::size_t kSentenceExactScan = 64;
constexpr std::size_t kSentenceHypotheses = 8;

struct SentenceHypothesis {
    double score = 0.0;
    std::string text;
    std::string last_word;
    // For hypotheses whose final word is a short numeral+measure phrase,
    // remember the last content word before it so a bigram pair can bridge
    // e.g. 喝 + 一杯 + 咖啡.
    std::string context_word;
    bool has_multi_char_word = false;
    // True once a tokenization used at least one complete multi-letter
    // syllable (not just single-letter initials); mixed lookup uses this to
    // stay out of pure-initials input.
    bool has_full_syllable = false;
};

// Short numeral + measure phrases are grammatical scaffolding rather than
// content words. Keep the list to complete multi-character tokens so a
// split like "这/个/是" cannot bridge "这 是" across 个, and a bare "年" cannot
// bridge "没 有" across it. The bridge lets a content-word bigram such as
// 喝 -> 咖啡 still fire across 一杯 in "喝一杯咖啡", whether the DP keeps
// 一杯 as its own token or attaches it to the preceding word (喝一杯).
const char* const kBigramBridgeWords[] = {
    "一杯", "一碗", "一瓶", "一盘", "一份", "一个", "一些", "一下",
    "一点", "一种", "一件", "一位", "一只", "一本", "一张", "一条",
    "一台", "一辆", "一座", "一间", "一句", "一声", "一次", "一遍",
    "一趟", "一场", "一段", "一篇", "一页", "一半", "两个", "三个",
    "几个", "半个", "两杯", "几分钟", "几个小时",
};

bool is_bigram_bridge_word(const std::string& text) {
    for (const char* word : kBigramBridgeWords) {
        if (text == word) return true;
    }
    return false;
}

// "喝一杯" is one dictionary token, but the following noun can still use
// the 喝 -> 咖啡 pair: strip a trailing measure phrase to expose its head.
std::string bigram_bridge_head(const std::string& text) {
    for (const char* measure : kBigramBridgeWords) {
        const std::size_t len = std::strlen(measure);
        if (text.size() > len &&
            text.compare(text.size() - len, len, measure) == 0) {
            return text.substr(0, text.size() - len);
        }
    }
    return {};
}

bool is_sentence_final_particle(const std::string& text) {
    static const char* const kParticles[] = {
        "吧", "吗", "呢", "啊", "呀", "啦", "嘛", "哦",
        "哈", "嗯", "哪", "呐", "哇", "咯", "喽", "呗",
    };
    for (const char* particle : kParticles) {
        if (text == particle) return true;
    }
    return false;
}

// Frequency-scored segmentation over every reachable syllable boundary.
// Greedy longest-prefix composition let a long zero/low-frequency phrase
// ("明天的事" + "接") beat a natural segmentation ("明天的" + "世界"), and a
// single split() path missed ambiguous junctions such as "nimenanjing"
// (你们 + 安静 vs 你 + 么 + 南京). Each edge is a pure-Han dictionary word
// whose character count matches its syllable span. Positive-frequency entries
// compete freely; zero-frequency supplement entries stay available for exact
// lookup but are only admitted as a whole-code fallback, so they cannot win
// sentence composition by length alone.
// Explicit apostrophes ("xi'an") pin syllable boundaries inside the stripped
// lookup key. Without this, "xian" has canonical count 1 and rejects the
// two-character word 西安 purely on a character/syllable mismatch, so
// "woxiangquxi'anlvyou" could only offer 曲线 / 区县 / 先.
std::vector<int> syllable_counts_with_separators(
    const PinyinTable& pinyin, const std::string& input,
    const std::string& raw_input) {
    std::vector<std::size_t> boundaries;
    std::size_t keys = 0;
    for (char c : raw_input) {
        if (c == '\'') {
            if (keys > 0 &&
                (boundaries.empty() || boundaries.back() != keys)) {
                boundaries.push_back(keys);
            }
        } else {
            ++keys;
        }
    }
    if (keys != input.size()) return {};
    if (boundaries.empty() || boundaries.back() != keys) {
        boundaries.push_back(keys);
    }
    std::vector<int> dist(input.size() + 1, -1);
    dist[0] = 0;
    std::size_t start = 0;
    for (std::size_t end : boundaries) {
        if (end <= start) continue;
        const auto local =
            pinyin.min_syllable_counts(input.substr(start, end - start));
        if (local.size() != end - start + 1 || local.back() < 0) return {};
        for (std::size_t k = 1; k < local.size(); ++k) {
            if (local[k] >= 0) {
                dist[start + k] = dist[start] + local[k];
            }
        }
        start = end;
    }
    if (dist[input.size()] < 0) return {};
    return dist;
}

std::vector<SentenceHypothesis> compose_sentences(
    const PinyinTable& pinyin, const Dictionary& dict, const std::string& input,
    std::size_t limit, const std::vector<int>* explicit_dist = nullptr,
    const BigramModel* bigram = nullptr,
    bool rescue_lower_homophones = true) {
    std::vector<SentenceHypothesis> result;
    if (input.empty() || limit == 0) return result;
    std::vector<int> fallback_dist;
    if (!explicit_dist) fallback_dist = pinyin.min_syllable_counts(input);
    const std::vector<int>& dist = explicit_dist ? *explicit_dist : fallback_dist;
    const std::size_t n = input.size();
    if (dist.size() != n + 1 || dist[n] < 3) return result;

    std::vector<std::vector<SentenceHypothesis>> states(n + 1);
    states[0].push_back(SentenceHypothesis{});
    for (std::size_t i = 0; i < n; ++i) {
        if (dist[i] < 0 || states[i].empty()) continue;
        // Previous words active at this boundary. Built lazily, once per
        // position, and only if a single-character span has more than the
        // plain unigram options: the bigram model can then rescue a
        // lower-frequency homophone (皆 after 所愿) that fell outside them.
        bool context_words_ready = false;
        bool context_has_single_char = false;
        std::vector<std::string> context_words;
        auto ensure_context_words = [&]() {
            if (context_words_ready) return;
            context_words_ready = true;
            context_words.reserve(states[i].size() * 2);
            for (const auto& base : states[i]) {
                const std::string* words[2] = {&base.last_word,
                                               &base.context_word};
                for (const std::string* word : words) {
                    if (word->empty()) continue;
                    if (std::find(context_words.begin(), context_words.end(),
                                  *word) == context_words.end()) {
                        context_words.push_back(*word);
                    }
                }
            }
            context_has_single_char =
                bigram->has_single_char_transition(context_words);
        };
        for (std::size_t j = i + 1; j <= n; ++j) {
            if (dist[j] < 0) continue;
            const int syllables = dist[j] - dist[i];
            if (syllables <= 0) continue;
            const std::string code = input.substr(i, j - i);
            const auto hits = dict.exact(code, kSentenceExactScan);
            const bool whole_code = i == 0 && j == n;
            std::size_t taken = 0;
            std::size_t zero_taken = 0;
            for (const auto& hit : hits) {
                if (hit.freq <= 0) {
                    // Zero-frequency supplements still supply exact whole-code
                    // words (做女人难), but must not become free multi-syllable
                    // edges inside a longer sentence (明天的事 + 接). Allow a
                    // couple of whole-code fallbacks; the positive-frequency
                    // exact layer below still lists every other zero entry.
                    if (!whole_code || zero_taken >= 2 ||
                        taken >= kSentenceWordOptions) {
                        break;
                    }
                }
                std::size_t characters = 0;
                if (!count_han_codepoints(hit.text, &characters) ||
                    characters != static_cast<std::size_t>(syllables)) {
                    continue;
                }
                // Keep the plain unigram options untouched; beyond them only
                // admit a positive-frequency homophone when a stored bigram
                // pair confirms it from a word already active in the beam.
                // The bundled table supplies a small weight for each pair, so
                // this stays a context-supported rescue rather than widening
                // every syllable to the whole homophone scan.
                if (taken >= kSentenceWordOptions && hit.freq > 0) {
                    if (!bigram || !rescue_lower_homophones ||
                        syllables != 1) {
                        break;
                    }
                    ensure_context_words();
                    if (!context_has_single_char) break;
                    if (!bigram->has_transition_from_any(context_words,
                                                         hit.text)) {
                        continue;
                    }
                }
                double edge =
                    std::log10(1.0 + static_cast<double>(
                                         std::max(0, hit.freq))) +
                    kSentenceLengthBonus *
                        static_cast<double>(syllables - 1);
                if (whole_code) edge += kSentenceWholeCodeBonus;
                if (j == n && i > 0 && syllables == 1 &&
                    is_sentence_final_particle(hit.text)) {
                    edge += kSentenceFinalParticleBonus;
                }
                const bool bridge = is_bigram_bridge_word(hit.text);
                const std::string bridge_head = bigram_bridge_head(hit.text);
                for (const auto& base : states[i]) {
                    double transition = 0.0;
                    if (bigram && !base.last_word.empty()) {
                        double weight =
                            bigram->score(base.last_word, hit.text);
                        // Only bridge states store a previous content word;
                        // use the stronger of the adjacent and bridged pairs.
                        if (!base.context_word.empty()) {
                            const double bridged =
                                bigram->score(base.context_word, hit.text);
                            if (bridged > weight) weight = bridged;
                        }
                        if (weight > 0.0) transition = kBigramWeight * weight;
                    }
                    const double score = base.score + edge + transition;
                    auto& list = states[j];
                    // Keep the beam sorted by descending score, with ties in
                    // insertion order. A hypothesis that cannot enter it does
                    // not need its text concatenated at all.
                    if (list.size() >= kSentenceBeamWidth &&
                        score <= list.back().score) {
                        continue;
                    }
                    SentenceHypothesis candidate;
                    candidate.score = score;
                    candidate.text = base.text + hit.text;
                    candidate.last_word = hit.text;
                    if (bridge && !base.last_word.empty()) {
                        candidate.context_word = base.context_word.empty()
                                                     ? base.last_word
                                                     : base.context_word;
                    } else if (!bridge_head.empty()) {
                        candidate.context_word = bridge_head;
                    }
                    candidate.has_multi_char_word =
                        base.has_multi_char_word || characters > 1;
                    bool duplicate = false;
                    for (auto it = list.begin(); it != list.end(); ++it) {
                        if (it->text == candidate.text &&
                            it->last_word == candidate.last_word &&
                            it->context_word == candidate.context_word) {
                            if (candidate.score > it->score) {
                                list.erase(it);
                            } else {
                                duplicate = true;
                            }
                            break;
                        }
                    }
                    if (duplicate) continue;
                    auto pos = list.begin();
                    while (pos != list.end() && pos->score >= candidate.score) {
                        ++pos;
                    }
                    list.insert(pos, std::move(candidate));
                    if (list.size() > kSentenceBeamWidth) {
                        list.resize(kSentenceBeamWidth);
                    }
                }
                ++taken;
                if (hit.freq <= 0) ++zero_taken;
            }
        }
    }
    for (const auto& item : states[n]) {
        if (result.size() >= limit) break;
        // A one-character-per-syllable chain is already emitted by the
        // compose_syllables() fallback below, and is rarely a sentence the
        // user meant; keep the sentence tier for hypotheses that contain at
        // least one multi-character word.
        if (item.text.empty() || !item.has_multi_char_word) continue;
        result.push_back(item);
    }
    return result;
}

double sentence_edge_score(std::int32_t freq, std::size_t syllables,
                           bool whole_code, bool final_particle) {
    double edge =
        std::log10(1.0 + static_cast<double>(std::max(0, freq))) +
        kSentenceLengthBonus * static_cast<double>(syllables - 1);
    if (whole_code) edge += kSentenceWholeCodeBonus;
    if (final_particle) edge += kSentenceFinalParticleBonus;
    return edge;
}

// Extend one beam state with a dictionary edge, sharing the same unigram,
// bigram, bridge, final-particle and duplicate rules as compose_sentences().
// Abbreviation composition uses a wider beam because a single long initials
// span can offer many same-frequency homophones at one state.
void relax_sentence_edge(
    std::vector<std::vector<SentenceHypothesis>>& states, std::size_t from,
    std::size_t to, const std::string& text, bool multi_char, double edge,
    bool uses_full_syllable, const BigramModel* bigram,
    std::size_t beam_width) {
    if (from >= states.size() || to >= states.size() || beam_width == 0 ||
        states[from].empty()) {
        return;
    }
    const bool bridge = is_bigram_bridge_word(text);
    const std::string head = bigram_bridge_head(text);
    for (const auto& base : states[from]) {
        double transition = 0.0;
        if (bigram && !base.last_word.empty()) {
            double weight = bigram->score(base.last_word, text);
            if (!base.context_word.empty()) {
                const double bridged = bigram->score(base.context_word, text);
                if (bridged > weight) weight = bridged;
            }
            if (weight > 0.0) transition = kBigramWeight * weight;
        }
        const double score = base.score + edge + transition;
        auto& list = states[to];
        if (list.size() >= beam_width && score <= list.back().score) {
            continue;
        }
        SentenceHypothesis candidate;
        candidate.score = score;
        candidate.text = base.text + text;
        candidate.last_word = text;
        if (bridge && !base.last_word.empty()) {
            candidate.context_word =
                base.context_word.empty() ? base.last_word : base.context_word;
        } else if (!head.empty()) {
            candidate.context_word = head;
        }
        candidate.has_multi_char_word = base.has_multi_char_word || multi_char;
        candidate.has_full_syllable =
            base.has_full_syllable || uses_full_syllable;
        bool duplicate = false;
        for (auto it = list.begin(); it != list.end(); ++it) {
            if (it->text == candidate.text &&
                it->last_word == candidate.last_word &&
                it->context_word == candidate.context_word) {
                if (candidate.score > it->score) {
                    list.erase(it);
                } else {
                    duplicate = true;
                }
                break;
            }
        }
        if (duplicate) continue;
        auto pos = list.begin();
        while (pos != list.end() && pos->score >= candidate.score) ++pos;
        list.insert(pos, std::move(candidate));
        if (list.size() > beam_width) list.resize(beam_width);
    }
}

// True when `input` can be split into single-character initials plus at
// least one complete multi-letter syllable (for example "wsyige" or
// "xianzc"). The old mixed lookup uses this to keep pure-initials input out of
// the mixed path; the unified abbreviation DP uses it only for switch gating.
bool has_full_syllable_parse(const PinyinTable& pinyin,
                             const std::string& input) {
    const std::size_t n = input.size();
    if (n == 0 || pinyin.empty()) return false;
    std::vector<std::array<unsigned char, 2>> reachable(n + 1);
    reachable[0][0] = 1;
    const std::size_t max_len = pinyin.max_syllable_length();
    for (std::size_t i = 0; i < n; ++i) {
        if (!reachable[i][0] && !reachable[i][1]) continue;
        // A single letter is always allowed as an initial.
        reachable[i + 1][0] |= reachable[i][0];
        reachable[i + 1][1] |= reachable[i][1];
        const std::size_t bound = std::min(max_len, n - i);
        for (std::size_t len = 2; len <= bound; ++len) {
            if (!pinyin.is_syllable(input.substr(i, len))) continue;
            reachable[i + len][1] |= reachable[i][0];
            reachable[i + len][1] |= reachable[i][1];
        }
    }
    return reachable[n][1] != 0;
}

// Sentence composition for abbreviation-shaped input: pure initials
// (wmmtqgy -> 我们明天去公园) and mixed full-syllable/initial spellings
// (womenmtqgy -> 我们明天去公园, womenmtqgyba -> 我们明天去公园吧).
//
// Both readings share one token graph: initials-index spans (a word whose
// character count equals the span length) and complete-syllable word edges
// (one or more complete syllables whose dictionary word has one character
// per syllable). The caller skips ordinary full-pinyin prefixes and explicit
// separators, so only abbreviation/mixed spellings reach this DP.
std::vector<SentenceHypothesis> compose_abbreviation_sentences(
    const PinyinTable& pinyin, const Dictionary& dict,
    const Dictionary& initials, const std::string& input,
    bool allow_initials, bool allow_mixed, std::size_t limit,
    const BigramModel* bigram) {
    std::vector<SentenceHypothesis> result;
    const std::size_t n = input.size();
    if (n < 2 || n > 64 || limit == 0) return result;
    if (!allow_initials && !allow_mixed) return result;
    if (!initials.is_open()) return result;
    if (allow_mixed && (pinyin.empty() || !dict.is_open())) return result;
    for (char ch : input) {
        if (ch < 'a' || ch > 'z') return result;
    }

    constexpr std::size_t kAbbrevBeamWidth = 16;
    constexpr std::size_t kAbbrevWordOptions = 12;
    constexpr std::size_t kAbbrevSingleOptions = 12;
    constexpr std::size_t kAbbrevScan = kSentenceExactScan;
    constexpr std::size_t kMaxAbbrevWordChars = 32;
    constexpr std::size_t kMaxInitialSpan = 32;
    // Mixed spellings can read the same letters as fewer full-syllable
    // characters or as many single-letter initials. Without a per-character
    // offset, splitting "ba" into two single-character initials (把 + 按) or
    // reading it as a two-character initials word adds an extra log-frequency
    // term and outranks the full syllable 吧. Subtracting this constant per
    // emitted character keeps tokenizations of one spelling comparable; pure
    // initials parses all emit the same character count, so their relative
    // ranking is unchanged.
    constexpr double kAbbrevCharacterPenalty = 9.0;
    // Bound the full-syllable DFS for very ambiguous abbreviation strings.
    constexpr std::size_t kMaxMixedNodes = 8192;
    constexpr std::size_t kMaxMixedStartNodes = 512;

    std::vector<std::vector<SentenceHypothesis>> states(n + 1);
    states[0].push_back(SentenceHypothesis{});
    std::size_t mixed_nodes = 0;
    const std::size_t max_syllable_len = pinyin.max_syllable_length();

    for (std::size_t i = 0; i < n; ++i) {
        if (states[i].empty()) continue;

        // Initials-index spans, valid both as a whole abbreviation word and
        // as one word inside a mixed spelling.
        const std::size_t initial_bound = std::min(kMaxInitialSpan, n - i);
        for (std::size_t len = 1; len <= initial_bound; ++len) {
            const auto hits =
                initials.exact(input.substr(i, len), kAbbrevScan);
            if (hits.empty()) continue;
            const std::size_t option_limit =
                len == 1 ? kAbbrevSingleOptions : kAbbrevWordOptions;
            std::size_t used = 0;
            for (const auto& hit : hits) {
                if (hit.freq <= 0) break;
                std::size_t characters = 0;
                if (!count_han_codepoints(hit.text, &characters) ||
                    characters != len) {
                    continue;
                }
                const std::size_t end = i + len;
                const bool whole = i == 0 && end == n;
                const bool final_particle =
                    end == n && i > 0 && characters == 1 &&
                    is_sentence_final_particle(hit.text);
                const double edge =
                    sentence_edge_score(hit.freq, characters, whole,
                                        final_particle) -
                    kAbbrevCharacterPenalty *
                        static_cast<double>(characters);
                relax_sentence_edge(states, i, end, hit.text,
                                    characters > 1, edge, false, bigram,
                                    kAbbrevBeamWidth);
                if (++used >= option_limit) break;
            }
        }

        // Complete-syllable dictionary words. Single-letter syllables are
        // deliberately left to the initials spans above. Full syllables are
        // only generated for mixed composition, so disabling mixed pinyin
        // leaves pure initials behavior untouched.
        if (allow_mixed && !pinyin.empty() && dict.is_open()) {
            std::vector<std::uint64_t> seen(n + 1, 0);
            std::size_t start_nodes = 0;
            std::string code;
            auto dfs = [&](auto&& self, std::size_t pos,
                           std::size_t tokens) -> void {
                if (pos >= n || start_nodes >= kMaxMixedStartNodes ||
                    mixed_nodes >= kMaxMixedNodes) {
                    return;
                }
                const std::size_t bound =
                    std::min(max_syllable_len, n - pos);
                const std::size_t original = code.size();
                for (std::size_t len = bound; len >= 2; --len) {
                    if (start_nodes >= kMaxMixedStartNodes ||
                        mixed_nodes >= kMaxMixedNodes) {
                        code.resize(original);
                        return;
                    }
                    const std::string piece = input.substr(pos, len);
                    if (!pinyin.is_syllable(piece)) continue;
                    const std::size_t next_tokens = tokens + 1;
                    if (next_tokens > kMaxAbbrevWordChars) continue;
                    code.append(piece);
                    if (!dict.has_prefix(code)) {
                        code.resize(original);
                        continue;
                    }
                    const std::size_t end = pos + len;
                    const std::uint64_t bit =
                        1ULL << (next_tokens - 1);
                    if ((seen[end] & bit) != 0) {
                        code.resize(original);
                        continue;
                    }
                    seen[end] |= bit;
                    if (++start_nodes > kMaxMixedStartNodes ||
                        ++mixed_nodes > kMaxMixedNodes) {
                        code.resize(original);
                        return;
                    }
                    const auto hits = dict.exact(code, kAbbrevScan);
                    const bool whole = i == 0 && end == n;
                    std::size_t used = 0;
                    for (const auto& hit : hits) {
                        if (hit.freq <= 0) break;
                        std::size_t characters = 0;
                        if (!count_han_codepoints(hit.text, &characters) ||
                            characters != next_tokens) {
                            continue;
                        }
                        const bool final_particle =
                            end == n && i > 0 && characters == 1 &&
                            is_sentence_final_particle(hit.text);
                        const double edge =
                            sentence_edge_score(hit.freq, characters, whole,
                                                final_particle) -
                            kAbbrevCharacterPenalty *
                                static_cast<double>(characters);
                        relax_sentence_edge(states, i, end, hit.text,
                                            characters > 1, edge, true,
                                            bigram, kAbbrevBeamWidth);
                        if (++used >= kAbbrevWordOptions) break;
                    }
                    self(self, end, next_tokens);
                    code.resize(original);
                }
            };
            dfs(dfs, i, 0);
        }
    }

    std::unordered_set<std::string> seen_text;
    for (const auto& item : states[n]) {
        if (result.size() >= limit) break;
        if (item.text.empty() || !item.has_multi_char_word) continue;
        if (item.has_full_syllable) {
            if (!allow_mixed) continue;
        } else if (!allow_initials) {
            continue;
        }
        if (!seen_text.insert(item.text).second) continue;
        result.push_back(item);
    }
    return result;
}

}  // namespace

void Engine::load_traditional_converter() {
    if (!config_.traditional || traditional_.loaded()) return;
    traditional_.load(join_path(data_dir_, "opencc"));
}

void Engine::load_config() {
    config_.load(config_file_path());
    if (config_.shuangpin.empty()) {
        // Switching back to full pinyin must drop the previously loaded scheme;
        // otherwise the stale table keeps converting every keystroke.
        shuangpin_.clear();
        return;
    }
    // The vendor schemas are named pinyin.<scheme>-shuangpin.schema.json while
    // the config value / qingwu-config use the short name ("xiaohe"). Accept
    // both spellings, and also an explicit "...-shuangpin" config value.
    const std::string schema_dir = join_path(data_dir_, "schemas");
    for (const std::string& name : {config_.shuangpin,
                                    config_.shuangpin + "-shuangpin"}) {
        if (shuangpin_.load(
                join_path(schema_dir, "pinyin." + name + ".schema.json"))) {
            return;
        }
    }
    shuangpin_.clear();
}

void Engine::load_phrases() {
    phrases_.clear();
    if (!config_.enable_phrases) return;
    std::ifstream in(phrases_file_path());
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string stripped = trimmed(line);
        if (stripped.empty() || stripped.front() == '#') continue;
        // "<code><TAB><text>": the code is letters only because digits are
        // candidate selection keys inside the composition.
        const std::size_t tab = stripped.find('\t');
        if (tab == std::string::npos) continue;
        std::string code = trimmed(stripped.substr(0, tab));
        const std::string text = trimmed(stripped.substr(tab + 1));
        if (code.empty() || text.empty() || code.size() > 16 ||
            text.size() > 4096) {
            continue;
        }
        bool valid = true;
        for (char& ch : code) {
            if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
            if (ch < 'a' || ch > 'z') {
                valid = false;
                break;
            }
        }
        if (!valid) continue;
        auto& list = phrases_[code];
        if (list.size() >= 10) continue;
        if (std::find(list.begin(), list.end(), text) != list.end()) continue;
        list.push_back(text);
    }
}

void Engine::load_memory() {
    memory_.clear();
    std::ifstream in(join_path(user_dir_, "memory.tsv"));
    if (!in) return;
    std::string line;
    std::size_t lines = 0;
    while (std::getline(in, line)) {
        if (++lines > kMaxMemoryLoadLines) break;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string stripped = trimmed(line);
        if (stripped.empty() || stripped.front() == '#') continue;
        const std::size_t first = stripped.find('\t');
        if (first == std::string::npos) continue;
        const std::size_t second = stripped.find('\t', first + 1);
        if (second == std::string::npos ||
            stripped.find('\t', second + 1) != std::string::npos) {
            continue;
        }
        const std::string code = trimmed(stripped.substr(0, first));
        const std::string text =
            trimmed(stripped.substr(first + 1, second - first - 1));
        const std::string count_text = trimmed(stripped.substr(second + 1));
        if (code.empty() || code.size() > 128 || text.empty() ||
            text.size() > 4096 || text.find('\n') != std::string::npos ||
            text.find('\t') != std::string::npos) {
            continue;
        }
        bool valid_code = true;
        for (char ch : code) {
            if (ch < 'a' || ch > 'z') {
                valid_code = false;
                break;
            }
        }
        if (!valid_code) continue;
        long value = 0;
        try {
            std::size_t parsed = 0;
            value = std::stol(count_text, &parsed);
            if (parsed != count_text.size() || value <= 0) continue;
        } catch (const std::exception&) {
            continue;
        }
        const std::int32_t count = static_cast<std::int32_t>(
            std::min<long>(value, kMaxMemoryCount));
        auto found = memory_.find(code);
        if (found == memory_.end()) {
            if (memory_.size() >= kMaxMemoryLoadCodes) continue;
            found = memory_.emplace(code, std::vector<MemoryEntry>{}).first;
        }
        auto& list = found->second;
        bool updated = false;
        for (auto& entry : list) {
            if (entry.text == text) {
                if (count > entry.count) entry.count = count;
                updated = true;
                break;
            }
        }
        if (!updated && list.size() < kMaxMemoryEntriesPerCode) {
            list.push_back(MemoryEntry{text, count});
        }
    }
    if (memory_.size() > kMaxMemoryCodes) {
        std::vector<std::pair<std::int64_t, std::string>> totals;
        totals.reserve(memory_.size());
        for (const auto& item : memory_) {
            std::int64_t total = 0;
            for (const auto& entry : item.second) total += entry.count;
            totals.emplace_back(total, item.first);
        }
        std::sort(totals.begin(), totals.end(),
                  [](const auto& a, const auto& b) {
                      if (a.first != b.first) return a.first < b.first;
                      return a.second > b.second;
                  });
        const std::size_t excess = memory_.size() - kMaxMemoryCodes;
        for (std::size_t i = 0; i < excess; ++i) {
            memory_.erase(totals[i].second);
        }
    }
}

bool Engine::save_memory() const {
    if (user_dir_.empty()) return false;
    if (!ensure_dir(user_dir_)) return false;
    const std::string path = join_path(user_dir_, "memory.tsv");
    if (memory_.empty()) {
        std::ifstream existing(path);
        if (!existing) return true;
    }
    const std::string tmp = path + ".tmp";
    std::ofstream out(tmp, std::ios::trunc);
    if (!out) return false;
    out << "# 青梧本地短语/整句记忆：输入编码<TAB>文字<TAB>次数\n";
    for (const auto& item : memory_) {
        if (item.first.empty() || item.first.size() > 128) continue;
        for (const auto& entry : item.second) {
            if (entry.text.empty() || entry.text.size() > 4096 ||
                entry.count <= 0 ||
                entry.text.find('\n') != std::string::npos ||
                entry.text.find('\t') != std::string::npos) {
                continue;
            }
            out << item.first << '\t' << entry.text << '\t' << entry.count
                << '\n';
        }
    }
    out.flush();
    if (!out) {
        out.close();
        std::remove(tmp.c_str());
        return false;
    }
    out.close();
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        std::remove(tmp.c_str());
        return false;
    }
    return true;
}

void Engine::record_memory(const std::string& code, const std::string& text) {
    if (!config_.enable_memory || code.empty() || code.size() > 128 ||
        text.empty() || text.size() > 4096 ||
        text.find('\n') != std::string::npos ||
        text.find('\t') != std::string::npos) {
        return;
    }
    for (char ch : code) {
        if (ch < 'a' || ch > 'z') return;
    }
    auto found = memory_.find(code);
    if (found == memory_.end()) {
        if (memory_.size() >= kMaxMemoryCodes) {
            // Full cache: evict the least-used code bucket (ties broken by
            // the lexicographically largest code so the choice is stable).
            auto victim = memory_.end();
            std::int64_t lowest_total = 0;
            for (auto it = memory_.begin(); it != memory_.end(); ++it) {
                std::int64_t total = 0;
                for (const auto& entry : it->second) total += entry.count;
                if (victim == memory_.end() || total < lowest_total ||
                    (total == lowest_total && it->first > victim->first)) {
                    victim = it;
                    lowest_total = total;
                }
            }
            if (victim != memory_.end()) memory_.erase(victim);
        }
        found = memory_.emplace(code, std::vector<MemoryEntry>{}).first;
    }
    auto& list = found->second;
    for (auto& entry : list) {
        if (entry.text == text) {
            if (entry.count < kMaxMemoryCount) ++entry.count;
            return;
        }
    }
    if (list.size() < kMaxMemoryEntriesPerCode) {
        list.push_back(MemoryEntry{text, 1});
        return;
    }
    // Full code bucket: evict a one-off entry for a newly selected phrase;
    // established entries keep their slot.
    auto weakest = std::min_element(
        list.begin(), list.end(),
        [](const MemoryEntry& a, const MemoryEntry& b) {
            return a.count < b.count;
        });
    if (weakest != list.end() && weakest->count <= 1) {
        *weakest = MemoryEntry{text, 1};
    }
}

std::string Engine::expand_phrase(const std::string& text) const {
    std::string out = text;
    if (out.find('{') == std::string::npos) return out;
    std::time_t now = std::time(nullptr);
    std::tm tm {};
    if (localtime_r(&now, &tm) == nullptr) return out;
    auto format = [&tm](const char* pattern) {
        char buffer[64];
        if (std::strftime(buffer, sizeof(buffer), pattern, &tm) == 0) {
            return std::string{};
        }
        return std::string(buffer);
    };
    auto replace_all = [](std::string& target, const std::string& token,
                          const std::string& value) {
        if (token.empty() || value.empty()) return;
        std::size_t pos = 0;
        while ((pos = target.find(token, pos)) != std::string::npos) {
            target.replace(pos, token.size(), value);
            pos += value.size();
        }
    };
    // Build the Chinese date from ASCII pieces: the C locale may reject
    // multibyte characters inside a strftime() format string.
    const std::string cn_date = format("%Y") + "年" + format("%m") + "月" +
                                format("%d") + "日";
    replace_all(out, "{cn_date}", cn_date);
    replace_all(out, "{date}", format("%Y-%m-%d"));
    replace_all(out, "{time}", format("%H:%M"));
    replace_all(out, "{datetime}", format("%Y-%m-%d %H:%M"));
    replace_all(out, "{year}", format("%Y"));
    replace_all(out, "{month}", format("%m"));
    replace_all(out, "{day}", format("%d"));
    static const char* const kWeekdays[] = {"周日", "周一", "周二", "周三",
                                            "周四", "周五", "周六"};
    replace_all(out, "{weekday}", kWeekdays[tm.tm_wday % 7]);
    return out;
}

bool Engine::read_user_dict_file(const std::string& path) {
    // Both user.tsv and a staged import use "<text><TAB><count>"; a
    // "#replace" comment makes the file an authoritative snapshot instead of
    // an overlay. Operates on user_freq_ directly so reload_config() can apply
    // an overlay on top of unsaved in-memory counts.
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        if (line[first] == '#') {
            const std::string marker = trimmed(line.substr(first));
            if (marker == "#replace" || marker == "#替换") {
                user_freq_.clear();
                continue;
            }
            // Incremental removal op ("#remove<TAB>word"): applying it to the
            // live table keeps counts this session learned for other words.
            static const std::string kRemovePrefixes[] = {"#remove", "#删除"};
            for (const std::string& prefix : kRemovePrefixes) {
                const std::size_t len = prefix.size();
                if (marker.compare(0, len, prefix) == 0 &&
                    marker.size() > len &&
                    (marker[len] == ' ' || marker[len] == '\t')) {
                    const std::string word = trimmed(marker.substr(len + 1));
                    if (!word.empty()) user_freq_.erase(word);
                    break;
                }
            }
            continue;
        }
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0) continue;
        try {
            const long value = std::stol(line.substr(tab + 1));
            if (value > 0 && value <= 2147483647L) {
                user_freq_[line.substr(0, tab)] =
                    static_cast<std::int32_t>(value);
            }
        } catch (const std::exception&) {
            // Ignore a malformed line; the rest of the dictionary is usable.
        }
    }
    return true;
}

void Engine::apply_pending_user_dict() {
    // qingwu-config stages ordered edits here (imports, #remove ops or an
    // authoritative #replace) because the running addon's save() on exit would
    // otherwise overwrite them. Apply on top of the in-memory table, persist
    // immediately and only then drop the file: a crash before the next normal
    // save cannot lose the edit, and the engine no longer overwrites it with
    // stale counts on exit.
    const std::string pending = join_path(user_dir_, "user.import.tsv");
    if (read_user_dict_file(pending) && save()) {
        std::remove(pending.c_str());
    }
}

void Engine::load_user_dict() {
    user_freq_.clear();
    read_user_dict_file(join_path(user_dir_, "user.tsv"));
    apply_pending_user_dict();
}

bool Engine::initialize(const std::string& data_dir, const std::string& user_dir) {
    data_dir_ = data_dir;
    user_dir_ = user_dir.empty() ? user_data_dir() : user_dir;
    ensure_dir(user_dir_);
    load_config();
    load_traditional_converter();
    // default_english describes the startup mode only; a later reload must not
    // yank the user out of English (or Chinese) mid-session.
    english_ = config_.default_english;
    load_user_dict();
    load_memory();
    load_phrases();
    bigram_.load(join_path(data_dir_, "qingwu-bigrams.tsv"));
    pinyin_.load(join_path(data_dir_, "qingwu.syllables"));
    if (!dict_.open(join_path(data_dir_, "qingwu.dict.bin"))) return false;
    initials_.open(join_path(data_dir_, "qingwu.initials.bin"));
    return true;
}

void Engine::reload_config() {
    load_config();
    // qingwu-config can add or remove phrases between reloads; picking up the
    // file here makes "qingwu-config --add-phrase ... && fcitx5 -r" work like
    // every other option.
    load_phrases();
    // A hot reload is also how user-dictionary edits (--remove-user,
    // --clear-user, --import) and staged imports take effect without
    // restarting the input method.
    apply_pending_user_dict();
    if (!config_.paired_punctuation) pending_closers_.clear();
    load_traditional_converter();
    refresh_candidates();
}

void Engine::reset_composition() {
    raw_input_.clear();
    input_.clear();
    cursor_ = 0;
    candidates_.clear();
    quick_uuid_.clear();
    page_ = 0;
    clear_edit_history();
}

void Engine::clear_edit_history() {
    undo_stack_.clear();
    redo_stack_.clear();
}

void Engine::remember_edit() {
    constexpr std::size_t kHistoryLimit = 128;
    undo_stack_.push_back(HistoryState{raw_input_, cursor_});
    if (undo_stack_.size() > kHistoryLimit) undo_stack_.erase(undo_stack_.begin());
    redo_stack_.clear();
}

bool Engine::undo_composition() {
    if (undo_stack_.empty()) return false;
    redo_stack_.push_back(HistoryState{raw_input_, cursor_});
    if (redo_stack_.size() > 128) redo_stack_.erase(redo_stack_.begin());
    HistoryState state = std::move(undo_stack_.back());
    undo_stack_.pop_back();
    raw_input_ = std::move(state.raw);
    cursor_ = state.cursor;
    rebuild_input();
    refresh_candidates();
    if (raw_input_.empty()) clear_edit_history();
    return true;
}

bool Engine::redo_composition() {
    if (redo_stack_.empty()) return false;
    undo_stack_.push_back(HistoryState{raw_input_, cursor_});
    if (undo_stack_.size() > 128) undo_stack_.erase(undo_stack_.begin());
    HistoryState state = std::move(redo_stack_.back());
    redo_stack_.pop_back();
    raw_input_ = std::move(state.raw);
    cursor_ = state.cursor;
    rebuild_input();
    refresh_candidates();
    if (raw_input_.empty()) clear_edit_history();
    return true;
}

void Engine::reset() {
    reset_composition();
    // Pending auto-paired closers belong to the application text at the old
    // caret; never carry them across a focus/context reset.
    pending_closers_.clear();
}

bool Engine::save() {
    if (user_dir_.empty()) return false;
    if (!ensure_dir(user_dir_)) return false;
    // Only user learning data is persisted here. config.json is owned by
    // qingwu-config / manual edits: the engine never mutates the in-memory
    // config, so writing it back would clobber changes made between fcitx
    // start and exit (e.g. "qingwu-config --set ... && fcitx -r", whose exit
    // hook fires before the new instance loads the file).
    // Write to a sibling file and rename, so a crash or a full disk mid-write
    // cannot leave a half-written user.tsv behind.
    const std::string path = join_path(user_dir_, "user.tsv");
    const std::string tmp = path + ".tmp";
    std::ofstream out(tmp, std::ios::trunc);
    if (!out) return false;
    for (const auto& item : user_freq_) {
        if (item.second > 0 && item.first.find('\n') == std::string::npos &&
            item.first.find('\t') == std::string::npos) {
            out << item.first << '\t' << item.second << '\n';
        }
    }
    out.flush();
    if (!out) {
        out.close();
        std::remove(tmp.c_str());
        return false;
    }
    out.close();
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        std::remove(tmp.c_str());
        return false;
    }
    return save_memory();
}

std::size_t Engine::page_size() const {
    return config_.page_size < 1 ? 1u : static_cast<std::size_t>(config_.page_size);
}

std::size_t Engine::raw_prefix_length(std::size_t input_bytes) const {
    // Shuangpin consumes two raw keys per syllable; everything else is a
    // byte-for-byte match apart from the optional '\'' separators.
    if (shuangpin_.valid() && input_bytes < input_.size()) {
        std::size_t keys = 0;
        std::size_t i = 0;
        for (; i < raw_input_.size() && keys < 2; ++i) {
            if (raw_input_[i] != '\'') ++keys;
        }
        return i;
    }
    std::size_t seen = 0;
    std::size_t i = 0;
    for (; i < raw_input_.size() && seen < input_bytes; ++i) {
        if (raw_input_[i] != '\'') ++seen;
    }
    return i;
}

void Engine::rebuild_input() {
    // Editing can leave the caret one past the end; keep it valid before the
    // pinyin is rebuilt. Inserts at the end therefore need no special case.
    if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
    // The syllable separator is display-only: leaving it in the lookup key
    // makes "xi'an" miss every dictionary code, so strip it here.
    std::string keys;
    keys.reserve(raw_input_.size());
    for (char c : raw_input_) {
        if (c != '\'') keys.push_back(c);
    }
    input_ = shuangpin_.valid() ? shuangpin_.convert(keys) : keys;
}

std::string Engine::output_text(const std::string& text) const {
    if (!config_.traditional) return text;
    return traditional_.convert(text);
}

std::vector<Candidate> Engine::visible_candidates() const {
    std::vector<Candidate> result;
    const std::size_t begin = static_cast<std::size_t>(page_) * page_size();
    if (begin >= candidates_.size()) return result;
    const std::size_t end = std::min(candidates_.size(), begin + page_size());
    result.assign(candidates_.begin() + begin, candidates_.begin() + end);
    if (config_.traditional) {
        for (auto& candidate : result) candidate.text = output_text(candidate.text);
    }
    return result;
}

std::vector<Candidate> Engine::display_candidates() const {
    std::vector<Candidate> result = candidates_;
    if (config_.traditional) {
        for (auto& candidate : result) candidate.text = output_text(candidate.text);
    }
    return result;
}

int Engine::page_count() const {
    if (candidates_.empty()) return 0;
    const std::size_t size = page_size();
    return static_cast<int>((candidates_.size() + size - 1) / size);
}

void Engine::set_page(int page) {
    const int pages = page_count();
    if (pages <= 0) {
        page_ = 0;
        return;
    }
    if (page < 0) page = 0;
    if (page >= pages) page = pages - 1;
    page_ = page;
}

void Engine::add_candidates(const std::vector<DictCandidate>& source, int kind,
                            std::size_t consumed, std::size_t raw_consumed,
                            std::size_t limit) {
    for (const auto& item : source) {
        if (item.text.empty()) continue;
        if (candidates_.size() >= limit) break;
        Candidate c;
        c.text = item.text;
        c.comment = item.code;
        c.consumed = consumed;
        c.raw_consumed = raw_consumed;
        c.kind = kind;
        std::int64_t boost = 0;
        const auto learned = user_freq_.find(item.text);
        if (learned != user_freq_.end() && learned->second > 0) {
            // One selection should normally move the chosen word to the top
            // of its own candidate tier.  Cap the boost below one tier gap
            // (1e9) so learned words still cannot jump ahead of exact matches
            // from the initials/prefix tiers.
            const std::int64_t uses =
                std::min<std::int64_t>(learned->second, 9);
            boost = uses * 100000000LL;
        }
        // Prefix completions and initialism matches are both suggestions for
        // an incomplete or ambiguous spelling.  Put them on the same tier so
        // word frequency arbitrates (nh -> 你好 beats a rare zero-frequency
        // full-prefix phrase such as 嗯哼哼).  The 1e9 gap below exact words
        // still keeps learned boosts inside their own tier.
        const int tier = kind == 3 ? 2 : kind;
        // Positive-frequency exact words and prefix completions are stronger
        // evidence than a synthesized sentence (beijingdaxu -> 北京大学 beats
        // 北京大许 + 北京大学 is a real prefix word). Zero-frequency
        // supplement entries stay below sentences so they cannot outrank a
        // natural segmentation (我是水 must not beat 我是谁) while remaining
        // above the single-character fallback tier.
        std::int64_t base =
            static_cast<std::int64_t>(10 - tier) * 1000000000LL;
        if (item.freq <= 0 && (kind == 1 || kind == 2)) {
            base = 7300000000LL;
        }
        c.score = base + item.freq + boost;
        candidates_.push_back(std::move(c));
    }
}

std::string Engine::compose_syllables(const std::string& input) const {
    if (pinyin_.empty()) return {};
    const auto parts = pinyin_.split(input);
    if (parts.size() < 2) return {};
    std::string out;
    for (const auto& syllable : parts) {
        const auto hits = dict_.exact(syllable, 1);
        if (hits.empty()) return {};
        out += hits.front().text;
    }
    return out;
}

std::vector<DictCandidate> Engine::mixed_pinyin_candidates(
    const std::string& query, std::size_t limit) const {
    if (limit == 0 || query.empty() || !dict_.is_open() || pinyin_.empty()) {
        return {};
    }
    if (query.size() > 64) return {};
    for (char ch : query) {
        if (ch < 'a' || ch > 'z') return {};
    }
    // Ordinary full pinyin (including complete sentences and unfinished
    // prefixes such as "zhongg") is already handled by exact / prefix lookup;
    // mixed lookup only adds value when even a trailing partial syllable
    // cannot explain the spelling.
    if (pinyin_.is_pinyin_prefix(query)) return {};

    constexpr std::size_t kMaxMixedPatterns = 64;
    constexpr std::size_t kMaxMixedNodes = 16384;
    constexpr std::size_t kMaxMixedCodes = 2048;
    const std::size_t n = query.size();
    const std::size_t max_len = pinyin_.max_syllable_length();

    // Can the suffix starting at each byte be split into legal syllables or
    // single-letter initials? Skip dead branches before collecting patterns.
    std::vector<unsigned char> can_finish(n + 1, 0);
    can_finish[n] = 1;
    for (std::size_t pos = n; pos-- > 0;) {
        if (can_finish[pos + 1] &&
            !pinyin_.syllables_starting_with(query[pos]).empty()) {
            can_finish[pos] = 1;
        }
        const std::size_t bound = std::min(max_len, n - pos);
        for (std::size_t len = bound; len >= 2; --len) {
            if (can_finish[pos + len] &&
                pinyin_.is_syllable(query.substr(pos, len))) {
                can_finish[pos] = 1;
                break;
            }
        }
    }
    if (!can_finish[0]) return {};

    // A mixed spelling has at least one complete syllable (two or more
    // letters) and at least one one-letter abbreviation. Pure full pinyin and
    // pure initials never enter this path: the former is skipped above and
    // the latter is already served by the initials index.
    std::vector<std::vector<std::string>> patterns;
    std::vector<std::string> tokens;
    auto collect = [&](auto&& self, std::size_t pos, bool has_full,
                       bool has_initial) -> void {
        if (patterns.size() >= kMaxMixedPatterns) return;
        if (pos == n) {
            if (has_full && has_initial) patterns.push_back(tokens);
            return;
        }
        if (!can_finish[pos]) return;
        const std::size_t bound = std::min(max_len, n - pos);
        for (std::size_t len = bound; len >= 2; --len) {
            std::string piece = query.substr(pos, len);
            if (!pinyin_.is_syllable(piece)) continue;
            tokens.push_back(std::move(piece));
            self(self, pos + len, true, has_initial);
            tokens.pop_back();
            if (patterns.size() >= kMaxMixedPatterns) return;
        }
        if (!pinyin_.syllables_starting_with(query[pos]).empty() &&
            can_finish[pos + 1]) {
            tokens.emplace_back(1, query[pos]);
            self(self, pos + 1, has_full, true);
            tokens.pop_back();
        }
    };
    collect(collect, 0, false, false);
    if (patterns.empty()) return {};

    // Expand each pattern into complete pinyin codes. Dictionary prefix probes
    // prune branches that cannot become a word, and the node/code ceilings
    // bound worst-case work for very ambiguous spellings.
    std::vector<DictCandidate> matches;
    std::unordered_set<std::string> tried_codes;
    std::size_t nodes = 0;
    auto expand = [&](auto&& self, const std::vector<std::string>& pattern,
                      std::size_t index, const std::string& prefix) -> void {
        if (nodes >= kMaxMixedNodes || tried_codes.size() >= kMaxMixedCodes) {
            return;
        }
        const std::string& token = pattern[index];
        const bool last = index + 1 == pattern.size();
        if (token.size() == 1) {
            const auto& options = pinyin_.syllables_starting_with(token[0]);
            for (const auto& syllable : options) {
                if (nodes++ >= kMaxMixedNodes ||
                    tried_codes.size() >= kMaxMixedCodes) {
                    break;
                }
                std::string code = prefix + syllable;
                if (last) {
                    if (!tried_codes.insert(code).second) continue;
                    auto hits = dict_.exact(code, limit);
                    for (auto& hit : hits) matches.push_back(std::move(hit));
                } else if (dict_.has_prefix(code)) {
                    self(self, pattern, index + 1, code);
                }
            }
            return;
        }
        if (nodes++ >= kMaxMixedNodes ||
            tried_codes.size() >= kMaxMixedCodes) {
            return;
        }
        std::string code = prefix + token;
        if (last) {
            if (!tried_codes.insert(code).second) return;
            auto hits = dict_.exact(code, limit);
            for (auto& hit : hits) matches.push_back(std::move(hit));
        } else if (dict_.has_prefix(code)) {
            self(self, pattern, index + 1, code);
        }
    };
    for (const auto& pattern : patterns) {
        if (nodes >= kMaxMixedNodes || tried_codes.size() >= kMaxMixedCodes) {
            break;
        }
        expand(expand, pattern, 0, std::string());
    }
    if (matches.empty()) return {};

    std::sort(matches.begin(), matches.end(),
              [](const DictCandidate& a, const DictCandidate& b) {
                  if (a.freq != b.freq) return a.freq > b.freq;
                  if (a.text != b.text) return a.text < b.text;
                  return a.code < b.code;
              });
    std::vector<DictCandidate> result;
    result.reserve(std::min(limit, matches.size()));
    std::unordered_set<std::string> seen_text;
    for (auto& hit : matches) {
        if (result.size() >= limit) break;
        if (!seen_text.insert(hit.text).second) continue;
        result.push_back(std::move(hit));
    }
    return result;
}

bool Engine::quick_mode_active() const {
    // "v" is not a valid full-pinyin initial, so valid quick prefixes are
    // free for quick symbols / dates. Shuangpin maps v to an initial, so keep
    // normal conversion there instead. Invalid v-prefixed codes (for example
    // "vip") fall through to user phrases and the normal pipeline.
    if (shuangpin_.valid() || raw_input_.empty() || raw_input_[0] != 'v') {
        return false;
    }
    const std::string code = raw_input_.substr(1);
    if (quick_code_prefix(code)) return true;
    if (calc_code_tail(code, nullptr) || rmb_code_tail(code, nullptr) ||
        unicode_code_tail(code, nullptr)) {
        return true;
    }
    return quick_tool_letter_prefix(code);
}

bool Engine::calculator_active() const {
    if (shuangpin_.valid() || raw_input_.empty() || raw_input_[0] != 'v') {
        return false;
    }
    return calc_code_tail(raw_input_.substr(1), nullptr);
}

void Engine::refresh_quick_candidates() {
    candidates_.clear();
    page_ = 0;
    if (raw_input_.size() < 2) return;

    const std::string code = raw_input_.substr(1);
    if (code != "uuid") quick_uuid_.clear();
    std::vector<std::pair<std::string, std::string>> matches;

    {
        std::string tail;
        std::string tool_text;
        std::string tool_comment;
        bool tool_mode = false;
        if (calc_code_tail(code, &tail)) {
            tool_mode = true;
            tool_comment = "=";
            if (!tail.empty()) tool_text = evaluate_calculator(tail);
        } else if (rmb_code_tail(code, &tail)) {
            tool_mode = true;
            tool_comment = "RMB";
            if (!tail.empty()) tool_text = rmb_uppercase(tail);
        } else if (unicode_code_tail(code, &tail)) {
            tool_mode = true;
            tool_comment = "Unicode";
            if (!tail.empty()) tool_text = unicode_character(tail);
        } else if (code == "uuid") {
            tool_mode = true;
            tool_comment = "UUID v4";
            if (quick_uuid_.empty()) quick_uuid_ = random_uuid_v4();
            tool_text = quick_uuid_;
        }
        if (tool_mode) {
            if (!tool_text.empty()) {
                Candidate c;
                c.text = std::move(tool_text);
                c.comment = std::move(tool_comment);
                c.consumed = raw_input_.size();
                c.raw_consumed = raw_input_.size();
                c.kind = 5;
                c.score = 0;
                candidates_.push_back(std::move(c));
            }
            return;
        }
    }

    if (code.size() == 1 && code[0] >= '1' && code[0] <= '9') {
        // Symbol categories: v1 punctuation, v2 brackets, v3 math,
        // v4 arrows/shapes, v5 circled numbers/units, v6 common marks,
        // v7 Greek letters, v8 box drawing/blocks, v9 common emoji.
        static const std::vector<std::vector<std::string>> kCategories = {
            {},
            {"，", "。", "？", "！", "；", "：", "、", "……", "——", "《",
             "》", "【", "】", "（", "）", "“", "”", "‘", "’", "·", "～",
             "￥"},
            {"（", "）", "【", "】", "《", "》", "「", "」", "『", "』",
             "“", "”", "‘", "’", "〔", "〕", "〈", "〉", "〖", "〗"},
            {"＋", "－", "×", "÷", "＝", "≠", "≈", "≤", "≥", "±", "∞",
             "∑", "√", "°", "％", "‰", "½", "¼", "¾", "π"},
            {"→", "←", "↑", "↓", "↔", "⇒", "⇐", "⇔", "★", "☆", "●",
             "○", "◆", "◇", "■", "□", "▲", "△", "▼", "▽", "✓", "✗",
             "♥", "♪"},
            {"①", "②", "③", "④", "⑤", "⑥", "⑦", "⑧", "⑨", "⑩", "⑴",
             "⑵", "⑶", "⑷", "⑸", "㎏", "㎝", "㎞", "㎡", "℃", "℉", "€",
             "£", "¥"},
            {"©", "®", "™", "§", "¶", "※", "†", "‡", "•", "◦", "№",
             "℡", "℅", "☑", "☐", "☺", "☹", "♠", "♣", "♦", "♤", "♡",
             "♢", "♧"},
            {"α", "β", "γ", "δ", "ε", "ζ", "η", "θ", "ι", "κ", "λ",
             "μ", "ν", "ξ", "ο", "π", "ρ", "σ", "τ", "υ", "φ", "χ",
             "ψ", "ω", "Α", "Β", "Γ", "Δ", "Ε", "Ζ", "Η", "Θ", "Ι",
             "Κ", "Λ", "Μ", "Ν", "Ξ", "Ο", "Π", "Ρ", "Σ", "Τ", "Υ",
             "Φ", "Χ", "Ψ", "Ω"},
            {"─", "│", "┌", "┐", "└", "┘", "├", "┤", "┬", "┴", "┼",
             "═", "║", "╔", "╗", "╚", "╝", "╠", "╣", "╦", "╩", "╬",
             "░", "▒", "▓", "█", "▀", "▄", "▌", "▐", "◢", "◣", "◤",
             "◥", "▣", "▤", "▥", "▦", "▧"},
            {"😀", "😁", "😂", "🤣", "😊", "😍", "😘", "😎", "🤔", "😅",
             "😭", "😡", "👍", "👎", "👏", "🙏", "🎉", "❤️", "🔥", "✨",
             "💯", "🌹", "🍺", "☕"},
        };
        for (const std::string& symbol : kCategories[code[0] - '0']) {
            matches.emplace_back(symbol, code);
        }
    } else {
        std::time_t now = std::time(nullptr);
        std::tm tm {};
        if (localtime_r(&now, &tm) != nullptr) {
            auto format = [&tm](const char* pattern) {
                char buffer[64];
                if (std::strftime(buffer, sizeof(buffer), pattern, &tm) == 0) {
                    return std::string{};
                }
                return std::string(buffer);
            };
            static const char* const kWeekdays[] = {"周日", "周一", "周二",
                                                    "周三", "周四", "周五",
                                                    "周六"};
            struct QuickEntry {
                const char* code;
                std::string text;
            };
            const std::vector<QuickEntry> entries = {
                {"rq", format("%Y-%m-%d")},
                {"rqcn", format("%Y年%m月%d日")},
                {"rqsj", format("%Y-%m-%d %H:%M")},
                {"sj", format("%H:%M")},
                {"xq", kWeekdays[tm.tm_wday % 7]},
                {"n", format("%Y")},
                {"y", format("%m")},
                {"d", format("%d")},
                {"zt", local_date_with_offset(-1)},
                {"jt", local_date_with_offset(0)},
                {"mt", local_date_with_offset(1)},
                {"ht", local_date_with_offset(2)},
                {"qt", local_date_with_offset(-2)},
            };
            for (const auto& entry : entries) {
                const std::string key = entry.code;
                if (!entry.text.empty() && key.rfind(code, 0) == 0) {
                    matches.emplace_back(entry.text, key);
                }
            }
            // Exact code first, then shortest prefix (vrq -> rq, rqcn, rqsj).
            std::stable_sort(matches.begin(), matches.end(),
                             [&code](const std::pair<std::string, std::string>& a,
                                     const std::pair<std::string, std::string>& b) {
                                 const bool a_exact = a.second == code;
                                 const bool b_exact = b.second == code;
                                 if (a_exact != b_exact) return a_exact;
                                 return a.second.size() < b.second.size();
                             });
        }
    }

    for (const auto& item : matches) {
        Candidate c;
        c.text = item.first;
        c.comment = "v" + item.second;
        c.consumed = raw_input_.size();
        c.raw_consumed = raw_input_.size();
        c.kind = 5;
        c.score = 0;
        candidates_.push_back(std::move(c));
    }
}

void Engine::refresh_candidates() {
    candidates_.clear();
    page_ = 0;
    if (input_.empty()) return;
    if (quick_mode_active()) {
        refresh_quick_candidates();
        return;
    }

    constexpr std::size_t kMaxCandidates = 120;
    // Cap prefix completions below one screen so single-character partial
    // candidates stay reachable on page one for the 9-item default window.
    constexpr std::size_t kPrefixCandidates = 8;
    const auto variants = pinyin_.fuzzy_variants(input_, config_.fuzzy);

    // 0. User phrases ("qingwu-config --add-phrase zg 中国") win over the
    //    dictionary: an explicit mapping is the user's own preference, exactly
    //    like a learned word but without waiting for learning to kick in.
    if (config_.enable_phrases) {
        const auto found = phrases_.find(input_);
        if (found != phrases_.end()) {
            for (const std::string& text : found->second) {
                Candidate c;
                c.text = text;
                c.comment = "自";
                c.consumed = input_.size();
                c.raw_consumed = raw_input_.size();
                c.kind = 0;
                // Above both the sentence tier and the separator sentence.
                c.score = 10LL * 1000000000LL + 2;
                candidates_.push_back(std::move(c));
            }
        }
    }

    // 0. Local phrase/sentence memory: a previously committed composition for
    //    this exact pinyin code is offered above ordinary exact words, so a
    //    naturally corrected sentence stays corrected on the next use.
    if (config_.enable_memory && !memory_.empty()) {
        const auto found = memory_.find(input_);
        if (found != memory_.end()) {
            for (const MemoryEntry& entry : found->second) {
                if (entry.text.empty()) continue;
                Candidate c;
                c.text = entry.text;
                c.comment = "记";
                c.consumed = input_.size();
                c.raw_consumed = raw_input_.size();
                c.kind = 0;
                c.score = kMemoryScoreBase +
                          std::min<std::int64_t>(entry.count, kMaxMemoryCount);
                candidates_.push_back(std::move(c));
            }
        }
    }

    // 0a. A full sentence built from the whole input is the most likely intent.
    //     Greedy dictionary-word segmentation outranks a plain one-character-
    //     per-syllable chain: the latter is a useful fallback for unknown
    //     sentences, but e.g. "shurufa" should not show 书如发 above 输入法.
    if (config_.enable_sentence) {
        // Only this many sentence candidates can ever reach the final list
        // (user phrases/memory above already occupy the rest). Once they are
        // filled, further fuzzy variants cannot change the outcome, so long
        // all-fuzzy input does not pay for DP runs whose results are dropped.
        const std::size_t sentence_slots =
            candidates_.size() < kMaxCandidates
                ? kMaxCandidates - candidates_.size()
                : 0;
        if (sentence_slots > 0) {
            std::vector<Candidate> sentence;
            std::unordered_set<std::string> seen_sentence;
            auto add_sentence = [&](const std::string& text,
                                    std::int64_t score) {
                if (text.empty() || text.size() < 6 ||
                    !seen_sentence.insert(text).second) {
                    return;
                }
                Candidate c;
                c.text = text;
                c.comment = "句";
                c.consumed = input_.size();
                c.kind = 0;
                c.score = score;
                sentence.push_back(std::move(c));
            };
            std::vector<int> explicit_dist;
            if (!shuangpin_.valid() &&
                raw_input_.find('\'') != std::string::npos) {
                explicit_dist = syllable_counts_with_separators(
                    pinyin_, input_, raw_input_);
            }
            for (const auto& variant : variants) {
                if (sentence.size() >= sentence_slots) break;
                const std::vector<int>* dist_override =
                    (variant == input_ && !explicit_dist.empty())
                        ? &explicit_dist
                        : nullptr;
                const BigramModel* bigram =
                    (config_.enable_bigram && !bigram_.empty()) ? &bigram_
                                                               : nullptr;
                const auto hypotheses = compose_sentences(
                    pinyin_, dict_, variant, kSentenceHypotheses,
                    dist_override, bigram, variant == input_);
                // When the spelling is itself a dictionary word (nihao,
                // shurufa) only the top hypothesis belongs in the sentence
                // tier; the exact tier already lists every homophone, and
                // extra DP alternatives would push those real words off page
                // one. For a composed sentence without a whole-code entry,
                // keep a few ranked hypotheses so the second-best
                // segmentation stays reachable.
                const bool whole_word =
                    !dict_.exact(variant, 1).empty();
                const std::size_t keep = whole_word ? 1 : hypotheses.size();
                for (std::size_t i = 0;
                     i < hypotheses.size() && i < keep; ++i) {
                    // A real positive-frequency word or prefix completion
                    // (tier 9e9 / 8e9) outranks a synthesized sentence, while
                    // sentences stay above zero-frequency supplements (7.3e9),
                    // the per-syllable fallback (7.4e9) and single characters.
                    add_sentence(hypotheses[i].text,
                                 7500000000LL -
                                     static_cast<std::int64_t>(i));
                }
            }
            for (const auto& variant : variants) {
                if (sentence.size() >= sentence_slots) break;
                add_sentence(compose_syllables(variant), 7400000000LL);
            }
            for (auto& c : sentence) {
                if (candidates_.size() >= kMaxCandidates) break;
                candidates_.push_back(std::move(c));
            }
        }
    }

    // 0b. An explicit syllable separator ("xi'an") must actually segment the
    //     spelling: plain concatenation would only look up "xian" and rank the
    //     one-character words 先/现 on top. Prefer a dictionary word with
    //     exactly one character per segment (西安, 我爱你, ...).
    if (config_.enable_sentence && !shuangpin_.valid() &&
        raw_input_.find('\'') != std::string::npos) {
        std::size_t segments = 1;
        for (char c : raw_input_) {
            if (c == '\'') ++segments;
        }
        // CJK text is 3 bytes per character in UTF-8; anything else (latin
        // words from the dictionary) is not a match for this heuristic.
        const std::size_t wanted = segments * 3;
        std::string segmented;
        if (wanted > 3) {
            for (const auto& hit : dict_.exact(input_, 64)) {
                if (hit.text.size() == wanted && hit.text[0] != '\0' &&
                    static_cast<unsigned char>(hit.text[0]) >= 0x80) {
                    segmented = hit.text;
                    break;
                }
            }
        }
        if (!segmented.empty() && candidates_.size() < kMaxCandidates) {
            Candidate c;
            c.text = std::move(segmented);
            c.comment = "句";
            c.consumed = input_.size();
            c.raw_consumed = raw_input_.size();
            c.kind = 0;
            // Above the greedy/syllable sentences of the same input.
            c.score = 10LL * 1000000000LL + 1;
            candidates_.push_back(std::move(c));
        }
    }

    // 1. Exact whole-word matches, then shuangpin/initials abbreviations and
    //    prefix completions for an unfinished spelling.
    for (const auto& variant : variants) {
        if (candidates_.size() < kMaxCandidates) {
            add_candidates(
                limit_zero_frequency_variants(dict_.exact(variant, 20), 2),
                1, input_.size(), raw_input_.size(), kMaxCandidates);
        }
        if (candidates_.size() < kMaxCandidates) {
            add_candidates(
                limit_zero_frequency_variants(
                    dict_.prefix(variant, kPrefixCandidates), 0),
                2, input_.size(), raw_input_.size(), kMaxCandidates);
        }
        // Abbreviation matches share the prefix-completion tier and are
        // arbitrated by frequency: "sh" still leads with 是 while "nh" lets
        // common initials (你好/女孩) outrank rare zero-frequency full-prefix
        // phrases.  The keys themselves are re-derived per character by
        // build_dictionary.py.
        if (config_.enable_initials && initials_.is_open() &&
            candidates_.size() < kMaxCandidates) {
            add_candidates(
                limit_zero_frequency_variants(
                    initials_.exact(variant, 12), 0),
                3, input_.size(), raw_input_.size(), kMaxCandidates);
        }
    }

    // 3b. Mixed pinyin mixes complete syllables with single-letter initials
    //     ("wsyige" -> 我是一个). Ordinary full pinyin and unfinished
    //     full-pinyin prefixes never reach here because is_pinyin_prefix()
    //     short-circuits them, and shuangpin keys are already expanded into
    //     full pinyin before lookup.
    if (config_.enable_mixed && !shuangpin_.valid() &&
        raw_input_.find('\'') == std::string::npos &&
        candidates_.size() < kMaxCandidates) {
        auto mixed = mixed_pinyin_candidates(input_, 16);
        if (!mixed.empty()) {
            add_candidates(
                limit_zero_frequency_variants(std::move(mixed), 0),
                2, input_.size(), raw_input_.size(), kMaxCandidates);
        }
    }

    // 3c. Compose sentences from abbreviations: pure initials (wmmtqgy ->
    //     我们明天去公园) and mixed full-syllable/initial spellings
    //     (womenmtqgy -> 我们明天去公园). Uses the same beam, frequency,
    //     bigram and final-particle scoring as full-pinyin sentence
    //     composition, but only for complete abbreviation-shaped input.
    if (config_.enable_sentence && !shuangpin_.valid() &&
        raw_input_.find('\'') == std::string::npos &&
        input_.size() >= 2 && input_.size() <= kMaxInput &&
        !pinyin_.is_pinyin_prefix(input_) &&
        candidates_.size() < kMaxCandidates) {
        const bool has_full = has_full_syllable_parse(pinyin_, input_);
        // Existing switch contract: a spelling that has a mixed/full-syllable
        // reading belongs to enable_mixed; pure initials belong to
        // enable_initials. The unified DP still generates both edge kinds
        // when enabled, so pure initials inside a mixed spelling can help.
        if ((!has_full && config_.enable_initials) ||
            (has_full && config_.enable_mixed)) {
            const BigramModel* bigram =
                (config_.enable_bigram && !bigram_.empty()) ? &bigram_
                                                           : nullptr;
            const auto hyps = compose_abbreviation_sentences(
                pinyin_, dict_, initials_, input_, config_.enable_initials,
                config_.enable_mixed, kSentenceHypotheses, bigram);
            for (std::size_t i = 0;
                 i < hyps.size() && candidates_.size() < kMaxCandidates; ++i) {
                if (hyps[i].text.empty()) continue;
                Candidate c;
                c.text = hyps[i].text;
                c.comment = "句";
                c.consumed = input_.size();
                c.raw_consumed = raw_input_.size();
                c.kind = 0;
                c.score = 7500000000LL - static_cast<std::int64_t>(i);
                candidates_.push_back(std::move(c));
            }
        }
    }

    // 4. Single characters for the first syllable (or first explicit segment,
    //    "xi'an"), so choosing one leaves the rest of the spelling in the
    //    preedit (partial selection).
    std::size_t first_len = 0;
    const std::size_t quote =
        shuangpin_.valid() ? std::string::npos : raw_input_.find('\'');
    if (quote != std::string::npos) {
        for (std::size_t i = 0; i < quote; ++i) {
            if (raw_input_[i] != '\'') ++first_len;
        }
    } else if (!pinyin_.empty()) {
        const auto parts = pinyin_.split(input_);
        if (!parts.empty()) first_len = parts.front().size();
    }
    if (first_len > 0 && first_len < input_.size() &&
        candidates_.size() < kMaxCandidates) {
        add_candidates(dict_.exact(input_.substr(0, first_len), 9), 4, first_len,
                       raw_prefix_length(first_len), kMaxCandidates);
    }

    // Rank first, then keep the best-scoring candidate per distinct text. The
    // other order would keep whatever spelling happened to be inserted first.
    std::stable_sort(candidates_.begin(), candidates_.end(),
                     [](const Candidate& a, const Candidate& b) {
                         return a.score > b.score;
                     });
    std::unordered_set<std::string> seen;
    std::vector<Candidate> unique;
    unique.reserve(candidates_.size());
    for (auto& c : candidates_) {
        if (!seen.insert(c.text).second) continue;
        unique.push_back(std::move(c));
    }
    candidates_ = std::move(unique);
}

std::string Engine::select_visible(std::size_t index) {
    return select_absolute(static_cast<std::size_t>(page_) * page_size() + index);
}

std::string Engine::select_absolute(std::size_t absolute) {
    if (absolute >= candidates_.size()) return {};
    Candidate chosen = candidates_[absolute];
    // Quick symbols and dates are not pinyin words; keep them out of the
    // learned dictionary so selecting today's date does not pollute user.tsv.
    if (chosen.kind != 5) user_freq_[chosen.text] += 1;
    const std::string full_input = input_;
    const bool full_consumed = chosen.consumed == input_.size();
    // Remember composed sentences (comment 句) and previously remembered
    // entries (记) for this complete pinyin code. Custom phrases (自) already
    // live in phrases.tsv, while quick tools and partial selections must not
    // enter the local memory cache.
    if (config_.enable_memory && full_consumed && chosen.kind == 0 &&
        (chosen.comment == "句" || chosen.comment == "记")) {
        record_memory(full_input, chosen.text);
    }

    std::string remaining;
    if (chosen.consumed > 0 && chosen.consumed < input_.size()) {
        remaining = input_.substr(chosen.consumed);
    }
    // Take the matching prefix off the raw keys as well. raw_consumed is set
    // when the candidate is built: shuangpin expands two keys into a whole
    // syllable, so the byte counts of input_ and raw_input_ differ and the
    // old "raw_input_.size() - remaining.size()" arithmetic could underflow
    // (std::string::substr then throws and takes the input method down).
    const std::size_t drop = std::min(chosen.raw_consumed, raw_input_.size());
    std::string raw_remaining =
        remaining.empty() ? std::string{} : raw_input_.substr(drop);
    // After "xi'an" -> 洗, the tail is "'an"; the separator only matters
    // between syllables, so drop it from the start of the new preedit.
    while (!raw_remaining.empty() && raw_remaining.front() == '\'') {
        raw_remaining.erase(0, 1);
    }
    reset_composition();
    if (!remaining.empty()) {
        input_ = remaining;
        raw_input_ = raw_remaining;
        // The candidate consumed the head of the spelling; leave the caret at
        // the end of the remaining keys, ready for the next letter.
        cursor_ = raw_input_.size();
        refresh_candidates();
    }
    // The window previews the template ("今天是{date}"); the committed text is
    // expanded once, at selection time, so a long-lived composition cannot
    // store a stale timestamp. Traditional output is applied after expansion
    // so context-sensitive mappings (for example 周日 -> 週日) stay correct.
    return output_text(expand_phrase(chosen.text));
}

std::string Engine::commit_raw() {
    const std::string text = raw_input_;
    reset_composition();
    return text;
}

std::string Engine::english_punctuation(char ch) {
    if (config_.full_shape && ch >= 0x21 && ch <= 0x7e) {
        return utf8_to_fullwidth(ch);
    }
    if (!config_.chinese_punctuation) return std::string(1, ch);
    switch (ch) {
        case ',': return "，";
        case '.': return "。";
        case '?': return "？";
        case '!': return "！";
        case ';': return "；";
        case ':': return "：";
        case '\\': return "、";
        case '`': return "·";
        case '^': return "……";
        case '_': return "——";
        case '$': return "￥";
        case '~': return "～";
        case '<': return "《";
        case '>': return "》";
        case '(': return "（";
        case ')': return "）";
        case '[': return "【";
        case ']': return "】";
        case '{': return "｛";
        case '}': return "｝";
        case '\'': {
            const bool open = single_quote_open_;
            single_quote_open_ = !single_quote_open_;
            return open ? "‘" : "’";
        }
        case '"': {
            const bool open = double_quote_open_;
            double_quote_open_ = !double_quote_open_;
            return open ? "“" : "”";
        }
        default: return std::string(1, ch);
    }
}

EngineResult Engine::process(const Key& key) {
    EngineResult result;
    result.display_changed = false;

    if (key.kind == KeyKind::kToggleEnglish) {
        english_ = !english_;
        // Never drop a live composition silently: switching mode with pending
        // pinyin commits the raw spelling, like Enter and punctuation do.
        if (!raw_input_.empty()) {
            result.commit = commit_raw();
        } else {
            reset_composition();
        }
        result.consumed = true;
        result.display_changed = true;
        return result;
    }
    // Qingwu-specific composition shortcuts. They only consume keys while a
    // pinyin composition is active (or has undo history); when idle, every
    // Ctrl shortcut is left untouched for the application, which keeps
    // Ctrl+C / Ctrl+V / Ctrl+X / Ctrl+A / Ctrl+S etc. fully functional.
    if (!english_ && key.ctrl && !key.alt && !key.super) {
        char shortcut = 0;
        if (key.kind == KeyKind::kChar) {
            shortcut = key.ch;
            if (shortcut >= 'A' && shortcut <= 'Z') {
                shortcut = static_cast<char>(shortcut - 'A' + 'a');
            }
        }
        if (key.kind == KeyKind::kChar && shortcut == 'z' && !key.shift) {
            if (undo_composition()) {
                result.consumed = true;
                result.display_changed = true;
                return result;
            }
        } else if (key.kind == KeyKind::kChar &&
                   ((shortcut == 'y' && !key.shift) ||
                    (shortcut == 'z' && key.shift))) {
            if (redo_composition()) {
                result.consumed = true;
                result.display_changed = true;
                return result;
            }
        } else if (key.kind == KeyKind::kChar && shortcut == ',' && !key.shift) {
            if (!raw_input_.empty()) {
                if (page_ > 0) {
                    --page_;
                    result.display_changed = true;
                }
                result.consumed = true;
                return result;
            }
        } else if (key.kind == KeyKind::kChar && shortcut == '.' && !key.shift) {
            if (!raw_input_.empty()) {
                if (page_ + 1 < page_count()) {
                    ++page_;
                    result.display_changed = true;
                }
                result.consumed = true;
                return result;
            }
        } else if (key.kind == KeyKind::kBackspace && !key.shift) {
            if (!raw_input_.empty()) {
                reset_composition();
                result.consumed = true;
                result.display_changed = true;
                return result;
            }
        }
    }
    if (key.ctrl || key.alt || key.super || key.kind == KeyKind::kUnknown) {
        return result;
    }
    if (english_) {
        // Fcitx's global fcitx-punc addon rewrites ',' -> '，' in its post
        // input filter whenever the front end returns IRV_TO_PROCESS. It does
        // not know about this IME's own English state, so switching the
        // keyboard layout cannot turn it off. Commit printable ASCII as text
        // instead: the non-zero front-end result makes fcitx skip all post
        // input filters, and the character arrives exactly as typed.
        switch (key.kind) {
            case KeyKind::kChar:
                if (key.ch >= 0x20 && key.ch <= 0x7e) {
                    result.commit.assign(1, key.ch);
                }
                break;
            case KeyKind::kDigit:
                result.commit.assign(1, key.ch);
                break;
            case KeyKind::kSpace:
                result.commit = " ";
                break;
            default:
                // Cursor-moving / editing keys in English mode invalidate
                // any auto-paired closing bracket position.
                pending_closers_.clear();
                break;
        }
        if (!result.commit.empty()) result.consumed = true;
        return result;
    }

    auto append_composition_char = [this](char ch) {
        if (raw_input_.size() >= kMaxInput) return false;
        if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
        remember_edit();
        raw_input_.insert(cursor_, 1, ch);
        ++cursor_;
        rebuild_input();
        refresh_candidates();
        return true;
    };

    switch (key.kind) {
        case KeyKind::kChar: {
            const char ch = key.ch;
            if (key.caps_lock &&
                ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'))) {
                // Caps Lock is the literal Latin mode. Commit the pending
                // spelling first, exactly like punctuation does, then the
                // letter. XKB already folded caps/shift into the symbol, but
                // recomputing the case from the modifiers also covers front
                // ends and test harnesses that pass the base symbol.
                const bool uppercase = key.caps_lock != key.shift;
                char out = ch;
                if (out >= 'a' && out <= 'z') {
                    if (uppercase) out = static_cast<char>(out - 'a' + 'A');
                } else if (!uppercase) {
                    out = static_cast<char>(out - 'A' + 'a');
                }
                std::string text(1, out);
                if (!raw_input_.empty()) text = commit_raw() + text;
                result.commit = std::move(text);
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            if (ch >= 'A' && ch <= 'Z') {
                if (raw_input_.size() < kMaxInput) {
                    if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
                    remember_edit();
                    raw_input_.insert(cursor_, 1,
                                      static_cast<char>(ch - 'A' + 'a'));
                    ++cursor_;
                    rebuild_input();
                    refresh_candidates();
                }
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            if (ch >= 'a' && ch <= 'z') {
                if (raw_input_.size() < kMaxInput) {
                    if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
                    remember_edit();
                    raw_input_.insert(cursor_, 1, ch);
                    ++cursor_;
                    rebuild_input();
                    refresh_candidates();
                }
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            if (quick_mode_active() && raw_input_.size() > 1) {
                const std::string code = raw_input_.substr(1);
                std::string tail;
                if (calc_code_tail(code, &tail)) {
                    if (ch == '=') {
                        const std::string value =
                            tail.empty() ? std::string{}
                                         : evaluate_calculator(tail);
                        if (!value.empty()) {
                            reset_composition();
                            result.commit = output_text(value);
                            result.display_changed = true;
                        }
                        result.consumed = true;
                        break;
                    }
                    if (is_calculator_expression_char(ch)) {
                        append_composition_char(ch);
                        result.consumed = true;
                        result.display_changed = true;
                        break;
                    }
                } else if (rmb_code_tail(code, &tail)) {
                    if (is_rmb_amount_char(ch)) {
                        append_composition_char(ch);
                        result.consumed = true;
                        result.display_changed = true;
                        break;
                    }
                } else if (unicode_code_tail(code, &tail)) {
                    if (ch == '+' || (ch >= '0' && ch <= '9')) {
                        append_composition_char(ch);
                        result.consumed = true;
                        result.display_changed = true;
                        break;
                    }
                }
            }
            if ((ch == '[' || ch == ']') && !raw_input_.empty() &&
                !quick_mode_active() && !candidates_.empty()) {
                // Take the first ("[") or last ("]") character of the first
                // visible multi-character candidate. Convert before splitting
                // so phrases such as 头发 -> 頭髮 keep their context.
                const std::size_t index =
                    static_cast<std::size_t>(page_) * page_size();
                if (index < candidates_.size()) {
                    const std::string shown =
                        output_text(candidates_[index].text);
                    std::string first;
                    std::string last;
                    if (utf8_first_last(shown, &first, &last)) {
                        std::string picked = ch == '[' ? std::move(first)
                                                        : std::move(last);
                        reset_composition();
                        result.commit = std::move(picked);
                        result.consumed = true;
                        result.display_changed = true;
                        break;
                    }
                }
            }
            if (ch == '\'' && !raw_input_.empty()) {
                // Syllable separator, common for "xi'an".
                if (raw_input_.size() < kMaxInput) {
                    if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
                    remember_edit();
                    raw_input_.insert(cursor_, 1, '\'');
                    ++cursor_;
                }
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            // Paired punctuation: insert the closing partner right away and
            // ask the front end to move the caret back between the two.
            // Pressing the matching closing key later moves right over the
            // partner that is already in the application instead of adding a
            // duplicate (works for nested brackets and quotes).
            const bool paired = config_.chinese_punctuation &&
                                config_.paired_punctuation;
            std::string pair_open;
            std::string pair_close;
            // A quote key can be both opener and closer; when the innermost
            // auto-paired closer matches, skip it first before opening a new
            // pair. (For "x" followed by " the raw spelling is flushed, then
            // the caret moves over the quote already after it.)
            if (paired && paired_closer(ch, &pair_close) &&
                !pending_closers_.empty() &&
                pending_closers_.back() == pair_close) {
                pending_closers_.pop_back();
                if (!raw_input_.empty()) result.commit = commit_raw();
                result.cursor_right = 1;
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            if (paired && paired_opener(ch, &pair_open, &pair_close)) {
                std::string text;
                if (!raw_input_.empty()) text = commit_raw();
                text += pair_open;
                text += pair_close;
                pending_closers_.push_back(pair_close);
                result.commit = std::move(text);
                result.consumed = true;
                result.display_changed = true;
                result.cursor_left = 1;
                break;
            }
            // Punctuation: commit the pending composition first, then the sign.
            std::string sign = english_punctuation(ch);
            if (!raw_input_.empty()) sign = commit_raw() + sign;
            result.commit = std::move(sign);
            result.consumed = true;
            result.display_changed = true;
            break;
        }
        case KeyKind::kDigit: {
            // Quick mode: after a bare "v", the first digit picks a symbol
            // category (v1..v5) instead of selecting a candidate.
            if (quick_mode_active() && raw_input_.size() == 1 &&
                key.ch >= '0' && key.ch <= '9') {
                remember_edit();
                raw_input_.push_back(key.ch);
                cursor_ = raw_input_.size();
                rebuild_input();
                refresh_candidates();
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            // Toolbox expressions keep digits in the composition instead of
            // treating them as candidate selection keys.
            if (quick_mode_active() && raw_input_.size() > 1) {
                const std::string code = raw_input_.substr(1);
                std::string tail;
                if (calc_code_tail(code, &tail) || rmb_code_tail(code, &tail) ||
                    unicode_code_tail(code, &tail)) {
                    append_composition_char(key.ch);
                    result.consumed = true;
                    result.display_changed = true;
                    break;
                }
            }
            if (!candidates_.empty()) {
                // Only candidates actually visible on this page can be
                // selected: a digit beyond a short final page (or "0" when
                // page_size < 10) is ignored instead of flushing the pending
                // spelling plus the digit as raw text.
                const int digit = key.ch == '0' ? 9 : key.ch - '1';
                const std::size_t base =
                    static_cast<std::size_t>(page_) * page_size();
                if (digit >= 0 && base <= candidates_.size()) {
                    const std::size_t slot = static_cast<std::size_t>(digit);
                    if (slot < page_size() &&
                        slot < candidates_.size() - base) {
                        const std::string text = select_visible(slot);
                        if (!text.empty()) {
                            result.commit = text;
                            result.consumed = true;
                            result.display_changed = true;
                            break;
                        }
                    }
                }
                // Out-of-range selection digit: consume it and keep the
                // composition and candidates on screen.
                result.consumed = true;
                break;
            }
            // No candidates: digits go straight to the application.
            const bool had_input = !raw_input_.empty();
            result.commit = commit_raw() + key.ch;  // commit_raw() clears first
            result.consumed = had_input;
            result.display_changed = had_input;
            break;
        }
        case KeyKind::kBackspace: {
            if (!raw_input_.empty()) {
                if (cursor_ > 0) {
                    if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
                    remember_edit();
                    raw_input_.erase(cursor_ - 1, 1);
                    --cursor_;
                    rebuild_input();
                    refresh_candidates();
                    if (raw_input_.empty()) clear_edit_history();
                }
                result.consumed = true;
                result.display_changed = true;
            } else {
                // Backspace edits application text, so an auto-paired closer
                // no longer sits right after the caret.
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kDelete: {
            if (raw_input_.empty()) pending_closers_.clear();
            if (cursor_ < raw_input_.size()) {
                remember_edit();
                raw_input_.erase(cursor_, 1);
                rebuild_input();
                refresh_candidates();
                if (raw_input_.empty()) clear_edit_history();
                result.display_changed = true;
            }
            if (!raw_input_.empty()) result.consumed = true;
            break;
        }
        case KeyKind::kLeft: {
            if (!raw_input_.empty()) {
                if (cursor_ > 0) {
                    --cursor_;
                    result.display_changed = true;
                }
                result.consumed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kRight: {
            if (!raw_input_.empty()) {
                if (cursor_ < raw_input_.size()) {
                    ++cursor_;
                    result.display_changed = true;
                }
                result.consumed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kHome: {
            if (!raw_input_.empty()) {
                if (cursor_ != 0) {
                    cursor_ = 0;
                    result.display_changed = true;
                }
                result.consumed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kEnd: {
            if (!raw_input_.empty()) {
                if (cursor_ != raw_input_.size()) {
                    cursor_ = raw_input_.size();
                    result.display_changed = true;
                }
                result.consumed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kEscape: {
            if (!raw_input_.empty()) {
                reset_composition();
                result.consumed = true;
                result.display_changed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kReturn: {
            if (!raw_input_.empty()) {
                result.commit = commit_raw();
                result.consumed = true;
                result.display_changed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kSpace: {
            if (!candidates_.empty()) {
                result.commit = select_visible(0);
            } else if (!raw_input_.empty()) {
                result.commit = commit_raw();
            } else {
                result.commit = config_.full_shape ? utf8_to_fullwidth(' ') : " ";
            }
            result.consumed = true;
            result.display_changed = true;
            break;
        }
        case KeyKind::kPageUp: {
            if (page_ > 0) {
                --page_;
                result.consumed = true;
                result.display_changed = true;
            } else if (!raw_input_.empty()) {
                result.consumed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        case KeyKind::kPageDown: {
            if (page_ + 1 < page_count()) {
                ++page_;
                result.consumed = true;
                result.display_changed = true;
            } else if (!raw_input_.empty()) {
                result.consumed = true;
            } else {
                pending_closers_.clear();
            }
            break;
        }
        default:
            break;
    }
    return result;
}

}  // namespace qingwu
