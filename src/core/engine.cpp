// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "engine.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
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

std::string config_file_path() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    std::string dir = (xdg && *xdg) ? std::string(xdg)
                                    : std::string(std::getenv("HOME")
                                                      ? std::getenv("HOME")
                                                      : ".") + "/.config";
    return dir + "/qingwu/config.json";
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

}  // namespace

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

void Engine::load_user_dict() {
    user_freq_.clear();
    std::ifstream in(join_path(user_dir_, "user.tsv"));
    std::string line;
    while (std::getline(in, line)) {
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        try {
            user_freq_[line.substr(0, tab)] = std::stoi(line.substr(tab + 1));
        } catch (const std::exception&) {
            // Ignore a malformed line; the rest of the dictionary is usable.
        }
    }
}

bool Engine::initialize(const std::string& data_dir, const std::string& user_dir) {
    data_dir_ = data_dir;
    user_dir_ = user_dir.empty() ? user_data_dir() : user_dir;
    ensure_dir(user_dir_);
    load_config();
    // default_english describes the startup mode only; a later reload must not
    // yank the user out of English (or Chinese) mid-session.
    english_ = config_.default_english;
    load_user_dict();
    pinyin_.load(join_path(data_dir_, "qingwu.syllables"));
    if (!dict_.open(join_path(data_dir_, "qingwu.dict.bin"))) return false;
    initials_.open(join_path(data_dir_, "qingwu.initials.bin"));
    return true;
}

void Engine::reload_config() {
    load_config();
    refresh_candidates();
}

void Engine::reset_composition() {
    raw_input_.clear();
    input_.clear();
    cursor_ = 0;
    candidates_.clear();
    page_ = 0;
}

void Engine::reset() { reset_composition(); }

void Engine::save() {
    if (user_dir_.empty()) return;
    ensure_dir(user_dir_);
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
    if (!out) return;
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
        return;
    }
    out.close();
    if (std::rename(tmp.c_str(), path.c_str()) != 0) std::remove(tmp.c_str());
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

std::vector<Candidate> Engine::visible_candidates() const {
    std::vector<Candidate> result;
    const std::size_t begin = static_cast<std::size_t>(page_) * page_size();
    if (begin >= candidates_.size()) return result;
    const std::size_t end = std::min(candidates_.size(), begin + page_size());
    result.assign(candidates_.begin() + begin, candidates_.begin() + end);
    return result;
}

int Engine::page_count() const {
    if (candidates_.empty()) return 0;
    const std::size_t size = page_size();
    return static_cast<int>((candidates_.size() + size - 1) / size);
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
        const auto learned = user_freq_.find(item.text);
        const std::int64_t boost = learned == user_freq_.end()
                                       ? 0
                                       : static_cast<std::int64_t>(learned->second) * 200000;
        c.score = static_cast<std::int64_t>(10 - kind) * 1000000000LL +
                  item.freq + boost;
        candidates_.push_back(std::move(c));
    }
}

std::string Engine::compose_greedy(const std::string& input) const {
    std::string out;
    std::string rest = input;
    // One word per iteration at worst, so the input length is the hard bound.
    for (std::size_t guard = 0; !rest.empty() && guard <= input.size(); ++guard) {
        std::size_t consumed = 0;
        DictCandidate best;
        if (!dict_.longest_prefix_word(rest, &consumed, &best) || consumed == 0) {
            return {};
        }
        out += best.text;
        rest.erase(0, consumed);
    }
    return rest.empty() ? out : std::string{};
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

void Engine::refresh_candidates() {
    candidates_.clear();
    page_ = 0;
    if (input_.empty()) return;

    constexpr std::size_t kMaxCandidates = 120;
    const auto variants = PinyinTable::fuzzy_variants(input_, config_.fuzzy);

    // 0. A full sentence built from the whole input is the most likely intent.
    if (config_.enable_sentence) {
        std::vector<Candidate> sentence;
        std::set<std::string> seen_sentence;
        for (const auto& variant : variants) {
            for (const std::string& text :
                 {compose_greedy(variant), compose_syllables(variant)}) {
                if (text.empty() || text.size() < 6 ||
                    !seen_sentence.insert(text).second) {
                    continue;
                }
                Candidate c;
                c.text = text;
                c.comment = "句";
                c.consumed = input_.size();
                c.kind = 0;
                c.score = 10LL * 1000000000LL;
                sentence.push_back(std::move(c));
            }
        }
        for (auto& c : sentence) {
            if (candidates_.size() >= kMaxCandidates) break;
            candidates_.push_back(std::move(c));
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
            add_candidates(dict_.exact(variant, 20), 1, input_.size(),
                           raw_input_.size(), kMaxCandidates);
        }
        if (candidates_.size() < kMaxCandidates) {
            add_candidates(dict_.prefix(variant, 16), 2, input_.size(),
                           raw_input_.size(), kMaxCandidates);
        }
        // Abbreviation matches are ranked below full-pinyin completions: when
        // an input reads both ways ("sh" = "是"/prefix vs 说话's initials),
        // the full-pinyin interpretation is the more common intent.  Keys
        // that are not valid pinyin prefixes ("nh", "bgs") have no full
        // matches, so the abbreviation still lands on the first page.  The
        // keys themselves are re-derived per character by build_dictionary.py.
        if (config_.enable_initials && initials_.is_open() &&
            candidates_.size() < kMaxCandidates) {
            add_candidates(initials_.exact(variant, 12), 3, input_.size(),
                           raw_input_.size(), kMaxCandidates);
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

std::string Engine::select(std::size_t index) {
    const std::size_t absolute = static_cast<std::size_t>(page_) * page_size() + index;
    if (absolute >= candidates_.size()) return {};
    Candidate chosen = candidates_[absolute];
    user_freq_[chosen.text] += 1;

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
    return chosen.text;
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
                break;
        }
        if (!result.commit.empty()) result.consumed = true;
        return result;
    }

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
                    raw_input_.insert(cursor_, 1, ch);
                    ++cursor_;
                    rebuild_input();
                    refresh_candidates();
                }
                result.consumed = true;
                result.display_changed = true;
                break;
            }
            if (ch == '\'' && !raw_input_.empty()) {
                // Syllable separator, common for "xi'an".
                if (raw_input_.size() < kMaxInput) {
                    if (cursor_ > raw_input_.size()) cursor_ = raw_input_.size();
                    raw_input_.insert(cursor_, 1, '\'');
                    ++cursor_;
                }
                result.consumed = true;
                result.display_changed = true;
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
            const int digit = key.ch == '0' ? 9 : key.ch - '1';
            if (!candidates_.empty() && digit >= 0 &&
                digit < static_cast<int>(page_size())) {
                const std::string text = select(static_cast<std::size_t>(digit));
                if (!text.empty()) {
                    result.commit = text;
                    result.consumed = true;
                    result.display_changed = true;
                    break;
                }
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
                    raw_input_.erase(cursor_ - 1, 1);
                    --cursor_;
                    rebuild_input();
                    refresh_candidates();
                }
                result.consumed = true;
                result.display_changed = true;
            }
            break;
        }
        case KeyKind::kDelete: {
            if (cursor_ < raw_input_.size()) {
                raw_input_.erase(cursor_, 1);
                rebuild_input();
                refresh_candidates();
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
            }
            break;
        }
        case KeyKind::kEscape: {
            if (!raw_input_.empty()) {
                reset_composition();
                result.consumed = true;
                result.display_changed = true;
            }
            break;
        }
        case KeyKind::kReturn: {
            if (!raw_input_.empty()) {
                result.commit = commit_raw();
                result.consumed = true;
                result.display_changed = true;
            }
            break;
        }
        case KeyKind::kSpace: {
            if (!candidates_.empty()) {
                result.commit = select(0);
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
            }
            break;
        }
        default:
            break;
    }
    return result;
}

}  // namespace qingwu
