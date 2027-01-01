// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace qingwu {

// Reusable working storage for fuzzy_variants_into(). It keeps the string
// capacities of generated alternatives between keystrokes so fuzzy input no
// longer allocates vector nodes and concatenated syllables on every refresh.
struct FuzzyVariantBuffer {
    static constexpr std::size_t kMaxVariants = 24;
    std::array<std::string, kMaxVariants> current;
    std::array<std::string, kMaxVariants> next;
    std::array<std::string, 4> alternatives;
    std::vector<std::string_view> heap_pieces;
    std::size_t count = 0;
};

// Legal syllables come from the upstream `spellings` table (exported by
// scripts/build_dictionary.py into qingwu.syllables).
class PinyinTable {
public:
    bool load(const std::string& path);
    bool empty() const { return syllable_children_.empty(); }

    // Dynamic-programming segmentation, longest syllable first.
    std::vector<std::string> split(std::string_view input) const;
    // Same segmentation written as borrowed views into `input`; returns the
    // number of pieces (0 when capacity is too small). Callers with a known
    // upper bound (engine input is at most 64 bytes) keep this on the stack.
    std::size_t split_views(std::string_view input, std::string_view* out,
                            std::size_t capacity) const;
    // Minimum number of legal syllables needed to spell each byte prefix of
    // `input`, or -1 when that prefix cannot be segmented. The sentence
    // composer walks between these canonical prefix counts so every edge has
    // a fixed syllable count and the whole sentence stays on the minimal
    // syllable path (allowing extra syllables inside a word would let
    // "shijie" become 实际 + 饿 and inflate the frequency score).
    std::vector<int> min_syllable_counts(std::string_view input) const;
    // Same DP written into caller storage (`out` must hold input.size() + 1
    // entries); returns false when capacity is too small.
    bool min_syllable_counts_into(std::string_view input, int* out,
                                  std::size_t capacity) const;
    // True when `input` can be read as complete legal syllables followed by at
    // most an unfinished trailing syllable (for example "woshiyige", "zhongg"
    // or "xianz"). Such input is already handled by exact / prefix completion,
    // so mixed-pinyin lookup stays out of ordinary full-pinyin typing.
    bool is_pinyin_prefix(std::string_view input) const;
    // Same test when the caller already computed min_syllable_counts_into()
    // for the exact same spelling (sentence composition needs it too).
    bool is_pinyin_prefix_with_counts(std::string_view input,
                                      const int* counts) const;
    bool is_syllable(std::string_view piece) const {
        return is_syllable_bytes(piece.data(), piece.size());
    }
    // Allocation-free probe for hot DP loops that already hold a byte range.
    bool is_syllable_bytes(const char* data, std::size_t len) const;
    // Bitmask of legal syllable lengths starting at `data`: bit `len` is set
    // when data[0..len) is a syllable. Walking the compact syllable trie once
    // per input position replaces up to max_syllable_length() separate hash
    // probes in the segmentation DP.
    inline std::uint16_t syllable_length_mask(const char* data,
                                              std::size_t available) const {
        std::uint16_t result = 0;
        if (syllable_children_.empty() || !data) return result;
        const std::size_t limit = std::min(available, max_len_);
        std::uint32_t node = 0;
        for (std::size_t len = 1; len <= limit; ++len) {
            const unsigned char ch =
                static_cast<unsigned char>(data[len - 1]);
            if (ch < 'a' || ch > 'z') break;
            const std::uint16_t next =
                syllable_children_[node * 26 + (ch - 'a')];
            if (next == 0) break;
            node = static_cast<std::uint32_t>(next - 1);
            if (syllable_terminal_[node]) {
                result |= static_cast<std::uint16_t>(1u << len);
            }
        }
        return result;
    }
    std::size_t max_syllable_length() const { return max_len_; }
    // Every legal syllable that starts with `ch`, in deterministic order.
    // Mixed-pinyin lookup expands one-letter initials through this list.
    const std::vector<std::string>& syllables_starting_with(char ch) const;
    // First letters of the segmented syllables ("nihao" -> "nh").
    std::string initials(std::string_view input) const;

    // Additional spellings produced by the enabled fuzzy groups, segmented per
    // syllable with bounded combinations. The original spelling is always the
    // first element.
    std::vector<std::string> fuzzy_variants(std::string_view input,
                                            std::uint32_t mask) const;
    // Same result as fuzzy_variants(), written into reusable buffer storage
    // (`buffer.current[0..buffer.count)`); avoids per-keystroke allocations.
    void fuzzy_variants_into(std::string_view input, std::uint32_t mask,
                             FuzzyVariantBuffer& buffer) const;

private:
    // Flat 26-way child table over the 418 legal syllables (about 500
    // nodes, ~26 KiB): one indexed load per letter instead of a hash or a
    // popcount-ranked sparse child list. Node ids are stored +1 (0 = absent).
    std::array<std::vector<std::string>, 26> by_initial_;
    std::vector<std::uint16_t> syllable_children_;
    std::vector<std::uint8_t> syllable_terminal_;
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
