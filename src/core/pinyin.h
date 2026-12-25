// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace qingwu {

// Legal syllables come from the upstream `spellings` table (exported by
// scripts/build_dictionary.py into qingwu.syllables).
class PinyinTable {
public:
    bool load(const std::string& path);
    bool empty() const { return syllables_.empty(); }

    // Dynamic-programming segmentation, longest syllable first.
    std::vector<std::string> split(const std::string& input) const;
    // Minimum number of legal syllables needed to spell each byte prefix of
    // `input`, or -1 when that prefix cannot be segmented. The sentence
    // composer walks between these canonical prefix counts so every edge has
    // a fixed syllable count and the whole sentence stays on the minimal
    // syllable path (allowing extra syllables inside a word would let
    // "shijie" become 实际 + 饿 and inflate the frequency score).
    std::vector<int> min_syllable_counts(const std::string& input) const;
    // True when `input` can be read as complete legal syllables followed by at
    // most an unfinished trailing syllable (for example "woshiyige", "zhongg"
    // or "xianz"). Such input is already handled by exact / prefix completion,
    // so mixed-pinyin lookup stays out of ordinary full-pinyin typing.
    bool is_pinyin_prefix(const std::string& input) const;
    bool is_syllable(const std::string& piece) const {
        return syllables_.count(piece) != 0;
    }
    std::size_t max_syllable_length() const { return max_len_; }
    // Every legal syllable that starts with `ch`, in deterministic order.
    // Mixed-pinyin lookup expands one-letter initials through this list.
    const std::vector<std::string>& syllables_starting_with(char ch) const;
    // First letters of the segmented syllables ("nihao" -> "nh").
    std::string initials(const std::string& input) const;

    // Additional spellings produced by the enabled fuzzy groups, segmented per
    // syllable with bounded combinations. The original spelling is always the
    // first element.
    std::vector<std::string> fuzzy_variants(const std::string& input,
                                            std::uint32_t mask) const;

private:
    std::unordered_set<std::string> syllables_;
    std::array<std::vector<std::string>, 26> by_initial_;
    std::size_t max_len_ = 6;
};

// Shuangpin (double pinyin) uses the upstream schema JSON directly.
class ShuangpinTable {
public:
    bool load(const std::string& schema_path);
    // Forget the loaded scheme (config switched back to full pinyin).
    void clear();
    bool valid() const { return loaded_; }
    // Two keys per syllable; an odd trailing key is returned as-is so the UI
    // can still show what the user typed.
    std::string convert(const std::string& keys) const;

private:
    bool loaded_ = false;
    std::unordered_map<char, std::string> initial_by_key_;
    std::unordered_map<char, std::string> final_by_key_;
    std::unordered_map<std::string, std::string> zero_initial_;
};

}  // namespace qingwu
