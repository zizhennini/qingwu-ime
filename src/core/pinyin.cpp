// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "pinyin.h"

#include "config.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#include <json.hpp>

namespace qingwu {
namespace {

bool starts_with(const std::string& value, const char* prefix) {
    return value.compare(0, std::strlen(prefix), prefix) == 0;
}

void append_unique(std::vector<std::string>& values, std::string value) {
    if (std::find(values.begin(), values.end(), value) == values.end()) {
        values.push_back(std::move(value));
    }
}

struct SyllableParts {
    std::string initial;
    std::string final;
};

// Split a complete syllable or unfinished tail at its initial. Longer
// initials must be tried first so "zho" is zh + o, never z + ho.
SyllableParts split_initial_final(const std::string& piece) {
    static const char* const kInitials[] = {
        "zh", "ch", "sh", "b",  "p", "m", "f", "d", "t", "n", "l", "g",
        "k",  "h",  "j",  "q",  "x", "r", "z", "c", "s", "y", "w",
    };
    for (const char* initial : kInitials) {
        if (starts_with(piece, initial)) {
            const std::size_t len = std::strlen(initial);
            return {std::string(initial), piece.substr(len)};
        }
    }
    return {std::string(), piece};
}

std::vector<std::string> fuzzy_initial_variants(const std::string& initial,
                                                std::uint32_t mask) {
    std::vector<std::string> variants{initial};
    if (initial.empty()) return variants;
    auto swap_initial = [&](const char* from, const char* to) {
        if (initial == from) {
            append_unique(variants, to);
        } else if (initial == to) {
            append_unique(variants, from);
        }
    };
    if (mask & kFuzzyZZh) swap_initial("zh", "z");
    if (mask & kFuzzyCCh) swap_initial("ch", "c");
    if (mask & kFuzzySSh) swap_initial("sh", "s");
    if (mask & kFuzzyNL) swap_initial("n", "l");
    if (mask & kFuzzyFH) swap_initial("f", "h");
    return variants;
}

// Final rules match the whole final, so an/ang never touches ian/iang or
// uan/uang, and jiang stays jiang unless ian/iang is enabled.
std::vector<std::string> fuzzy_final_variants(const std::string& final,
                                              std::uint32_t mask) {
    std::vector<std::string> variants{final};
    if (final.empty()) return variants;
    auto swap_final = [&](const char* from, const char* to) {
        if (final == from) {
            append_unique(variants, to);
        } else if (final == to) {
            append_unique(variants, from);
        }
    };
    if (mask & kFuzzyAnAng) swap_final("an", "ang");
    if (mask & kFuzzyEnEng) swap_final("en", "eng");
    if (mask & kFuzzyInIng) swap_final("in", "ing");
    if (mask & kFuzzyIanIang) swap_final("ian", "iang");
    if (mask & kFuzzyUanUang) swap_final("uan", "uang");
    return variants;
}

// Alternative spellings of one syllable (or an unfinished trailing piece)
// under the fuzzy groups. Complete syllables combine initial and final
// variants ("zhang" can become zang/zhan/zan), while an unfinished tail only
// applies initial rules because its final is not settled yet.
std::vector<std::string> fuzzy_piece_variants(const std::string& piece,
                                              std::uint32_t mask,
                                              bool complete) {
    if (piece.empty()) return {piece};
    const auto parts = split_initial_final(piece);
    const auto initials = fuzzy_initial_variants(parts.initial, mask);
    const std::vector<std::string> finals =
        complete ? fuzzy_final_variants(parts.final, mask)
                 : std::vector<std::string>{parts.final};
    std::vector<std::string> variants;
    variants.reserve(initials.size() * finals.size());
    for (const auto& initial : initials) {
        for (const auto& final : finals) {
            append_unique(variants, initial + final);
        }
    }
    return variants.empty() ? std::vector<std::string>{piece} : variants;
}

}  // namespace

bool PinyinTable::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (!syllables_.insert(line).second) continue;
        max_len_ = std::max(max_len_, line.size());
        if (line[0] >= 'a' && line[0] <= 'z') {
            by_initial_[static_cast<std::size_t>(line[0] - 'a')].push_back(line);
        }
    }
    for (auto& list : by_initial_) std::sort(list.begin(), list.end());
    return !syllables_.empty();
}

bool PinyinTable::is_pinyin_prefix(const std::string& input) const {
    if (input.empty()) return false;
    const auto counts = min_syllable_counts(input);
    if (counts.empty()) return false;
    if (counts.back() >= 0) return true;
    // Check whether a reachable complete-syllable boundary is followed by a
    // proper prefix of a syllable ("xian" + "z", "zhong" + "g").
    for (std::size_t pos = 0; pos < input.size(); ++pos) {
        if (counts[pos] < 0) continue;
        const std::string tail = input.substr(pos);
        if (tail.size() > max_len_) continue;
        const auto& list = syllables_starting_with(tail[0]);
        const auto it = std::lower_bound(list.begin(), list.end(), tail);
        if (it != list.end() &&
            it->compare(0, tail.size(), tail) == 0) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> PinyinTable::split(const std::string& input) const {
    const std::size_t n = input.size();
    if (n == 0) return {};
    // choice[end] = length of the last syllable on the best (fewest pieces)
    // segmentation reaching `end`, or -1 while `end` is unreachable.
    std::vector<int> choice(n + 1, -1);
    std::vector<int> parts(n + 1, 0);
    choice[0] = 0;
    parts[0] = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (choice[i] < 0) continue;
        const std::size_t limit = std::min(max_len_, n - i);
        for (std::size_t len = limit; len > 0; --len) {
            const std::string piece = input.substr(i, len);
            if (syllables_.count(piece) == 0) continue;
            if (choice[i + len] < 0 || parts[i] + 1 < parts[i + len]) {
                choice[i + len] = static_cast<int>(len);
                parts[i + len] = parts[i] + 1;
            }
        }
    }
    // A trailing partial syllable ("nih", "zhongg") cannot be matched, but
    // the complete syllables before it still should be: walk back from the
    // longest reachable prefix, then keep the unfinished suffix as one piece.
    std::size_t end = n;
    while (end > 0 && choice[end] < 0) --end;
    if (end == 0) return {input};
    std::vector<std::string> result;
    for (std::size_t i = end; i > 0;) {
        const int len = choice[i];
        if (len <= 0) return {input};
        result.push_back(input.substr(i - static_cast<std::size_t>(len),
                                      static_cast<std::size_t>(len)));
        i -= static_cast<std::size_t>(len);
    }
    std::reverse(result.begin(), result.end());
    if (end < n) result.push_back(input.substr(end));
    return result;
}

std::vector<int> PinyinTable::min_syllable_counts(const std::string& input) const {
    const std::size_t n = input.size();
    std::vector<int> dist(n + 1, -1);
    if (n == 0) return dist;
    dist[0] = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (dist[i] < 0) continue;
        const std::size_t limit = std::min(max_len_, n - i);
        for (std::size_t len = limit; len > 0; --len) {
            if (syllables_.count(input.substr(i, len)) == 0) continue;
            const int next = dist[i] + 1;
            if (dist[i + len] < 0 || next < dist[i + len]) {
                dist[i + len] = next;
            }
        }
    }
    return dist;
}

const std::vector<std::string>& PinyinTable::syllables_starting_with(
    char ch) const {
    static const std::vector<std::string> kEmpty;
    if (ch < 'a' || ch > 'z') return kEmpty;
    return by_initial_[static_cast<std::size_t>(ch - 'a')];
}

std::string PinyinTable::initials(const std::string& input) const {
    std::string out;
    for (const auto& syllable : split(input)) {
        if (!syllable.empty()) out.push_back(syllable[0]);
    }
    return out;
}

std::vector<std::string> PinyinTable::fuzzy_variants(const std::string& input,
                                                     std::uint32_t mask) const {
    // Split into syllables first so each fuzzy rule applies to the right part
    // of a syllable, then take the bounded combination of per-syllable
    // alternatives ("sisi" with s/sh yields "shishi", not just one change).
    std::vector<std::string> variants{input};
    if (mask == 0 || input.empty()) return variants;
    constexpr std::size_t kMaxVariants = 24;
    std::vector<std::string> built{""};
    for (const std::string& piece : split(input)) {
        const bool complete = syllables_.count(piece) != 0;
        const auto alternatives = fuzzy_piece_variants(piece, mask, complete);
        std::vector<std::string> next;
        next.reserve(std::min(kMaxVariants,
                              built.size() * alternatives.size()));
        for (const std::string& prefix : built) {
            for (const std::string& alt : alternatives) {
                if (next.size() >= kMaxVariants) break;
                std::string candidate = prefix + alt;
                if (std::find(next.begin(), next.end(), candidate) ==
                    next.end()) {
                    next.push_back(std::move(candidate));
                }
            }
            if (next.size() >= kMaxVariants) break;
        }
        built = std::move(next);
    }
    return built.empty() ? variants : built;
}

bool ShuangpinTable::load(const std::string& schema_path) {
    clear();
    std::ifstream in(schema_path);
    if (!in) return false;
    try {
        nlohmann::json j;
        in >> j;
        const auto& speller = j.at("speller");
        // A schema value is either one key ("ang": "h") or several keys for
        // the same syllable ("ue": ["t", "v"]). Both forms occur upstream.
        auto each_key = [](const nlohmann::json& value,
                           const std::function<void(const std::string&)>& fn) {
            if (value.is_string()) {
                fn(value.get<std::string>());
            } else if (value.is_array()) {
                for (const auto& item : value) {
                    if (item.is_string()) fn(item.get<std::string>());
                }
            }
        };
        for (auto it = speller.at("initials").begin();
             it != speller.at("initials").end(); ++it) {
            each_key(it.value(), [&](const std::string& key) {
                if (key.size() == 1) initial_by_key_[key[0]] = it.key();
            });
        }
        for (auto it = speller.at("finals").begin();
             it != speller.at("finals").end(); ++it) {
            each_key(it.value(), [&](const std::string& key) {
                if (key.size() != 1) return;
                const auto inserted = final_by_key_.emplace(key[0], it.key());
                // Keep the longest final when a key maps to several.
                if (!inserted.second &&
                    it.key().size() > inserted.first->second.size()) {
                    inserted.first->second = it.key();
                }
            });
        }
        if (speller.contains("zero_initials")) {
            for (auto it = speller["zero_initials"].begin();
                 it != speller["zero_initials"].end(); ++it) {
                each_key(it.value(), [&](const std::string& keys) {
                    if (keys.size() == 2) zero_initial_[keys] = it.key();
                });
            }
        }
    } catch (const std::exception&) {
        clear();
        return false;
    }
    loaded_ = !initial_by_key_.empty() && !final_by_key_.empty();
    return loaded_;
}

void ShuangpinTable::clear() {
    initial_by_key_.clear();
    final_by_key_.clear();
    zero_initial_.clear();
    loaded_ = false;
}


std::string ShuangpinTable::convert(const std::string& keys) const {
    if (!loaded_) return keys;
    std::string out;
    std::size_t i = 0;
    for (; i + 1 < keys.size(); i += 2) {
        const char first = keys[i];
        const char second = keys[i + 1];
        auto initial = initial_by_key_.find(first);
        auto final = final_by_key_.find(second);
        const bool zero = initial == initial_by_key_.end();
        if (zero) {
            // Zero-initial syllables: the two keys encode the whole final.
            const std::string pair = keys.substr(i, 2);
            auto it = zero_initial_.find(pair);
            if (it != zero_initial_.end()) {
                out += it->second;
                continue;
            }
            if (final != final_by_key_.end()) {
                out += final->second;
                continue;
            }
            out += pair;
            continue;
        }
        if (final == final_by_key_.end()) {
            out += initial->second;
            continue;
        }
        out += initial->second + final->second;
    }
    if (i < keys.size()) out += keys.substr(i);
    return out;
}

}  // namespace qingwu
