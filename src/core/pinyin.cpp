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

bool ends_with(const std::string& value, const char* suffix) {
    const std::size_t len = std::strlen(suffix);
    return value.size() >= len &&
           value.compare(value.size() - len, len, suffix) == 0;
}

void append_unique(std::vector<std::string>& values, std::string value) {
    if (std::find(values.begin(), values.end(), value) == values.end()) {
        values.push_back(std::move(value));
    }
}

// Alternative spellings of one syllable (or an unfinished trailing piece)
// under the fuzzy groups. Initials are rewritten as whole units ("zh" <-> "z",
// never z inside zh), n/l only changes the initial, and the an/ang, en/eng and
// in/ing rules only touch the final; combinations of an initial and a final
// change are kept together.
std::vector<std::string> fuzzy_piece_variants(const std::string& piece,
                                              std::uint32_t mask) {
    std::vector<std::string> variants{piece};
    if (piece.empty()) return variants;
    if (mask & kFuzzyZZh) {
        if (starts_with(piece, "zh")) {
            append_unique(variants, "z" + piece.substr(2));
        } else if (starts_with(piece, "z")) {
            append_unique(variants, "zh" + piece.substr(1));
        }
    }
    if (mask & kFuzzyCCh) {
        if (starts_with(piece, "ch")) {
            append_unique(variants, "c" + piece.substr(2));
        } else if (starts_with(piece, "c")) {
            append_unique(variants, "ch" + piece.substr(1));
        }
    }
    if (mask & kFuzzySSh) {
        if (starts_with(piece, "sh")) {
            append_unique(variants, "s" + piece.substr(2));
        } else if (starts_with(piece, "s")) {
            append_unique(variants, "sh" + piece.substr(1));
        }
    }
    if (mask & kFuzzyNL) {
        if (starts_with(piece, "n")) {
            append_unique(variants, "l" + piece.substr(1));
        } else if (starts_with(piece, "l")) {
            append_unique(variants, "n" + piece.substr(1));
        }
    }
    auto add_final = [&](const char* long_final, const char* short_final) {
        const std::size_t base_count = variants.size();
        for (std::size_t i = 0; i < base_count; ++i) {
            const std::string base = variants[i];
            if (ends_with(base, long_final)) {
                const std::size_t len = std::strlen(long_final);
                append_unique(variants,
                              base.substr(0, base.size() - len) + short_final);
            } else if (ends_with(base, short_final)) {
                const std::size_t len = std::strlen(short_final);
                append_unique(variants,
                              base.substr(0, base.size() - len) + long_final);
            }
        }
    };
    if (mask & kFuzzyAnAng) add_final("ang", "an");
    if (mask & kFuzzyEnEng) add_final("eng", "en");
    if (mask & kFuzzyInIng) add_final("ing", "in");
    return variants;
}

}  // namespace

bool PinyinTable::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        syllables_.insert(line);
        max_len_ = std::max(max_len_, line.size());
    }
    return !syllables_.empty();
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
    constexpr std::size_t kMaxVariants = 12;
    std::vector<std::string> built{""};
    for (const std::string& piece : split(input)) {
        const auto alternatives = fuzzy_piece_variants(piece, mask);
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
