// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Lightweight offline word-bigram model used to rerank sentence composition.
// The data file is a small, human-readable TSV of common word transitions
// (<prev><TAB><next><TAB><count>); a missing or malformed file simply leaves
// the model empty, so ranking falls back to the unigram scorer unchanged.
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace qingwu {

class BigramModel {
public:
    bool load(const std::string& path);
    void clear();
    bool empty() const { return pair_count_ == 0; }
    std::size_t size() const { return pair_count_; }

    // Hash of one word token, used both to index the flat transition table
    // and by the sentence composer when it caches a hypothesis' word hashes.
    // Inline because sentence composition hashes millions of candidate words
    // on ARM; the word-at-a-time mix keeps short Chinese tokens to 1-2 loads.
    __attribute__((always_inline)) static inline std::uint64_t hash_word(
        std::string_view word) {
        std::uint64_t hash =
            1469598103934665603ULL ^ static_cast<std::uint64_t>(word.size());
        const char* data = word.data();
        std::size_t len = word.size();
        while (len >= 8) {
            std::uint64_t chunk = 0;
            std::memcpy(&chunk, data, 8);
            hash ^= chunk;
            hash *= 0x9e3779b97f4a7c15ULL;
            hash ^= hash >> 32;
            data += 8;
            len -= 8;
        }
        if (len > 0) {
            std::uint64_t chunk = 0;
            std::memcpy(&chunk, data, len);
            hash ^= chunk;
            hash *= 0x9e3779b97f4a7c15ULL;
            hash ^= hash >> 32;
        }
        hash ^= hash >> 33;
        hash *= 0xff51afd7ed558ccdULL;
        hash ^= hash >> 33;
        return hash;
    }

    // Transition weight as a positive log count, or 0 when the pair is not
    // present. Word tokens never contain the unit-separator byte.
    double score(std::string_view previous, std::string_view next) const;
    // Cheap per-word Bloom prechecks matching the ones inside score_hashed().
    // Sentence composition hoists them out of its inner loops: when a word
    // cannot be a table target (most candidate words) the whole transition
    // calculation is skipped for every beam base at once.
    __attribute__((always_inline)) inline bool may_transition_to(
        std::uint64_t next_hash) const {
        if (pair_count_ == 0) return false;
        const std::size_t bit = static_cast<std::size_t>(next_hash) & 1023u;
        return (next_word_bloom_[bit >> 6] & (1ULL << (bit & 63))) != 0;
    }
    __attribute__((always_inline)) inline bool may_transition_from(
        std::uint64_t previous_hash) const {
        if (pair_count_ == 0) return false;
        const std::size_t bit =
            static_cast<std::size_t>(previous_hash) & 511u;
        return (previous_word_bloom_[bit >> 6] & (1ULL << (bit & 63))) != 0;
    }
    // Same lookup with caller-supplied word hashes. Sentence composition
    // evaluates many candidate transitions per state; reusing the hashes of
    // words already stored on hypotheses and hits avoids re-hashing them.
    __attribute__((always_inline)) inline double score_hashed(
        std::string_view previous, std::uint64_t previous_hash,
        std::string_view next, std::uint64_t next_hash) const {
        if (pair_count_ == 0 || previous.empty() || next.empty()) return 0.0;
        // The bundled table has only ~120 source and ~250 target words. A
        // one-bit Bloom check per word rejects most candidate transitions
        // with two L1 loads, before the combine mix and pair Bloom filter.
        const std::size_t previous_bit =
            static_cast<std::size_t>(previous_hash) & 511u;
        if ((previous_word_bloom_[previous_bit >> 6] &
             (1ULL << (previous_bit & 63))) == 0) {
            return 0.0;
        }
        const std::size_t next_bit =
            static_cast<std::size_t>(next_hash) & 1023u;
        if ((next_word_bloom_[next_bit >> 6] &
             (1ULL << (next_bit & 63))) == 0) {
            return 0.0;
        }
        return score_hashed_prechecked(previous, previous_hash, next,
                                       next_hash);
    }
    // Same result as score_hashed() when callers already know both one-bit
    // word Bloom tests passed (e.g. sentence composition hoists the source
    // check onto each beam base and the target check onto each hit). Only the
    // pair Bloom filter and the entry lookup remain.
    __attribute__((always_inline)) inline double score_hashed_prechecked(
        std::string_view previous, std::uint64_t previous_hash,
        std::string_view next, std::uint64_t next_hash) const {
        if (pair_count_ == 0 || previous.empty() || next.empty()) return 0.0;
        const std::uint64_t pair_hash =
            combine_hash(previous_hash, next_hash);
        // Two-bit Bloom filter over the bundled ~500 pairs rejects almost
        // every absent transition before touching the entry arrays.
        if (!bloom_contains(pair_hash)) return 0.0;
        return score_hashed_slow(previous, next, pair_hash);
    }

    // True when any word in `previous` has a stored single-character pair.
    bool has_single_char_transition(
        const std::vector<std::string>& previous) const;
    bool has_single_char_transition_views(
        const std::vector<std::string_view>& previous) const {
        return has_single_char_transition_views(previous.data(),
                                                previous.size());
    }
    bool has_single_char_transition_views(const std::string_view* previous,
                                          std::size_t count) const;

    // True when any word in `previous` has a stored single-character pair
    // leading to `next`.
    bool has_transition_from_any(const std::vector<std::string>& previous,
                                 std::string_view next) const;
    bool has_transition_from_any_views(
        const std::vector<std::string_view>& previous,
        std::string_view next) const {
        return has_transition_from_any_views(previous.data(), previous.size(),
                                             next);
    }
    bool has_transition_from_any_views(const std::string_view* previous,
                                       std::size_t count,
                                       std::string_view next) const;
    bool has_transition_from_any_views(const std::string_view* previous,
                                       std::size_t count, std::string_view next,
                                       std::uint64_t next_hash) const;

private:
    static constexpr std::size_t kMissing = static_cast<std::size_t>(-1);
    static constexpr std::size_t kBloomBits = 16384;
    static constexpr std::size_t kBloomBitsPerWord = 64;

    struct Entry {
        std::string previous;
        std::string next;
        double weight = 0.0;
        std::uint64_t previous_hash = 0;
        std::uint64_t next_hash = 0;
        std::uint64_t pair_hash = 0;
    };
    struct IncomingGroup {
        std::string_view next;
        std::vector<std::string_view> previous;
    };

    static inline std::uint64_t combine_hash(std::uint64_t previous_hash,
                                             std::uint64_t next_hash) {
        std::uint64_t hash =
            previous_hash ^ (next_hash * 0x9e3779b97f4a7c15ULL);
        hash ^= hash >> 33;
        hash *= 0xff51afd7ed558ccdULL;
        hash ^= hash >> 33;
        return hash;
    }
    static inline void bloom_bits(std::uint64_t pair_hash,
                                  std::size_t* first, std::size_t* second) {
        const std::uint64_t mask = kBloomBits - 1;
        *first = static_cast<std::size_t>(pair_hash & mask);
        *second = static_cast<std::size_t>((pair_hash >> 32) & mask);
    }
    inline bool bloom_contains(std::uint64_t pair_hash) const {
        std::size_t first = 0;
        std::size_t second = 0;
        bloom_bits(pair_hash, &first, &second);
        const std::uint64_t bit1 = 1ULL << (first & 63);
        const std::uint64_t bit2 = 1ULL << (second & 63);
        return (bloom_[first / kBloomBitsPerWord] & bit1) != 0 &&
               (bloom_[second / kBloomBitsPerWord] & bit2) != 0;
    }
    inline void bloom_insert(std::uint64_t pair_hash) {
        std::size_t first = 0;
        std::size_t second = 0;
        bloom_bits(pair_hash, &first, &second);
        bloom_[first / kBloomBitsPerWord] |= 1ULL << (first & 63);
        bloom_[second / kBloomBitsPerWord] |= 1ULL << (second & 63);
    }
    inline std::size_t find_entry_hashed(std::string_view previous,
                                         std::string_view next,
                                         std::uint64_t pair_hash) const {
        if (buckets_.empty() || entries_.empty()) return kMissing;
        const std::size_t mask = buckets_.size() - 1;
        std::size_t slot = static_cast<std::size_t>(pair_hash) & mask;
        for (;;) {
            const std::uint32_t stored = buckets_[slot];
            if (stored == 0) return kMissing;
            const Entry& entry = entries_[stored - 1];
            if (entry.pair_hash == pair_hash &&
                same_text(entry.previous, previous) &&
                same_text(entry.next, next)) {
                return stored - 1;
            }
            slot = (slot + 1) & mask;
        }
    }
    static inline bool same_text(std::string_view a, std::string_view b) {
        return a.size() == b.size() &&
               (a.empty() || std::memcmp(a.data(), b.data(), a.size()) == 0);
    }
    void rehash(std::size_t capacity);
    double score_hashed_slow(std::string_view previous, std::string_view next,
                             std::uint64_t pair_hash) const;

    // Flat open-addressed table keyed by (previous, next). The bundled table
    // is only a few hundred pairs; probing one contiguous array avoids the
    // two-level node hash maps and per-query string hashing on ARM.
    std::vector<Entry> entries_;
    std::vector<std::uint32_t> buckets_;
    std::array<std::uint64_t, kBloomBits / kBloomBitsPerWord> bloom_{};
    std::array<std::uint64_t, 16> next_word_bloom_{};
    std::array<std::uint64_t, 8> previous_word_bloom_{};
    // Reverse adjacency for single-character targets only. Sentence
    // composition consults it solely when a single-syllable span has more
    // than the plain unigram options, so keeping the long multi-character
    // tail out keeps every keystroke scan small. The small open-addressed
    // index maps `next` to its group in O(1) without binary-search string
    // comparisons.
    std::vector<IncomingGroup> incoming_single_;
    std::vector<std::uint32_t> incoming_buckets_;
    std::vector<std::string_view> single_char_sources_;
    std::vector<std::uint32_t> single_buckets_;
    std::size_t pair_count_ = 0;
};

}  // namespace qingwu
