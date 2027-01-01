// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "engine.h"

#include "toolbox.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string_view>
#include <sys/stat.h>
#include <unordered_set>

namespace qingwu {
namespace {

void append_view(std::string& target, std::string_view value) {
    if (!value.empty()) target.append(value.data(), value.size());
}

// Small allocation-free set of non-empty borrowed strings. Candidate and
// sentence lists are capped at 120 entries, so a fixed 256-slot open table on
// the stack replaces per-refresh std::unordered_set node/bucket allocations.
// Slots store 1-based indices into the owning vector instead of 16-byte
// string_views: clearing the table touches 256 bytes instead of 4 KiB.
struct FlatTextViewSet {
    static constexpr std::size_t kSlots = 256;
    std::array<std::uint8_t, kSlots> slots{};
    const std::vector<Candidate>* values = nullptr;

    explicit FlatTextViewSet(const std::vector<Candidate>& list)
        : values(&list) {}

    bool insert(std::string_view value, std::size_t index) {
        if (value.empty() || index >= 254) return false;
        std::size_t slot =
            static_cast<std::size_t>(BigramModel::hash_word(value)) &
            (kSlots - 1);
        for (;;) {
            const std::uint8_t stored = slots[slot];
            if (stored == 0) {
                slots[slot] = static_cast<std::uint8_t>(index + 1);
                return true;
            }
            if ((*values)[stored - 1].text == value) return false;
            slot = (slot + 1) & (kSlots - 1);
        }
    }
};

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
bool count_han_codepoints_slow(std::string_view text, std::size_t* count) {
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

__attribute__((always_inline)) inline bool count_han_codepoints(
    std::string_view text, std::size_t* count) {
    // Almost every dictionary word is a run of BMP Han characters (3 bytes
    // each). Validate that shape in a tight block loop and fall back to the
    // fully general UTF-8 decoder only for anything else.
    const std::size_t size = text.size();
    if (size != 0 && size % 3 == 0) {
        const unsigned char* bytes =
            reinterpret_cast<const unsigned char*>(text.data());
        const std::size_t characters = size / 3;
        bool all_han = true;
        for (std::size_t i = 0; i < characters; ++i) {
            const unsigned char b0 = bytes[i * 3];
            const unsigned char b1 = bytes[i * 3 + 1];
            const unsigned char b2 = bytes[i * 3 + 2];
            if ((b0 & 0xf0) != 0xe0 || (b1 & 0xc0) != 0x80 ||
                (b2 & 0xc0) != 0x80) {
                all_han = false;
                break;
            }
            const std::uint32_t cp =
                (static_cast<std::uint32_t>(b0 & 0x0f) << 12) |
                (static_cast<std::uint32_t>(b1 & 0x3f) << 6) |
                static_cast<std::uint32_t>(b2 & 0x3f);
            if (!is_cjk_codepoint(cp)) {
                all_han = false;
                break;
            }
        }
        if (all_han) {
            if (count) *count = characters;
            return characters > 0;
        }
    }
    return count_han_codepoints_slow(text, count);
}

bool is_multi_han_word(std::string_view text) {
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

std::size_t limit_zero_frequency_rows(DictRowView* rows, std::size_t count,
                                        std::size_t max_zero_multi) {
    bool has_positive = false;
    for (std::size_t i = 0; i < count; ++i) {
        if (rows[i].freq > 0) {
            has_positive = true;
            break;
        }
    }
    if (!has_positive) return count;
    std::size_t write = 0;
    std::size_t zero_multi = 0;
    for (std::size_t read = 0; read < count; ++read) {
        const DictRowView& row = rows[read];
        if (row.freq <= 0 && is_multi_han_word(row.text)) {
            if (zero_multi >= max_zero_multi) continue;
            ++zero_multi;
        }
        rows[write++] = row;
    }
    return write;
}

// std::log10(1 + freq) is evaluated for every candidate edge. Dictionary
// frequencies are overwhelmingly small integers, so keep exact libm results
// in a compact table instead of calling libm on every edge (the values are
// computed once with the same std::log10 call, preserving bit-for-bit scores).
double log_freq_score(std::int32_t freq) {
    constexpr std::int32_t kMaxTableFreq = 1024;
    static const std::array<double, kMaxTableFreq + 1> table = [] {
        std::array<double, kMaxTableFreq + 1> values{};
        for (std::int32_t i = 0; i <= kMaxTableFreq; ++i) {
            values[static_cast<std::size_t>(i)] =
                std::log10(1.0 + static_cast<double>(i));
        }
        return values;
    }();
    if (freq <= 0) return table[0];
    if (freq <= kMaxTableFreq) {
        return table[static_cast<std::size_t>(freq)];
    }
    // Common multi-character words have frequencies well above the table;
    // a tiny per-thread direct-mapped cache keeps their exact libm values.
    struct LogCache {
        std::array<std::uint32_t, 512> keys{};
        std::array<double, 512> values{};
    };
    thread_local LogCache cache;
    const std::uint32_t key = static_cast<std::uint32_t>(freq);
    const std::size_t slot =
        (key * 2654435761u) >> 23;
    if (cache.keys[slot] == key) return cache.values[slot];
    const double value = std::log10(1.0 + static_cast<double>(freq));
    cache.keys[slot] = key;
    cache.values[slot] = value;
    return value;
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

// Compact immutable-after-write sentence text buffer. It matches the 32-byte
// footprint of std::string but keeps up to 24 bytes inline (most sentence
// hypotheses are 2-8 Han characters) and lets composition concatenate two
// pieces with plain inlined memcpy instead of std::string's out-of-line
// replace/append helpers. Longer texts fall back to a reusable heap buffer.
class SentenceText {
public:
    static constexpr std::size_t kInlineCapacity = 24;
    static constexpr std::size_t kStorageSize = 32;
    static_assert(sizeof(std::string) <= kStorageSize,
                  "SentenceText must not grow SentenceHypothesis");

    SentenceText() noexcept : size_(0), cap_(0) {}
    ~SentenceText() {
        if (cap_ != 0) delete[] heap_data();
    }
    SentenceText(const SentenceText& other) : size_(0), cap_(0) {
        assign(other.view());
    }
    SentenceText(SentenceText&& other) noexcept : size_(0), cap_(0) {
        move_from(other);
    }
    SentenceText& operator=(const SentenceText& other) {
        if (this != &other) assign(other.view());
        return *this;
    }
    SentenceText& operator=(SentenceText&& other) noexcept {
        if (this != &other) {
            if (cap_ != 0) delete[] heap_data();
            size_ = 0;
            cap_ = 0;
            move_from(other);
        }
        return *this;
    }

    bool empty() const noexcept { return size_ == 0; }
    std::size_t size() const noexcept { return size_; }
    const char* data() const noexcept {
        return cap_ != 0 ? const_heap_data() : inline_;
    }
    std::string_view view() const noexcept {
        return std::string_view(data(), size_);
    }

    void clear() noexcept { size_ = 0; }

    void assign(std::string_view value) {
        const std::size_t len = value.size();
        char* dst = prepare(len);
        if (len != 0) std::memcpy(dst, value.data(), len);
        size_ = static_cast<std::uint32_t>(len);
    }

    void assign_concat(const SentenceText& base, std::string_view suffix) {
        const std::size_t base_len = base.size_;
        const std::size_t suffix_len = suffix.size();
        const std::size_t total = base_len + suffix_len;
        char* dst = prepare(total);
        if (base_len != 0) std::memcpy(dst, base.data(), base_len);
        if (suffix_len != 0) {
            std::memcpy(dst + base_len, suffix.data(), suffix_len);
        }
        size_ = static_cast<std::uint32_t>(total);
    }

private:
    char* prepare(std::size_t total) {
        if (total <= kInlineCapacity && cap_ == 0) return inline_;
        if (cap_ == 0 || cap_ < total) {
            std::size_t grown = cap_ == 0
                                    ? std::max<std::size_t>(total, 32)
                                    : cap_ + cap_ / 2;
            if (grown < total) grown = total;
            char* fresh = new char[grown];
            if (cap_ != 0) delete[] heap_data();
            store_heap(fresh);
            cap_ = static_cast<std::uint32_t>(grown);
        }
        return cap_ != 0 ? heap_data() : inline_;
    }
    void move_from(SentenceText& other) noexcept {
        size_ = other.size_;
        if (other.cap_ != 0) {
            store_heap(other.heap_data());
            cap_ = other.cap_;
        } else if (size_ != 0) {
            std::memcpy(inline_, other.inline_, size_);
        }
        other.size_ = 0;
        other.cap_ = 0;
    }
    char* heap_data() noexcept {
        char* value;
        std::memcpy(&value, inline_, sizeof(value));
        return value;
    }
    const char* const_heap_data() const noexcept {
        char* value;
        std::memcpy(&value, inline_, sizeof(value));
        return value;
    }
    void store_heap(char* value) noexcept {
        std::memcpy(inline_, &value, sizeof(value));
    }

    // When cap_ == 0 the bytes live in inline_; otherwise the pointer to the
    // heap buffer is stored in the first bytes of inline_ (POD, no aliasing).
    char inline_[kInlineCapacity];
    std::uint32_t size_ = 0;
    std::uint32_t cap_ = 0;
};
static_assert(sizeof(SentenceText) == SentenceText::kStorageSize,
              "SentenceText layout changed");

struct SentenceHypothesis {
    double score = 0.0;
    // Poly hash of `text` (append-composable) used only as a fast rejection
    // filter in the beam duplicate scan; exact text comparison still follows.
    std::uint64_t text_sig = 0;
    SentenceText text;
    // Borrowed from the mmap'ed dictionary string blob (or empty), which
    // outlives the sentence composition scratch state.
    std::string_view last_word;
    std::uint64_t last_word_hash = 0;
    // For hypotheses whose final word is a short numeral+measure phrase,
    // remember the last content word before it so a bigram pair can bridge
    // e.g. 喝 + 一杯 + 咖啡.
    std::string_view context_word;
    std::uint64_t context_word_hash = 0;
    bool has_multi_char_word = false;
    // True once a tokenization used at least one complete multi-letter
    // syllable (not just single-letter initials); mixed lookup uses this to
    // stay out of pure-initials input.
    bool has_full_syllable = false;
};

constexpr std::uint64_t kTextSigBase = 1099511628211ULL;
std::uint64_t text_sig_bytes(std::string_view text) {
    std::uint64_t hash = 0;
    const unsigned char* data =
        reinterpret_cast<const unsigned char*>(text.data());
    for (std::size_t i = 0; i < text.size(); ++i) {
        hash = hash * kTextSigBase + data[i];
    }
    return hash;
}
const std::array<std::uint64_t, 256>& text_sig_powers() {
    static const std::array<std::uint64_t, 256> powers = [] {
        std::array<std::uint64_t, 256> values{};
        values[0] = 1;
        for (std::size_t i = 1; i < values.size(); ++i) {
            values[i] = values[i - 1] * kTextSigBase;
        }
        return values;
    }();
    return powers;
}

// Short numeral + measure phrases are grammatical scaffolding rather than
// content words. Keep the list to complete multi-character tokens so a
// split like "这/个/是" cannot bridge "这 是" across 个, and a bare "年" cannot
// bridge "没 有" across it. The bridge lets a content-word bigram such as
// 喝 -> 咖啡 still fire across 一杯 in "喝一杯咖啡", whether the DP keeps
// 一杯 as its own token or attaches it to the preceding word (喝一杯).
// Sorted by UTF-8 bytes so is_bigram_bridge_word() can binary-search it.
constexpr std::string_view kBigramBridgeWords[] = {
    "一下", "一个", "一些", "一件", "一份", "一位",
    "一半", "一句", "一只", "一台", "一场", "一声",
    "一座", "一张", "一本", "一条", "一杯", "一次",
    "一段", "一点", "一瓶", "一盘", "一碗", "一种",
    "一篇", "一趟", "一辆", "一遍", "一间", "一页",
    "三个", "两个", "两杯", "几个", "几个小时", "几分钟",
    "半个",
};

struct BridgeMatch {
    bool word = false;
    std::string_view head;
};

// Bridge tokens are 2-4 Han characters. The last character of every bridge
// word belongs to a small set (mostly measure words), so a 256-bit hash mask
// lets the common non-bridge multi-character word skip the suffix checks and
// the binary search after decoding only its final UTF-8 character.
inline bool might_have_bridge_tail(std::string_view text) {
    const std::size_t n = text.size();
    if (n < 6) return false;
    const unsigned char b0 = static_cast<unsigned char>(text[n - 3]);
    const unsigned char b1 = static_cast<unsigned char>(text[n - 2]);
    const unsigned char b2 = static_cast<unsigned char>(text[n - 1]);
    if ((b0 & 0xf0) != 0xe0 || (b1 & 0xc0) != 0x80 ||
        (b2 & 0xc0) != 0x80) {
        return false;
    }
    const std::uint32_t cp =
        (static_cast<std::uint32_t>(b0 & 0x0f) << 12) |
        (static_cast<std::uint32_t>(b1 & 0x3f) << 6) |
        static_cast<std::uint32_t>(b2 & 0x3f);
    if (cp < 0x4e00 || cp > 0x9fff) return false;
    const std::uint32_t offset = cp - 0x4e00;
    const std::uint32_t bit =
        ((offset * 2654435761u) & 0xffffffffu) >> 24;
    static constexpr std::uint64_t kTailMask[4] = {
        0x0000824000000238ULL, 0x4040920031000020ULL,
        0x2010200030000000ULL, 0x20085000025800ULL,
    };
    return (kTailMask[bit >> 6] >> (bit & 63)) & 1ULL;
}

// Classify a dictionary token for the bigram bridge rules in one pass:
// `word` is the measure-phrase token itself, `head` strips a trailing measure
// phrase from a longer token so its head can still bridge a following pair.
BridgeMatch classify_bigram_bridge_slow(std::string_view text) {
    BridgeMatch match;
    const std::size_t n = text.size();
    if (n <= 12 && n % 3 == 0) {
        match.word = std::binary_search(std::begin(kBigramBridgeWords),
                                        std::end(kBigramBridgeWords), text);
    }
    if (n > 6) {
        for (std::string_view measure : kBigramBridgeWords) {
            if (n > measure.size() &&
                text.compare(n - measure.size(), measure.size(), measure) ==
                    0) {
                match.head = text.substr(0, n - measure.size());
                break;
            }
        }
    }
    return match;
}

__attribute__((always_inline)) inline BridgeMatch classify_bigram_bridge(
    std::string_view text) {
    BridgeMatch match;
    if (!might_have_bridge_tail(text)) return match;
    return classify_bigram_bridge_slow(text);
}

bool is_sentence_final_particle(std::string_view text) {
    if (text.size() != 3) return false;
    static constexpr std::string_view kParticles[] = {
        "吧", "吗", "呢", "啊", "呀", "啦", "嘛", "哦",
        "哈", "嗯", "哪", "呐", "哇", "咯", "喽", "呗",
    };
    for (std::string_view particle : kParticles) {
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

template <std::size_t Width>
struct SentenceBeam {
    // Storage slots stay put; `order` holds the sorted slot indices and the
    // `rank_*` arrays mirror each hypothesis' key in sorted order. Duplicate,
    // cutoff and insertion-position scans therefore walk compact contiguous
    // arrays instead of dereferencing 100-byte hypothesis slots, while the
    // arrays themselves stay in sync with every insert/upgrade.
    std::array<SentenceHypothesis, Width> items;
    std::array<std::uint8_t, Width> order{};
    std::array<double, Width> rank_score{};
    std::array<std::uint64_t, Width> rank_sig{};
    std::size_t count = 0;
};

// Insert into a fixed-capacity beam sorted by descending score (ties keep
// insertion order), replacing a lower-scoring duplicate hypothesis. Fixed
// arrays avoid the per-position vector reallocations that dominated fuzzy
// sentence composition on ARM.
template <std::size_t Width>
void beam_insert(SentenceBeam<Width>& beam, SentenceHypothesis&& candidate) {
    for (std::size_t i = 0; i < beam.count; ++i) {
        if (beam.rank_sig[i] != candidate.text_sig) {
            continue;
        }
        const std::uint8_t slot = beam.order[i];
        SentenceHypothesis& existing = beam.items[slot];
        if (existing.text.view() == candidate.text.view() &&
            existing.last_word == candidate.last_word &&
            existing.context_word == candidate.context_word) {
            if (candidate.score <= existing.score) return;
            existing = std::move(candidate);
            const double score = existing.score;
            std::size_t pos = 0;
            while (pos < i && beam.rank_score[pos] >= score) {
                ++pos;
            }
            for (std::size_t k = i; k > pos; --k) {
                beam.order[k] = beam.order[k - 1];
                beam.rank_score[k] = beam.rank_score[k - 1];
                beam.rank_sig[k] = beam.rank_sig[k - 1];
            }
            beam.order[pos] = slot;
            beam.rank_score[pos] = score;
            beam.rank_sig[pos] = existing.text_sig;
            return;
        }
    }
    std::size_t pos = 0;
    while (pos < beam.count && beam.rank_score[pos] >= candidate.score) {
        ++pos;
    }
    if (pos >= Width) return;
    const std::size_t slot =
        beam.count < Width ? beam.count : beam.order[Width - 1];
    if (beam.count < Width) ++beam.count;
    for (std::size_t k = beam.count - 1; k > pos; --k) {
        beam.order[k] = beam.order[k - 1];
        beam.rank_score[k] = beam.rank_score[k - 1];
        beam.rank_sig[k] = beam.rank_sig[k - 1];
    }
    beam.order[pos] = static_cast<std::uint8_t>(slot);
    beam.rank_score[pos] = candidate.score;
    beam.rank_sig[pos] = candidate.text_sig;
    beam.items[slot] = std::move(candidate);
}

std::size_t compose_sentences(
    const PinyinTable& pinyin, const Dictionary& dict, std::string_view input,
    std::size_t limit, std::vector<SentenceHypothesis>& result,
    const int* explicit_dist = nullptr, std::size_t explicit_dist_size = 0,
    const BigramModel* bigram = nullptr,
    bool rescue_lower_homophones = true) {
    if (input.empty() || limit == 0) return 0;
    const std::size_t n = input.size();
    constexpr std::size_t kStackDist = 128;
    int stack_dist[kStackDist + 1];
    std::vector<int> heap_dist;
    const int* dist_data = nullptr;
    std::size_t dist_size = 0;
    if (explicit_dist) {
        dist_data = explicit_dist;
        dist_size = explicit_dist_size;
    } else if (n <= kStackDist) {
        if (!pinyin.min_syllable_counts_into(input, stack_dist, n + 1)) {
            return 0;
        }
        dist_data = stack_dist;
        dist_size = n + 1;
    } else {
        heap_dist = pinyin.min_syllable_counts(input);
        dist_data = heap_dist.data();
        dist_size = heap_dist.size();
    }
    if (dist_size != n + 1 || dist_data[n] < 3) return 0;

    constexpr std::size_t kScratchStates = 65;
    thread_local std::array<SentenceBeam<kSentenceBeamWidth>, kScratchStates>
        scratch_states;
    std::vector<SentenceBeam<kSentenceBeamWidth>> heap_states;
    SentenceBeam<kSentenceBeamWidth>* states = scratch_states.data();
    if (n + 1 > kScratchStates) {
        heap_states.resize(n + 1);
        states = heap_states.data();
    } else {
        for (std::size_t i = 0; i <= n; ++i) states[i].count = 0;
    }
    states[0].items[0] = SentenceHypothesis{};
    states[0].order[0] = 0;
    states[0].rank_score[0] = 0.0;
    states[0].rank_sig[0] = 0;
    states[0].count = 1;
    std::array<DictCandidateView, kSentenceExactScan> hit_buffer;
    const std::array<std::uint64_t, 256>& sig_powers = text_sig_powers();
    for (std::size_t i = 0; i < n; ++i) {
        if (dist_data[i] < 0 || states[i].count == 0) continue;
        // Previous words active at this boundary. Built lazily, once per
        // position, and only if a single-character span has more than the
        // plain unigram options: the bigram model can then rescue a
        // lower-frequency homophone (皆 after 所愿) that fell outside them.
        bool context_words_ready = false;
        bool context_has_single_char = false;
        std::array<std::string_view, kSentenceBeamWidth * 2> context_words;
        std::size_t context_words_count = 0;
        // Snapshot the fixed state-i beam once per position: every span and
        // hit below iterates the same bases, so avoiding the order[] indirect
        // load and repeated Bloom prechecks saves work in the hot loop.
        struct BaseRef {
            const SentenceHypothesis* item;
            std::string_view last_word;
            std::string_view context_word;
            std::uint64_t last_word_hash;
            std::uint64_t context_word_hash;
            double score;
            bool sends_last;
            bool sends_context;
        };
        std::array<BaseRef, kSentenceBeamWidth> base_refs;
        const std::size_t base_count = states[i].count;
        // 0 = no base may emit a bigram, otherwise one past the last sender's
        // beam index. Bases are ordered by descending score, so when a hit
        // falls below a full target beam's cutoff, all later non-sending bases
        // are guaranteed to fail too and the inner loop can stop early.
        std::size_t last_sender_index = 0;
        for (std::size_t b = 0; b < base_count; ++b) {
            const SentenceHypothesis& item =
                states[i].items[states[i].order[b]];
            BaseRef& ref = base_refs[b];
            ref.item = &item;
            ref.score = item.score;
            ref.last_word = item.last_word;
            ref.last_word_hash = item.last_word_hash;
            ref.context_word = item.context_word;
            ref.context_word_hash = item.context_word_hash;
            // Per-base Bloom precheck: most words in the beam are not bigram
            // table sources, so this skips per-hit transition scoring.
            ref.sends_last =
                bigram && !item.last_word.empty() &&
                bigram->may_transition_from(item.last_word_hash);
            ref.sends_context =
                bigram && !item.last_word.empty() &&
                !item.context_word.empty() &&
                bigram->may_transition_from(item.context_word_hash);
            if (ref.sends_last || ref.sends_context) {
                last_sender_index = b + 1;
            }
        }
        auto ensure_context_words = [&]() {
            if (context_words_ready) return;
            context_words_ready = true;
            for (std::size_t b = 0; b < base_count; ++b) {
                const BaseRef& base = base_refs[b];
                const std::string_view words[2] = {base.last_word,
                                                   base.context_word};
                for (const std::string_view view : words) {
                    if (view.empty()) continue;
                    bool seen = false;
                    for (std::size_t w = 0; w < context_words_count; ++w) {
                        if (context_words[w] == view) {
                            seen = true;
                            break;
                        }
                    }
                    if (!seen &&
                        context_words_count < context_words.size()) {
                        context_words[context_words_count++] = view;
                    }
                }
            }
            context_has_single_char =
                bigram->has_single_char_transition_views(
                    context_words.data(), context_words_count);
        };
        for (std::size_t j = i + 1; j <= n; ++j) {
            if (dist_data[j] < 0) continue;
            const int syllables = dist_data[j] - dist_data[i];
            if (syllables <= 0) continue;
            const std::string_view code = input.substr(i, j - i);
            // Most spans use at most kSentenceWordOptions rows, while a
            // single-syllable spelling can have dozens of homophones (and
            // some spans return 60+ rows). Load a small first page and only
            // rescan the full page when the loop actually needs more, so the
            // common path does not copy rows it will never inspect.
            constexpr std::size_t kInitialExactPage = 5;
            std::size_t hit_count = dict.exact_views(
                code, kInitialExactPage, hit_buffer.data(),
                hit_buffer.size());
            const bool whole_code = i == 0 && j == n;
            std::size_t taken = 0;
            std::size_t zero_taken = 0;
            std::size_t h = 0;
            bool exact_page_complete =
                kInitialExactPage >= kSentenceExactScan ||
                hit_count < kInitialExactPage;
            while (true) {
            for (; h < hit_count; ++h) {
                const DictCandidateView& hit = hit_buffer[h];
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
                if (hit.text.size() <
                        static_cast<std::size_t>(syllables) * 3 ||
                    hit.text.size() >
                        static_cast<std::size_t>(syllables) * 4) {
                    continue;
                }
                std::size_t characters = 0;
                if (!count_han_codepoints(hit.text, &characters) ||
                    characters != static_cast<std::size_t>(syllables)) {
                    continue;
                }
                std::uint64_t hit_hash = 0;
                bool hit_hash_ready = !bigram;
                bool hit_may_receive = false;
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
                    if (!hit_hash_ready) {
                        hit_hash = BigramModel::hash_word(hit.text);
                        hit_hash_ready = true;
                        hit_may_receive =
                            bigram->may_transition_to(hit_hash);
                    }
                    if (!bigram->has_transition_from_any_views(
                            context_words.data(), context_words_count,
                            hit.text, hit_hash)) {
                        continue;
                    }
                }
                double edge =
                    log_freq_score(hit.freq) +
                    kSentenceLengthBonus *
                        static_cast<double>(syllables - 1);
                if (whole_code) edge += kSentenceWholeCodeBonus;
                if (j == n && i > 0 && syllables == 1 &&
                    is_sentence_final_particle(hit.text)) {
                    edge += kSentenceFinalParticleBonus;
                }
                SentenceBeam<kSentenceBeamWidth>& list = states[j];
                // Hits within one code arrive by descending frequency, so
                // their edge only falls (a zero-frequency tail is equal) apart
                // from the sentence-final particle bonus, which can add at
                // most kSentenceFinalParticleBonus to a later homophone.
                const double later_edge_bound =
                    edge + ((j == n && i > 0 && syllables == 1)
                                ? kSentenceFinalParticleBonus
                                : 0.0);
                if (last_sender_index == 0 &&
                    list.count >= kSentenceBeamWidth &&
                    base_refs[0].score + later_edge_bound <=
                        list.rank_score[kSentenceBeamWidth - 1]) {
                    break;
                }
                std::uint64_t hit_sig = 0;
                std::uint64_t hit_sig_power = 0;
                BridgeMatch bridge_match;
                bool hit_meta_ready = false;
                for (std::size_t b = 0; b < base_count; ++b) {
                    const BaseRef& base_ref = base_refs[b];
                    const SentenceHypothesis& base = *base_ref.item;
                    double transition = 0.0;
                    if (base_ref.sends_last || base_ref.sends_context) {
                        if (!hit_hash_ready) {
                            hit_hash = BigramModel::hash_word(hit.text);
                            hit_hash_ready = true;
                            hit_may_receive =
                                bigram->may_transition_to(hit_hash);
                        }
                        if (hit_may_receive) {
                            // Both source and target one-bit Bloom tests have
                            // already passed for these hashes.
                            double weight = 0.0;
                            if (base_ref.sends_last) {
                                weight =
                                    bigram->score_hashed_prechecked(
                                        base_ref.last_word,
                                        base_ref.last_word_hash, hit.text,
                                        hit_hash);
                            }
                            // Only bridge states store a previous content word;
                            // use the stronger of the adjacent and bridged pairs.
                            if (base_ref.sends_context) {
                                const double bridged =
                                    bigram->score_hashed_prechecked(
                                        base_ref.context_word,
                                        base_ref.context_word_hash, hit.text,
                                        hit_hash);
                                if (bridged > weight) weight = bridged;
                            }
                            if (weight > 0.0) {
                                transition = kBigramWeight * weight;
                            }
                        }
                    }
                    const double score =
                        base_ref.score + edge + transition;
                    // Keep the beam sorted by descending score, with ties in
                    // insertion order. A hypothesis that cannot enter it does
                    // not need its text concatenated at all.
                    if (list.count >= kSentenceBeamWidth &&
                        score <= list.rank_score[kSentenceBeamWidth - 1]) {
                        if ((hit_hash_ready && !hit_may_receive) ||
                            last_sender_index == 0 ||
                            b + 1 >= last_sender_index) {
                            break;
                        }
                        continue;
                    }
                    if (!hit_meta_ready) {
                        hit_meta_ready = true;
                        hit_sig = text_sig_bytes(hit.text);
                        hit_sig_power = sig_powers[hit.text.size()];
                        bridge_match = classify_bigram_bridge(hit.text);
                    }
                    const bool bridge = bridge_match.word;
                    const std::string_view bridge_head = bridge_match.head;
                    std::string_view new_context;
                    std::uint64_t new_context_hash = 0;
                    if (bridge && !base_ref.last_word.empty()) {
                        if (base_ref.context_word.empty()) {
                            new_context = base_ref.last_word;
                            new_context_hash = base_ref.last_word_hash;
                        } else {
                            new_context = base_ref.context_word;
                            new_context_hash = base_ref.context_word_hash;
                        }
                    } else if (!bridge_head.empty()) {
                        new_context = bridge_head;
                        new_context_hash =
                            bigram ? BigramModel::hash_word(bridge_head) : 0;
                    }
                    const bool new_multi_char =
                        base.has_multi_char_word || characters > 1;
                    const std::size_t concatenated_size =
                        base.text.size() + hit.text.size();
                    const std::uint64_t new_sig =
                        base.text_sig * hit_sig_power + hit_sig;
                    // Find the insertion position as the number of leading
                    // entries with score >= the candidate (the beam is sorted
                    // descending and ties keep insertion order), and gather
                    // matching signatures without branching inside the loop.
                    // Only the rare signature match needs to touch hypothesis
                    // text and the order[] slots.
                    std::size_t insert_pos = 0;
                    std::uint32_t sig_matches = 0;
                    for (std::size_t k = 0; k < list.count; ++k) {
                        insert_pos +=
                            (list.rank_score[k] >= score) ? 1u : 0u;
                        sig_matches |=
                            (list.rank_sig[k] == new_sig)
                                ? (static_cast<std::uint32_t>(1) << k)
                                : 0u;
                    }
                    std::size_t duplicate_index = list.count;
                    while (sig_matches != 0) {
                        const std::size_t k =
                            static_cast<std::size_t>(
                                __builtin_ctz(sig_matches));
                        sig_matches &= sig_matches - 1;
                        const SentenceHypothesis& existing =
                            list.items[list.order[k]];
                        if (existing.text.size() == concatenated_size &&
                            existing.last_word == hit.text &&
                            existing.context_word == new_context &&
                            (base.text.empty() ||
                             std::memcmp(existing.text.data(),
                                         base.text.data(),
                                         base.text.size()) == 0) &&
                            (hit.text.empty() ||
                             std::memcmp(existing.text.data() +
                                             base.text.size(),
                                         hit.text.data(),
                                         hit.text.size()) == 0)) {
                            duplicate_index = k;
                            break;
                        }
                    }
                    if (duplicate_index < list.count) {
                        const std::uint8_t slot = list.order[duplicate_index];
                        SentenceHypothesis& existing = list.items[slot];
                        if (score <= existing.score) continue;
                        // Same text/key with a better score: raise it in
                        // place and bubble its slot index earlier.
                        existing.score = score;
                        existing.has_multi_char_word = new_multi_char;
                        existing.has_full_syllable = false;
                        std::size_t pos = 0;
                        while (pos < duplicate_index &&
                               list.rank_score[pos] >= score) {
                            ++pos;
                        }
                        for (std::size_t k = duplicate_index; k > pos; --k) {
                            list.order[k] = list.order[k - 1];
                            list.rank_score[k] = list.rank_score[k - 1];
                            list.rank_sig[k] = list.rank_sig[k - 1];
                        }
                        list.order[pos] = slot;
                        list.rank_score[pos] = score;
                        list.rank_sig[pos] = new_sig;
                        continue;
                    }
                    const std::size_t pos = insert_pos;
                    if (pos >= kSentenceBeamWidth) continue;
                    const std::size_t new_count =
                        std::min(list.count + 1, kSentenceBeamWidth);
                    // The new hypothesis takes the unused slot (or the slot
                    // of the dropped last entry) and its string buffer, while
                    // the sorted order shifts a few index bytes only.
                    const std::uint8_t slot =
                        list.count == kSentenceBeamWidth
                            ? list.order[kSentenceBeamWidth - 1]
                            : static_cast<std::uint8_t>(list.count);
                    for (std::size_t k = new_count - 1; k > pos; --k) {
                        list.order[k] = list.order[k - 1];
                        list.rank_score[k] = list.rank_score[k - 1];
                        list.rank_sig[k] = list.rank_sig[k - 1];
                    }
                    list.order[pos] = slot;
                    list.rank_score[pos] = score;
                    list.rank_sig[pos] = new_sig;
                    list.count = new_count;
                    SentenceHypothesis& target = list.items[slot];
                    target.score = score;
                    target.text.assign_concat(base.text, hit.text);
                    target.text_sig = new_sig;
                    target.last_word = hit.text;
                    if (!hit_hash_ready) {
                        hit_hash = BigramModel::hash_word(hit.text);
                        hit_hash_ready = true;
                        hit_may_receive =
                            bigram->may_transition_to(hit_hash);
                    }
                    target.last_word_hash = hit_hash;
                    target.context_word = new_context;
                    target.context_word_hash = new_context_hash;
                    target.has_multi_char_word = new_multi_char;
                    target.has_full_syllable = false;
                }
                ++taken;
                if (hit.freq <= 0) ++zero_taken;
            }
            if (h < hit_count) break;
            if (exact_page_complete) break;
            exact_page_complete = true;
            const std::size_t full_count = dict.exact_views(
                code, kSentenceExactScan, hit_buffer.data(),
                hit_buffer.size());
            if (full_count <= hit_count) break;
            hit_count = full_count;
            }
        }
    }
    std::size_t written = 0;
    for (std::size_t i = 0; i < states[n].count; ++i) {
        const SentenceHypothesis& item = states[n].items[states[n].order[i]];
        if (written >= limit) break;
        // A one-character-per-syllable chain is already emitted by the
        // compose_syllables() fallback below, and is rarely a sentence the
        // user meant; keep the sentence tier for hypotheses that contain at
        // least one multi-character word.
        if (item.text.empty() || !item.has_multi_char_word) continue;
        // Copy into caller-owned slots instead of moving out of the
        // thread-local beam: the beam strings keep their capacity for the
        // next composition, and the output slots reuse their own buffers.
        if (written >= result.size()) result.emplace_back();
        SentenceHypothesis& dst = result[written++];
        dst.score = item.score;
        dst.text_sig = item.text_sig;
        dst.text.assign(item.text.view());
        dst.last_word = item.last_word;
        dst.last_word_hash = item.last_word_hash;
        dst.context_word = item.context_word;
        dst.context_word_hash = item.context_word_hash;
        dst.has_multi_char_word = item.has_multi_char_word;
        dst.has_full_syllable = item.has_full_syllable;
    }
    return written;
}

double sentence_edge_score(std::int32_t freq, std::size_t syllables,
                           bool whole_code, bool final_particle) {
    double edge =
        log_freq_score(freq) +
        kSentenceLengthBonus * static_cast<double>(syllables - 1);
    if (whole_code) edge += kSentenceWholeCodeBonus;
    if (final_particle) edge += kSentenceFinalParticleBonus;
    return edge;
}

// Extend one beam state with a dictionary edge, sharing the same unigram,
// bigram, bridge, final-particle and duplicate rules as compose_sentences().
// Abbreviation composition uses a wider beam because a single long initials
// span can offer many same-frequency homophones at one state.
template <std::size_t Width>
void relax_sentence_edge(
    std::vector<SentenceBeam<Width>>& states, std::size_t from,
    std::size_t to, std::string_view text, bool multi_char, double edge,
    bool uses_full_syllable, const BigramModel* bigram) {
    if (from >= states.size() || to >= states.size() || Width == 0 ||
        states[from].count == 0) {
        return;
    }
    const BridgeMatch bridge_match = classify_bigram_bridge(text);
    const bool bridge = bridge_match.word;
    const std::string_view head = bridge_match.head;
    const std::uint64_t text_hash =
        bigram ? BigramModel::hash_word(text) : 0;
    const bool text_may_receive = bigram && bigram->may_transition_to(text_hash);
    const std::uint64_t head_hash =
        bigram && !head.empty() ? BigramModel::hash_word(head) : 0;
    const std::uint64_t text_sig = text_sig_bytes(text);
    const std::uint64_t hit_sig_power =
        text_sig_powers()[text.size()];
    for (std::size_t b = 0; b < states[from].count; ++b) {
        const SentenceHypothesis& base =
            states[from].items[states[from].order[b]];
        double transition = 0.0;
        if (text_may_receive && !base.last_word.empty()) {
            const bool sends_last =
                bigram->may_transition_from(base.last_word_hash);
            const bool sends_context =
                !base.context_word.empty() &&
                bigram->may_transition_from(base.context_word_hash);
            double weight = 0.0;
            if (sends_last) {
                weight = bigram->score_hashed_prechecked(
                    base.last_word, base.last_word_hash, text, text_hash);
            }
            if (sends_context) {
                const double bridged = bigram->score_hashed_prechecked(
                    base.context_word, base.context_word_hash, text,
                    text_hash);
                if (bridged > weight) weight = bridged;
            }
            if (weight > 0.0) transition = kBigramWeight * weight;
        }
        const double score = base.score + edge + transition;
        SentenceBeam<Width>& list = states[to];
        if (list.count >= Width && score <= list.rank_score[Width - 1]) {
            continue;
        }
        std::string_view new_context;
        std::uint64_t new_context_hash = 0;
        if (bridge && !base.last_word.empty()) {
            if (base.context_word.empty()) {
                new_context = base.last_word;
                new_context_hash = base.last_word_hash;
            } else {
                new_context = base.context_word;
                new_context_hash = base.context_word_hash;
            }
        } else if (!head.empty()) {
            new_context = head;
            new_context_hash = head_hash;
        }
        const bool new_multi_char = base.has_multi_char_word || multi_char;
        const bool new_full_syllable =
            base.has_full_syllable || uses_full_syllable;
        const std::size_t concatenated_size =
            base.text.size() + text.size();
        const std::uint64_t new_sig =
            base.text_sig * hit_sig_power + text_sig;
        std::size_t insert_pos = 0;
        std::uint32_t sig_matches = 0;
        for (std::size_t k = 0; k < list.count; ++k) {
            insert_pos += (list.rank_score[k] >= score) ? 1u : 0u;
            sig_matches |=
                (list.rank_sig[k] == new_sig)
                    ? (static_cast<std::uint32_t>(1) << k)
                    : 0u;
        }
        std::size_t duplicate_index = list.count;
        while (sig_matches != 0) {
            const std::size_t k = static_cast<std::size_t>(
                __builtin_ctz(sig_matches));
            sig_matches &= sig_matches - 1;
            const SentenceHypothesis& existing = list.items[list.order[k]];
            if (existing.text.size() == concatenated_size &&
                existing.last_word == text &&
                existing.context_word == new_context &&
                (base.text.empty() ||
                 std::memcmp(existing.text.data(), base.text.data(),
                             base.text.size()) == 0) &&
                (text.empty() ||
                 std::memcmp(existing.text.data() + base.text.size(),
                             text.data(), text.size()) == 0)) {
                duplicate_index = k;
                break;
            }
        }
        if (duplicate_index < list.count) {
            const std::uint8_t slot = list.order[duplicate_index];
            SentenceHypothesis& existing = list.items[slot];
            if (score <= existing.score) continue;
            existing.score = score;
            existing.has_multi_char_word = new_multi_char;
            existing.has_full_syllable = new_full_syllable;
            std::size_t pos = 0;
            while (pos < duplicate_index &&
                   list.rank_score[pos] >= score) {
                ++pos;
            }
            for (std::size_t k = duplicate_index; k > pos; --k) {
                list.order[k] = list.order[k - 1];
                list.rank_score[k] = list.rank_score[k - 1];
                list.rank_sig[k] = list.rank_sig[k - 1];
            }
            list.order[pos] = slot;
            list.rank_score[pos] = score;
            list.rank_sig[pos] = new_sig;
            continue;
        }
        const std::size_t pos = insert_pos;
        if (pos >= Width) continue;
        const std::size_t new_count =
            std::min(list.count + 1, Width);
        const std::uint8_t slot =
            list.count == Width
                ? list.order[Width - 1]
                : static_cast<std::uint8_t>(list.count);
        for (std::size_t k = new_count - 1; k > pos; --k) {
            list.order[k] = list.order[k - 1];
            list.rank_score[k] = list.rank_score[k - 1];
            list.rank_sig[k] = list.rank_sig[k - 1];
        }
        list.order[pos] = slot;
        list.rank_score[pos] = score;
        list.rank_sig[pos] = new_sig;
        list.count = new_count;
        SentenceHypothesis& target = list.items[slot];
        target.score = score;
        target.text.assign_concat(base.text, text);
        target.text_sig = new_sig;
        target.last_word = text;
        target.last_word_hash = text_hash;
        target.context_word = new_context;
        target.context_word_hash = new_context_hash;
        target.has_multi_char_word = new_multi_char;
        target.has_full_syllable = new_full_syllable;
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
    constexpr std::size_t kStackMax = 64;
    unsigned char stack_reachable[(kStackMax + 1) * 2] = {};
    std::vector<unsigned char> heap_reachable;
    unsigned char* reachable = stack_reachable;
    if (n > kStackMax) {
        heap_reachable.assign((n + 1) * 2, 0);
        reachable = heap_reachable.data();
    }
    reachable[0] = 1;
    const std::size_t max_len = pinyin.max_syllable_length();
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char without_full = reachable[i * 2];
        const unsigned char with_full = reachable[i * 2 + 1];
        if (!without_full && !with_full) continue;
        // A single letter is always allowed as an initial.
        reachable[(i + 1) * 2] |= without_full;
        reachable[(i + 1) * 2 + 1] |= with_full;
        const std::uint16_t lengths =
            pinyin.syllable_length_mask(input.data() + i, n - i);
        // Bit 1 is the one-letter syllable; initials are handled above and
        // only complete multi-letter syllables count as the full-syllable arm.
        const unsigned char add = static_cast<unsigned char>(
            without_full | with_full);
        for (std::uint16_t bits =
                 static_cast<std::uint16_t>(lengths & ~2u);
             bits != 0; bits &= static_cast<std::uint16_t>(bits - 1)) {
            const std::size_t len = static_cast<std::size_t>(
                __builtin_ctz(static_cast<unsigned>(bits)));
            reachable[(i + len) * 2 + 1] |= add;
        }
    }
    return reachable[n * 2 + 1] != 0;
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
    constexpr std::size_t kAbbrevFirstPage = 16;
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

    std::vector<SentenceBeam<kAbbrevBeamWidth>> states(n + 1);
    states[0].items[0] = SentenceHypothesis{};
    states[0].order[0] = 0;
    states[0].rank_score[0] = 0.0;
    states[0].rank_sig[0] = 0;
    states[0].count = 1;
    std::array<DictCandidateView, kAbbrevScan> hit_buffer;
    std::size_t mixed_nodes = 0;
    const std::size_t max_syllable_len = pinyin.max_syllable_length();

    for (std::size_t i = 0; i < n; ++i) {
        if (states[i].count == 0) continue;

        // Initials-index spans, valid both as a whole abbreviation word and
        // as one word inside a mixed spelling.
        const std::size_t initial_bound = std::min(kMaxInitialSpan, n - i);
        for (std::size_t len = 1; len <= initial_bound; ++len) {
            const std::string_view span =
                std::string_view(input).substr(i, len);
            std::size_t hit_count = initials.exact_views(
                span, kAbbrevFirstPage, hit_buffer.data(),
                hit_buffer.size());
            if (hit_count == 0) continue;
            const std::size_t option_limit =
                len == 1 ? kAbbrevSingleOptions : kAbbrevWordOptions;
            std::size_t used = 0;
            std::size_t h = 0;
            bool page_complete = hit_count < kAbbrevFirstPage;
            while (true) {
                for (; h < hit_count; ++h) {
                    const DictCandidateView& hit = hit_buffer[h];
                    if (hit.freq <= 0) break;
                    if (hit.text.size() < len * 3 ||
                        hit.text.size() > len * 4) {
                        continue;
                    }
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
                                        characters > 1, edge, false, bigram);
                    if (++used >= option_limit) break;
                }
                if (h < hit_count || page_complete ||
                    used >= option_limit) {
                    break;
                }
                page_complete = true;
                const std::size_t full_count = initials.exact_views(
                    span, kAbbrevScan, hit_buffer.data(),
                    hit_buffer.size());
                if (full_count <= hit_count) break;
                hit_count = full_count;
            }
        }

        // Complete-syllable dictionary words. Single-letter syllables are
        // deliberately left to the initials spans above. Full syllables are
        // only generated for mixed composition, so disabling mixed pinyin
        // leaves pure initials behavior untouched.
        if (allow_mixed && !pinyin.empty() && dict.is_open()) {
            std::array<std::uint64_t, 65> seen{};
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
                const std::uint16_t lengths =
                    pinyin.syllable_length_mask(input.data() + pos, n - pos);
                const std::size_t original = code.size();
                for (std::size_t len = bound; len >= 2; --len) {
                    if (start_nodes >= kMaxMixedStartNodes ||
                        mixed_nodes >= kMaxMixedNodes) {
                        code.resize(original);
                        return;
                    }
                    if ((lengths & (1u << len)) == 0) {
                        continue;
                    }
                    const std::size_t next_tokens = tokens + 1;
                    if (next_tokens > kMaxAbbrevWordChars) continue;
                    code.append(input, pos, len);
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
                    std::size_t dict_hits = dict.exact_views(
                        code, kAbbrevFirstPage, hit_buffer.data(),
                        hit_buffer.size());
                    const bool whole = i == 0 && end == n;
                    std::size_t used = 0;
                    std::size_t h = 0;
                    bool page_complete =
                        dict_hits < kAbbrevFirstPage;
                    while (true) {
                        for (; h < dict_hits; ++h) {
                            const DictCandidateView& hit = hit_buffer[h];
                            if (hit.freq <= 0) break;
                            if (hit.text.size() < next_tokens * 3 ||
                                hit.text.size() > next_tokens * 4) {
                                continue;
                            }
                            std::size_t characters = 0;
                            if (!count_han_codepoints(hit.text,
                                                      &characters) ||
                                characters != next_tokens) {
                                continue;
                            }
                            const bool final_particle =
                                end == n && i > 0 && characters == 1 &&
                                is_sentence_final_particle(hit.text);
                            const double edge =
                                sentence_edge_score(hit.freq, characters,
                                                    whole, final_particle) -
                                kAbbrevCharacterPenalty *
                                    static_cast<double>(characters);
                            relax_sentence_edge(states, i, end, hit.text,
                                                characters > 1, edge, true,
                                                bigram);
                            if (++used >= kAbbrevWordOptions) break;
                        }
                        if (h < dict_hits || page_complete ||
                            used >= kAbbrevWordOptions) {
                            break;
                        }
                        page_complete = true;
                        const std::size_t full_count = dict.exact_views(
                            code, kAbbrevScan, hit_buffer.data(),
                            hit_buffer.size());
                        if (full_count <= dict_hits) break;
                        dict_hits = full_count;
                    }
                    self(self, end, next_tokens);
                    code.resize(original);
                }
            };
            dfs(dfs, i, 0);
        }
    }

    result.reserve(std::min(limit, states[n].count));
    std::array<std::string_view, kAbbrevBeamWidth> seen_text{};
    std::size_t seen_count = 0;
    for (std::size_t s = 0; s < states[n].count; ++s) {
        SentenceHypothesis& item = states[n].items[states[n].order[s]];
        if (result.size() >= limit) break;
        if (item.text.empty() || !item.has_multi_char_word) continue;
        if (item.has_full_syllable) {
            if (!allow_mixed) continue;
        } else if (!allow_initials) {
            continue;
        }
        bool duplicate = false;
        for (std::size_t i = 0; i < seen_count; ++i) {
            if (seen_text[i] == item.text.view()) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        result.push_back(std::move(item));
        seen_text[seen_count++] = result.back().text.view();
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

Candidate Engine::acquire_candidate() {
    Candidate recycled;
    if (!recycled_candidates_.empty()) {
        recycled = std::move(recycled_candidates_.back());
        recycled_candidates_.pop_back();
        recycled.text.clear();
        recycled.comment.clear();
        recycled.consumed = 0;
        recycled.raw_consumed = 0;
        recycled.kind = 0;
        recycled.score = 0;
    }
    return recycled;
}

void Engine::add_candidate_values(std::string_view text,
                                  std::string_view code, std::int32_t freq,
                                  int kind, std::size_t consumed,
                                  std::size_t raw_consumed,
                                  std::size_t limit) {
    if (text.empty() || candidates_.size() >= limit) return;
    Candidate c = acquire_candidate();
    c.consumed = consumed;
    c.raw_consumed = raw_consumed;
    c.kind = kind;
    std::int64_t boost = 0;
    if (!user_freq_.empty()) {
        const std::string key(text);
        const auto learned = user_freq_.find(key);
        if (learned != user_freq_.end() && learned->second > 0) {
            // One selection should normally move the chosen word to the top
            // of its own candidate tier.  Cap the boost below one tier gap
            // (1e9) so learned words still cannot jump ahead of exact matches
            // from the initials/prefix tiers.
            const std::int64_t uses =
                std::min<std::int64_t>(learned->second, 9);
            boost = uses * 100000000LL;
        }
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
    if (freq <= 0 && (kind == 1 || kind == 2)) {
        base = 7300000000LL;
    }
    c.score = base + freq + boost;
    c.text.assign(text.data(), text.size());
    c.comment.assign(code.data(), code.size());
    candidates_.push_back(std::move(c));
}

void Engine::add_candidate_rows(const DictRowView* rows, std::size_t count,
                                int kind, std::size_t consumed,
                                std::size_t raw_consumed,
                                std::size_t limit) {
    for (std::size_t i = 0; i < count; ++i) {
        const DictRowView& row = rows[i];
        if (row.text.empty()) continue;
        if (candidates_.size() >= limit) break;
        add_candidate_values(row.text, row.code, row.freq, kind, consumed,
                             raw_consumed, limit);
    }
}

void Engine::add_candidates(std::vector<DictCandidate> source, int kind,
                            std::size_t consumed, std::size_t raw_consumed,
                            std::size_t limit) {
    for (const auto& item : source) {
        if (item.text.empty()) continue;
        if (candidates_.size() >= limit) break;
        add_candidate_values(item.text, item.code, item.freq, kind, consumed,
                             raw_consumed, limit);
    }
}

std::string Engine::compose_syllables(std::string_view input) const {
    if (pinyin_.empty()) return {};
    constexpr std::size_t kStackPieces = 64;
    DictCandidateView hit;
    if (input.size() <= kStackPieces) {
        std::string_view pieces[kStackPieces];
        const std::size_t count =
            pinyin_.split_views(input, pieces, kStackPieces);
        if (count < 2) return {};
        // Resolve every syllable before building the result so a missing
        // syllable does not allocate, then reserve the exact byte count once
        // instead of growing the string as characters are appended.
        std::size_t total = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (dict_.exact_views(pieces[i], 1, &hit, 1) == 0) return {};
            pieces[i] = hit.text;
            total += hit.text.size();
        }
        std::string out;
        out.reserve(total);
        for (std::size_t i = 0; i < count; ++i) {
            append_view(out, pieces[i]);
        }
        return out;
    }
    const auto parts = pinyin_.split(input);
    if (parts.size() < 2) return {};
    std::string out;
    for (const auto& syllable : parts) {
        if (dict_.exact_views(syllable, 1, &hit, 1) == 0) return {};
        append_view(out, hit.text);
    }
    return out;
}

std::vector<DictCandidate> Engine::mixed_pinyin_candidates(
    const std::string& query, std::size_t limit,
    bool prefix_already_checked) const {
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
    if (!prefix_already_checked && pinyin_.is_pinyin_prefix(query)) return {};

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
                pinyin_.is_syllable_bytes(query.data() + pos, len)) {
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
            if (!pinyin_.is_syllable_bytes(query.data() + pos, len)) continue;
            tokens.emplace_back(query, pos, len);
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
                Candidate c = acquire_candidate();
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
        Candidate c = acquire_candidate();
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
    recycled_candidates_.clear();
    if (recycled_candidates_.capacity() < candidates_.size()) {
        recycled_candidates_.reserve(candidates_.size());
    }
    for (auto& c : candidates_) recycled_candidates_.push_back(std::move(c));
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
    if (candidates_.capacity() < kMaxCandidates) {
        candidates_.reserve(kMaxCandidates);
    }
    // Without fuzzy input the only variant is input_ itself; keep a borrowed
    // view instead of copying the whole spelling. Fuzzy alternatives are
    // generated into a reused buffer and also borrowed for this refresh.
    std::array<std::string_view, FuzzyVariantBuffer::kMaxVariants>
        variant_views;
    std::size_t variant_count = 0;
    if (config_.fuzzy == 0) {
        variant_views[variant_count++] = input_;
    } else {
        pinyin_.fuzzy_variants_into(input_, config_.fuzzy,
                                    fuzzy_variant_buffer_);
        variant_count = std::min<std::size_t>(
            fuzzy_variant_buffer_.count, variant_views.size());
        for (std::size_t i = 0; i < variant_count; ++i) {
            variant_views[i] = fuzzy_variant_buffer_.current[i];
        }
    }

    // 0. User phrases ("qingwu-config --add-phrase zg 中国") win over the
    //    dictionary: an explicit mapping is the user's own preference, exactly
    //    like a learned word but without waiting for learning to kick in.
    if (config_.enable_phrases) {
        const auto found = phrases_.find(input_);
        if (found != phrases_.end()) {
            for (const std::string& text : found->second) {
                Candidate c = acquire_candidate();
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
                Candidate c = acquire_candidate();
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

    // Segmenting the current spelling is needed both by sentence composition
    // and by the later is_pinyin_prefix() gate. Cache it per refresh so the
    // common standard-pinyin path runs the syllable DP once instead of twice.
    thread_local std::vector<int> input_pinyin_dist;
    bool input_pinyin_dist_ready = false;
    bool input_pinyin_dist_valid = false;
    auto ensure_input_pinyin_dist = [&]() -> const int* {
        if (!input_pinyin_dist_ready) {
            input_pinyin_dist_ready = true;
            input_pinyin_dist.resize(input_.size() + 1);
            input_pinyin_dist_valid =
                pinyin_.min_syllable_counts_into(
                    input_, input_pinyin_dist.data(),
                    input_pinyin_dist.size());
        }
        return input_pinyin_dist_valid
                   ? input_pinyin_dist.data()
                   : nullptr;
    };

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
            std::vector<Candidate>& sentence = sentence_scratch_;
            sentence.clear();
            sentence.reserve(sentence_slots);
            FlatTextViewSet seen_sentence(sentence);
            auto add_sentence = [&](std::string_view text,
                                    std::int64_t score) {
                if (sentence.size() >= sentence_slots) return;
                if (text.empty() || text.size() < 6) return;
                if (!seen_sentence.insert(text, sentence.size())) return;
                Candidate c = acquire_candidate();
                c.text.assign(text.data(), text.size());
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
            for (std::size_t vi = 0; vi < variant_count; ++vi) {
                const std::string_view variant = variant_views[vi];
                if (sentence.size() >= sentence_slots) break;
                const bool plain_variant = variant == input_;
                const int* dist_override = nullptr;
                std::size_t dist_override_size = 0;
                if (plain_variant && !explicit_dist.empty()) {
                    dist_override = explicit_dist.data();
                    dist_override_size = explicit_dist.size();
                } else if (plain_variant) {
                    dist_override = ensure_input_pinyin_dist();
                    if (dist_override) {
                        dist_override_size = input_pinyin_dist.size();
                    }
                }
                const BigramModel* bigram =
                    (config_.enable_bigram && !bigram_.empty()) ? &bigram_
                                                               : nullptr;
                thread_local std::vector<SentenceHypothesis>
                    hypotheses_scratch;
                const std::size_t hypothesis_count = compose_sentences(
                    pinyin_, dict_, variant, kSentenceHypotheses,
                    hypotheses_scratch, dist_override, dist_override_size,
                    bigram, plain_variant);
                // When the spelling is itself a dictionary word (nihao,
                // shurufa) only the top hypothesis belongs in the sentence
                // tier; the exact tier already lists every homophone, and
                // extra DP alternatives would push those real words off page
                // one. For a composed sentence without a whole-code entry,
                // keep a few ranked hypotheses so the second-best
                // segmentation stays reachable.
                DictCandidateView probe;
                const bool whole_word =
                    dict_.exact_views(variant, 1, &probe, 1) > 0;
                const std::size_t keep =
                    whole_word ? 1 : hypothesis_count;
                for (std::size_t i = 0;
                     i < hypothesis_count && i < keep; ++i) {
                    // A real positive-frequency word or prefix completion
                    // (tier 9e9 / 8e9) outranks a synthesized sentence, while
                    // sentences stay above zero-frequency supplements (7.3e9),
                    // the per-syllable fallback (7.4e9) and single characters.
                    add_sentence(hypotheses_scratch[i].text.view(),
                                 7500000000LL -
                                     static_cast<std::int64_t>(i));
                }
            }
            for (std::size_t vi = 0; vi < variant_count; ++vi) {
                if (sentence.size() >= sentence_slots) break;
                add_sentence(compose_syllables(variant_views[vi]),
                             7400000000LL);
            }
            for (auto& c : sentence) {
                if (candidates_.size() >= kMaxCandidates) break;
                candidates_.push_back(std::move(c));
            }
            sentence.clear();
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
            Candidate c = acquire_candidate();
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
    // Exact/prefix/initial tiers share stack row buffers and borrowed views
    // into the mmap'ed dictionaries; no DictCandidate vectors or code strings
    // are materialised per keystroke.
    std::array<DictCandidateView, 20> tier_hits;
    std::array<DictRowView, 20> tier_rows;
    for (std::size_t vi = 0; vi < variant_count; ++vi) {
        const std::string_view variant = variant_views[vi];
        if (candidates_.size() < kMaxCandidates) {
            const std::size_t hit_count = dict_.exact_views(
                variant, 20, tier_hits.data(), tier_hits.size());
            for (std::size_t i = 0; i < hit_count; ++i) {
                tier_rows[i] = DictRowView{tier_hits[i].text, variant,
                                           tier_hits[i].freq};
            }
            const std::size_t row_count = limit_zero_frequency_rows(
                tier_rows.data(), hit_count, 2);
            add_candidate_rows(tier_rows.data(), row_count, 1, input_.size(),
                               raw_input_.size(), kMaxCandidates);
        }
        if (candidates_.size() < kMaxCandidates) {
            std::size_t row_count = dict_.prefix_rows(
                variant, kPrefixCandidates, tier_rows.data(),
                tier_rows.size());
            row_count = limit_zero_frequency_rows(tier_rows.data(),
                                                  row_count, 0);
            add_candidate_rows(tier_rows.data(), row_count, 2, input_.size(),
                               raw_input_.size(), kMaxCandidates);
        }
        // Abbreviation matches share the prefix-completion tier and are
        // arbitrated by frequency: "sh" still leads with 是 while "nh" lets
        // common initials (你好/女孩) outrank rare zero-frequency full-prefix
        // phrases.  The keys themselves are re-derived per character by
        // build_dictionary.py.
        if (config_.enable_initials && initials_.is_open() &&
            candidates_.size() < kMaxCandidates) {
            const std::size_t hit_count = initials_.exact_views(
                variant, 12, tier_hits.data(), 12);
            for (std::size_t i = 0; i < hit_count; ++i) {
                tier_rows[i] = DictRowView{tier_hits[i].text, variant,
                                           tier_hits[i].freq};
            }
            const std::size_t row_count = limit_zero_frequency_rows(
                tier_rows.data(), hit_count, 0);
            add_candidate_rows(tier_rows.data(), row_count, 3, input_.size(),
                               raw_input_.size(), kMaxCandidates);
        }
    }

    // is_pinyin_prefix() runs a full segmentation DP; both the mixed lookup
    // and the abbreviation composer ask the same question for the current
    // spelling, so memoise the answer for this refresh.
    bool pinyin_prefix_known = false;
    bool input_is_pinyin_prefix = false;
    auto is_pinyin_prefix_cached = [&]() {
        if (!pinyin_prefix_known) {
            pinyin_prefix_known = true;
            const int* counts = ensure_input_pinyin_dist();
            input_is_pinyin_prefix =
                counts && pinyin_.is_pinyin_prefix_with_counts(input_, counts);
        }
        return input_is_pinyin_prefix;
    };

    // 3b. Mixed pinyin mixes complete syllables with single-letter initials
    //     ("wsyige" -> 我是一个). Ordinary full pinyin and unfinished
    //     full-pinyin prefixes never reach here because is_pinyin_prefix()
    //     short-circuits them, and shuangpin keys are already expanded into
    //     full pinyin before lookup.
    if (config_.enable_mixed && !shuangpin_.valid() &&
        raw_input_.find('\'') == std::string::npos &&
        candidates_.size() < kMaxCandidates &&
        !is_pinyin_prefix_cached()) {
        auto mixed = mixed_pinyin_candidates(input_, 16, true);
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
        !is_pinyin_prefix_cached() &&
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
            auto hyps = compose_abbreviation_sentences(
                pinyin_, dict_, initials_, input_, config_.enable_initials,
                config_.enable_mixed, kSentenceHypotheses, bigram);
            for (std::size_t i = 0;
                 i < hyps.size() && candidates_.size() < kMaxCandidates; ++i) {
                if (hyps[i].text.empty()) continue;
                Candidate c = acquire_candidate();
                c.text.assign(hyps[i].text.data(), hyps[i].text.size());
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
        constexpr std::size_t kStackPieces = 64;
        if (input_.size() <= kStackPieces) {
            std::array<std::string_view, kStackPieces> pieces;
            const std::size_t count =
                pinyin_.split_views(input_, pieces.data(), pieces.size());
            if (count != 0) first_len = pieces[0].size();
        } else {
            const auto parts = pinyin_.split(input_);
            if (!parts.empty()) first_len = parts.front().size();
        }
    }
    if (first_len > 0 && first_len < input_.size() &&
        candidates_.size() < kMaxCandidates) {
        const std::string_view key =
            std::string_view(input_).substr(0, first_len);
        const std::size_t hit_count =
            dict_.exact_views(key, 9, tier_hits.data(), tier_hits.size());
        for (std::size_t i = 0; i < hit_count; ++i) {
            tier_rows[i] = DictRowView{tier_hits[i].text, key,
                                       tier_hits[i].freq};
        }
        add_candidate_rows(tier_rows.data(), hit_count, 4, first_len,
                           raw_prefix_length(first_len), kMaxCandidates);
    }

    // Rank first, then keep the best-scoring candidate per distinct text. The
    // other order would keep whatever spelling happened to be inserted first.
    // Sorting small (score, original index) pairs instead of Candidate
    // objects keeps the two std::string members out of the O(n log n) merge
    // moves and avoids stable_sort's temporary heap buffer; the final
    // in-place permutation moves each Candidate at most once per cycle.
    const std::size_t candidate_count = candidates_.size();
    if (candidate_count > 1 && candidate_count <= kMaxCandidates) {
        struct RankedCandidate {
            std::int64_t score;
            std::uint32_t index;
        };
        std::array<RankedCandidate, kMaxCandidates> ranked;
        for (std::size_t i = 0; i < candidate_count; ++i) {
            ranked[i] = RankedCandidate{candidates_[i].score,
                                        static_cast<std::uint32_t>(i)};
        }
        std::sort(ranked.begin(), ranked.begin() + candidate_count,
                  [](const RankedCandidate& a, const RankedCandidate& b) {
                      if (a.score != b.score) return a.score > b.score;
                      return a.index < b.index;
                  });
        std::array<std::uint32_t, kMaxCandidates> destination;
        for (std::size_t i = 0; i < candidate_count; ++i) {
            destination[ranked[i].index] =
                static_cast<std::uint32_t>(i);
        }
        for (std::size_t i = 0; i < candidate_count; ++i) {
            while (destination[i] != i) {
                const std::size_t target = destination[i];
                std::swap(candidates_[i], candidates_[target]);
                std::swap(destination[i], destination[target]);
            }
        }
    } else if (candidate_count > 1) {
        std::stable_sort(candidates_.begin(), candidates_.end(),
                         [](const Candidate& a, const Candidate& b) {
                             return a.score > b.score;
                         });
    }
    // Allocation-free dedup: remember the kept indices first, then compact
    // in place. Views in `seen` refer to the sorted vector, so nothing moves
    // until all membership checks are complete.
    FlatTextViewSet seen(candidates_);
    std::array<std::size_t, kMaxCandidates> keep;
    std::size_t keep_count = 0;
    for (std::size_t i = 0; i < candidates_.size(); ++i) {
        if (seen.insert(candidates_[i].text, i)) keep[keep_count++] = i;
    }
    for (std::size_t k = 0; k < keep_count; ++k) {
        const std::size_t index = keep[k];
        if (k != index) candidates_[k] = std::move(candidates_[index]);
    }
    candidates_.resize(keep_count);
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
