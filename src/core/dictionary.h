// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "dict_format.h"

namespace qingwu {

struct DictCandidate {
    std::string text;
    std::string code;
    std::int32_t freq = 0;
};

// Borrowed view of one exact-code dictionary row. `text` points into the
// mmap'ed string blob and stays valid while the dictionary is open, so hot
// sentence composition can inspect candidates without allocating strings.
struct DictCandidateView {
    std::string_view text;
    std::int32_t freq = 0;
};

// Borrowed view of a dictionary row including its spelling code, used by
// engine candidate tiers that need the code only as Candidate::comment.
struct DictRowView {
    std::string_view text;
    std::string_view code;
    std::int32_t freq = 0;
};

// Read-only mmap'ed view over a generated dictionary file.
class Dictionary {
public:
    Dictionary() = default;
    ~Dictionary();
    Dictionary(const Dictionary&) = delete;
    Dictionary& operator=(const Dictionary&) = delete;

    bool open(const std::string& path);
    void close();
    bool is_open() const { return data_ != nullptr; }
    std::size_t entry_count() const { return count_; }

    // All entries whose code == `code`, ordered by frequency descending.
    std::vector<DictCandidate> exact(std::string_view code, std::size_t limit) const;

    // Same lookup as exact(), written into caller-provided storage as
    // borrowed views. Returns the number of rows written (at most
    // min(limit, capacity)); no heap allocation or string copy per row.
    // The direct-mapped cache hit path is inline because sentence
    // composition issues millions of these lookups per fuzzy keystroke.
    __attribute__((always_inline)) inline std::size_t exact_views(
        std::string_view code, std::size_t limit, DictCandidateView* out,
        std::size_t capacity) const {
        if (!is_open() || code.empty() || limit == 0 || !out || capacity == 0) {
            return 0;
        }
        const std::size_t max_count = std::min(limit, capacity);
        const std::size_t len = code.size();
        if (len <= kExactCacheCodeBytes && !exact_index_cache_.empty()) {
            const std::uint64_t hash =
                hash_code_bytes_inline(code.data(), len);
            const std::size_t slot_index =
                static_cast<std::size_t>(hash) & (kExactCacheSlots - 1);
            const ExactCacheSlot& slot = exact_index_cache_[slot_index];
            if (exact_cache_len(slot.meta) == len &&
                cache_words_equal_inline(
                    reinterpret_cast<const char*>(&slot.code0), code.data(),
                    len)) {
                const std::uint32_t meta = slot.meta;
                if ((meta & kMetaFound) == 0) return 0;
                const std::size_t start = meta & kMetaIndexMask;
                if (start >= count_) return 0;
                if ((meta & kMetaRowCached) == 0) {
                    return exact_views_slow(code, max_count, out);
                }
                if ((meta & kMetaFirstValid) == 0) return 0;
                out[0] = DictCandidateView{
                    std::string_view(strings_ + slot.text_off, slot.text_len),
                    slot.freq};
                if (max_count == 1 || (meta & kMetaHasMore) == 0) return 1;
                return 1 + fill_exact_views(start + 1, code, max_count - 1,
                                            out + 1);
            }
        }
        return exact_views_slow(code, max_count, out);
    }

    // Highest-frequency entries whose code starts with `prefix`. The range is
    // contiguous because the index is sorted by code; wide prefixes use the
    // generated top-k table, and remaining prefixes are scanned in place with
    // a bounded top-N heap, so short prefixes never lose high-frequency
    // candidates to a scan cap.
    std::vector<DictCandidate> prefix(std::string_view prefix, std::size_t limit) const;

    // Same selection/order as prefix(), written into caller storage as views
    // (no per-row string or vector allocation). `capacity` should be at least
    // `limit` to guarantee the identical top-N tie selection.
    std::size_t prefix_rows(std::string_view prefix, std::size_t limit,
                            DictRowView* out, std::size_t capacity) const;

    // Longest code in the dictionary that is a prefix of `input`, plus its
    // best candidate. Used by the greedy sentence composer.
    bool longest_prefix_word(std::string_view input, std::size_t* consumed,
                             DictCandidate* out) const;

    bool has_code(std::string_view code) const;

    // True when at least one entry code starts with `prefix`. Used by mixed
    // pinyin expansion to prune combinations that cannot form a word.
    bool has_prefix(std::string_view prefix) const;

private:
    const char* data_ = nullptr;
    std::size_t size_ = 0;
    const DictEntry* entries_ = nullptr;
    const char* strings_ = nullptr;
    std::size_t count_ = 0;
    std::size_t strings_size_ = 0;
    const PrefixNode* prefix_nodes_ = nullptr;
    const std::uint32_t* prefix_top_ = nullptr;
    const char* prefix_keys_ = nullptr;
    std::size_t prefix_count_ = 0;
    std::size_t prefix_keys_size_ = 0;

    std::string code_at(const DictEntry& e) const;
    std::string text_at(const DictEntry& e) const;
    bool entry_has_code(const DictEntry& e, std::string_view code) const;
    bool entry_text_view(const DictEntry& e, std::string_view* out) const;
    std::size_t exact_views_slow(std::string_view code, std::size_t max_count,
                                 DictCandidateView* out) const;

    __attribute__((always_inline)) static inline std::uint64_t
    hash_code_bytes_inline(const char* data, std::size_t len) {
        std::uint64_t h = 0x9e3779b97f4a7c15ULL ^
                          (static_cast<std::uint64_t>(len) << 32);
        while (len >= 8) {
            std::uint64_t w = 0;
            std::memcpy(&w, data, 8);
            h ^= w;
            h *= 0xbf58476d1ce4e5b9ULL;
            h ^= h >> 29;
            data += 8;
            len -= 8;
        }
        if (len != 0) {
            std::uint64_t w = 0;
            std::memcpy(&w, data, len);
            h ^= w;
            h *= 0xbf58476d1ce4e5b9ULL;
            h ^= h >> 29;
        }
        h ^= h >> 32;
        h *= 0xd6e8feb86659fd93ULL;
        h ^= h >> 32;
        return h;
    }

    __attribute__((always_inline)) static inline bool
    cache_words_equal_inline(const char* stored, const char* data,
                             std::size_t len) {
        const std::uint64_t* words =
            reinterpret_cast<const std::uint64_t*>(stored);
        if (len <= 8) {
            std::uint64_t probe = 0;
            if (len != 0) std::memcpy(&probe, data, len);
            return words[0] == probe;
        }
        std::uint64_t lo = 0;
        std::memcpy(&lo, data, 8);
        if (words[0] != lo) return false;
        if (len <= 16) {
            std::uint64_t hi = 0;
            std::memcpy(&hi, data + len - 8, len - 8);
            return words[1] == hi;
        }
        std::uint64_t mid = 0;
        std::memcpy(&mid, data + 8, 8);
        if (words[1] != mid) return false;
        std::uint64_t hi = 0;
        std::memcpy(&hi, data + len - 8, len - 16);
        return words[2] == hi;
    }

    __attribute__((always_inline)) inline std::size_t fill_exact_views(
        std::size_t index, std::string_view code, std::size_t max_count,
        DictCandidateView* out) const {
        std::size_t written = 0;
        for (std::size_t i = index; i < count_ && written < max_count; ++i) {
            const DictEntry& e = entries_[i];
            if (written != 0) {
                const bool valid =
                    e.code_off <= strings_size_ &&
                    e.code_len <= strings_size_ - e.code_off;
                if (!valid || e.code_len != code.size() ||
                    std::memcmp(strings_ + e.code_off, code.data(),
                                code.size()) != 0) {
                    break;
                }
            }
            std::string_view text;
            if (e.text_off > strings_size_ ||
                e.text_len > strings_size_ - e.text_off) {
                if (e.text_len != 0) break;
            } else {
                text = std::string_view(strings_ + e.text_off, e.text_len);
            }
            out[written++] = DictCandidateView{text, e.freq};
        }
        return written;
    }
    // First entry with code >= key (byte-wise strcmp semantics).
    std::size_t lower_bound(std::string_view key) const;
    std::size_t lower_bound_bytes(const char* key, std::size_t key_len) const;
    // 2-letter (a-z)(a-z) bucket start offsets into the code-sorted index.
    // Exact-cache misses and prefix lookups binary-search only inside the
    // matching bucket instead of the whole dictionary.
    void build_code2_index();
    // Exact-code lower-bound memo. Sentence composition repeats the same
    // substrings across fuzzy variants and across consecutive keystrokes;
    // keeping the first matching row avoids most of the binary searches.
    // Direct-mapped slots avoid node allocation and hash-map churn on ARM.
    std::size_t first_exact_index(std::string_view code, bool* found) const;
    // Prefix table lookup; returns nullptr when the prefix is not stored.
    const PrefixNode* find_prefix_node(std::string_view prefix) const;
    // Deterministic tie order: frequency desc, code asc, text asc.
    bool entry_better(const DictEntry& a, const DictEntry& b) const;

    struct ExactCacheSlot {
        // Three zero-padded little-endian code words allow an inline key
        // comparison without chasing into the mmap'ed string blob. The 32-bit
        // meta word packs index (23 bits), code length (5 bits), and flags.
        // The cached first dictionary row lives in the same slot so a cache
        // hit touches one random cache line instead of two parallel arrays.
        std::uint64_t code0 = 0;
        std::uint64_t code1 = 0;
        std::uint64_t code2 = 0;
        std::uint32_t meta = 0;
        // First matching dictionary row, populated on the slow path so cache
        // hits avoid a random read into the 60 MB entry array. Single-row
        // codes (the common case) can answer the whole lookup from here.
        // The text is stored as an offset into the immutable mmap'ed string
        // blob (whose size is a 32-bit header field) so the slot stays 40
        // bytes instead of growing to 48 with a native pointer.
        std::int32_t freq = 0;
        std::uint32_t text_off = 0;
        std::uint16_t text_len = 0;
    };
    static_assert(sizeof(ExactCacheSlot) == 40,
                  "ExactCacheSlot layout changed");
    static constexpr std::size_t kExactCacheSlots = 16384;
    static constexpr std::size_t kExactCacheCodeBytes = 24;
    static constexpr std::uint32_t kMetaIndexMask = (1u << 23) - 1;
    static constexpr std::uint32_t kMetaLenShift = 23;
    static constexpr std::uint32_t kMetaFound = 1u << 28;
    static constexpr std::uint32_t kMetaRowCached = 1u << 29;
    static constexpr std::uint32_t kMetaFirstValid = 1u << 30;
    static constexpr std::uint32_t kMetaHasMore = 1u << 31;
    static inline std::uint32_t exact_cache_len(std::uint32_t meta) {
        return (meta >> kMetaLenShift) & 31u;
    }
    static inline std::uint32_t exact_cache_meta(std::size_t index,
                                                 std::size_t len,
                                                 bool found) {
        return static_cast<std::uint32_t>(index) |
               (static_cast<std::uint32_t>(len) << kMetaLenShift) |
               (found ? kMetaFound : 0);
    }
    mutable std::vector<ExactCacheSlot> exact_index_cache_;
    std::vector<std::uint32_t> code2_offsets_;
    // Open-addressed map from prefix key to index in prefix_nodes_, built in
    // open() so per-keystroke prefix lookups avoid a 10k-node binary search.
    std::vector<std::uint32_t> prefix_lookup_;
};

}  // namespace qingwu
