// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "bigram.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>

namespace qingwu {
namespace {

constexpr std::size_t kMissing = static_cast<std::size_t>(-1);

std::string trim(const std::string& value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const std::size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::size_t next_power_of_two(std::size_t value) {
    std::size_t capacity = 16;
    while (capacity < value) capacity <<= 1;
    return capacity;
}

bool is_single_codepoint(const std::string& text) {
    if (text.empty()) return false;
    std::size_t i = 0;
    std::size_t count = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        std::size_t length = 0;
        if (c < 0x80) {
            length = 1;
        } else if ((c & 0xe0) == 0xc0) {
            length = 2;
        } else if ((c & 0xf0) == 0xe0) {
            length = 3;
        } else if ((c & 0xf8) == 0xf0) {
            length = 4;
        }
        if (length == 0 || i + length > text.size()) return false;
        i += length;
        if (++count > 1) return false;
    }
    return count == 1;
}

}  // namespace

void BigramModel::clear() {
    pair_count_ = 0;
    bloom_.fill(0);
    next_word_bloom_.fill(0);
    previous_word_bloom_.fill(0);
    incoming_single_.clear();
    incoming_buckets_.clear();
    single_char_sources_.clear();
    single_buckets_.clear();
    buckets_.clear();
    entries_.clear();
}

void BigramModel::rehash(std::size_t capacity) {
    std::vector<std::uint32_t> next(capacity, 0);
    const std::size_t mask = capacity - 1;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        std::size_t slot = entries_[i].pair_hash & mask;
        while (next[slot] != 0) slot = (slot + 1) & mask;
        next[slot] = static_cast<std::uint32_t>(i + 1);
    }
    buckets_.swap(next);
}

bool BigramModel::load(const std::string& path) {
    clear();
    std::ifstream in(path);
    if (!in) return false;
    buckets_.assign(1024, 0);
    entries_.reserve(1024);
    std::string line;
    bool first_line = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first_line) {
            first_line = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xef &&
                static_cast<unsigned char>(line[1]) == 0xbb &&
                static_cast<unsigned char>(line[2]) == 0xbf) {
                line.erase(0, 3);
            }
        }
        const std::string stripped = trim(line);
        if (stripped.empty() || stripped.front() == '#') continue;
        const std::size_t first = stripped.find('\t');
        const std::size_t second =
            first == std::string::npos ? std::string::npos
                                       : stripped.find('\t', first + 1);
        if (first == std::string::npos || second == std::string::npos ||
            stripped.find('\t', second + 1) != std::string::npos) {
            continue;
        }
        const std::string previous = trim(stripped.substr(0, first));
        const std::string next =
            trim(stripped.substr(first + 1, second - first - 1));
        const std::string count_text = trim(stripped.substr(second + 1));
        if (previous.empty() || next.empty() || previous.size() > 512 ||
            next.size() > 512 || count_text.empty()) {
            continue;
        }
        long value = 0;
        try {
            std::size_t parsed = 0;
            value = std::stol(count_text, &parsed);
            if (parsed != count_text.size() || value <= 0 ||
                value > 1000000000L) {
                continue;
            }
        } catch (const std::exception&) {
            continue;
        }
        const double weight =
            std::log10(1.0 + static_cast<double>(value));
        const std::uint64_t previous_hash = hash_word(previous);
        const std::uint64_t next_hash = hash_word(next);
        const std::uint64_t pair_hash =
            combine_hash(previous_hash, next_hash);
        const std::size_t found =
            find_entry_hashed(previous, next, pair_hash);
        if (found != kMissing) {
            // Duplicate rows keep the larger weight, matching the old parser.
            if (weight > entries_[found].weight) {
                entries_[found].weight = weight;
            }
            continue;
        }
        // Keep a damaged or unexpectedly large file bounded; the bundled
        // table is far smaller than this, and extra rows are ignored after
        // the limit so loading stays predictable.
        if (entries_.size() >= 200000) continue;
        Entry entry;
        entry.previous = previous;
        entry.next = next;
        entry.weight = weight;
        entry.previous_hash = previous_hash;
        entry.next_hash = next_hash;
        entry.pair_hash = pair_hash;
        entries_.push_back(std::move(entry));
        bloom_insert(pair_hash);
        const std::size_t mask = buckets_.size() - 1;
        std::size_t slot = entries_.back().pair_hash & mask;
        while (buckets_[slot] != 0) slot = (slot + 1) & mask;
        buckets_[slot] = static_cast<std::uint32_t>(entries_.size());
        if ((entries_.size() + 1) * 10 >= buckets_.size() * 7) {
            rehash(buckets_.size() * 2);
        }
    }

    // Build the reverse adjacency for single-character targets and the
    // unique source table from the final (stable) entry storage.
    std::vector<std::pair<std::string_view, std::string_view>> single_pairs;
    for (const Entry& entry : entries_) {
        if (!is_single_codepoint(entry.next)) continue;
        single_pairs.emplace_back(std::string_view(entry.next),
                                  std::string_view(entry.previous));
    }
    std::sort(single_pairs.begin(), single_pairs.end());
    single_pairs.erase(std::unique(single_pairs.begin(), single_pairs.end()),
                       single_pairs.end());
    for (const auto& pair : single_pairs) {
        if (incoming_single_.empty() ||
            incoming_single_.back().next != pair.first) {
            incoming_single_.push_back(
                IncomingGroup{pair.first, {}});
        }
        incoming_single_.back().previous.push_back(pair.second);
        single_char_sources_.push_back(pair.second);
    }
    std::sort(single_char_sources_.begin(), single_char_sources_.end());
    single_char_sources_.erase(
        std::unique(single_char_sources_.begin(),
                    single_char_sources_.end()),
        single_char_sources_.end());

    incoming_buckets_.assign(
        next_power_of_two(incoming_single_.size() * 2 + 1), 0);
    const std::size_t incoming_mask = incoming_buckets_.size() - 1;
    for (std::size_t i = 0; i < incoming_single_.size(); ++i) {
        std::size_t slot =
            hash_word(incoming_single_[i].next) & incoming_mask;
        while (incoming_buckets_[slot] != 0) {
            slot = (slot + 1) & incoming_mask;
        }
        incoming_buckets_[slot] = static_cast<std::uint32_t>(i + 1);
    }
    single_buckets_.assign(
        next_power_of_two(single_char_sources_.size() * 2 + 1), 0);
    const std::size_t single_mask = single_buckets_.size() - 1;
    for (std::size_t i = 0; i < single_char_sources_.size(); ++i) {
        std::size_t slot = hash_word(single_char_sources_[i]) & single_mask;
        while (single_buckets_[slot] != 0) {
            slot = (slot + 1) & single_mask;
        }
        single_buckets_[slot] = static_cast<std::uint32_t>(i + 1);
    }
    for (const Entry& entry : entries_) {
        const std::size_t prev_bit =
            static_cast<std::size_t>(entry.previous_hash) & 511u;
        previous_word_bloom_[prev_bit >> 6] |= 1ULL << (prev_bit & 63);
        const std::size_t next_bit =
            static_cast<std::size_t>(entry.next_hash) & 1023u;
        next_word_bloom_[next_bit >> 6] |= 1ULL << (next_bit & 63);
    }
    pair_count_ = entries_.size();
    return pair_count_ > 0;
}

double BigramModel::score_hashed_slow(std::string_view previous,
                                      std::string_view next,
                                      std::uint64_t pair_hash) const {
    const std::size_t index =
        find_entry_hashed(previous, next, pair_hash);
    if (index == kMissing) return 0.0;
    return entries_[index].weight;
}

bool BigramModel::has_single_char_transition(
    const std::vector<std::string>& previous) const {
    std::vector<std::string_view> views;
    views.reserve(previous.size());
    for (const std::string& word : previous) views.emplace_back(word);
    return has_single_char_transition_views(views);
}

bool BigramModel::has_single_char_transition_views(
    const std::string_view* previous, std::size_t count) const {
    if (pair_count_ == 0 || single_buckets_.empty() || !previous) {
        return false;
    }
    const std::size_t mask = single_buckets_.size() - 1;
    for (std::size_t i = 0; i < count; ++i) {
        const std::string_view word = previous[i];
        if (word.empty()) continue;
        std::size_t slot = hash_word(word) & mask;
        for (;;) {
            const std::uint32_t stored = single_buckets_[slot];
            if (stored == 0) break;
            if (single_char_sources_[stored - 1] == word) return true;
            slot = (slot + 1) & mask;
        }
    }
    return false;
}

bool BigramModel::has_transition_from_any(
    const std::vector<std::string>& previous, std::string_view next) const {
    std::vector<std::string_view> views;
    views.reserve(previous.size());
    for (const std::string& word : previous) views.emplace_back(word);
    return has_transition_from_any_views(views, next);
}

bool BigramModel::has_transition_from_any_views(const std::string_view* previous,
                                               std::size_t count,
                                               std::string_view next) const {
    if (next.empty()) return false;
    return has_transition_from_any_views(previous, count, next,
                                         hash_word(next));
}

bool BigramModel::has_transition_from_any_views(
    const std::string_view* previous, std::size_t count, std::string_view next,
    std::uint64_t next_hash) const {
    if (pair_count_ == 0 || count == 0 || next.empty() || !previous ||
        incoming_buckets_.empty()) {
        return false;
    }
    const std::size_t mask = incoming_buckets_.size() - 1;
    std::size_t slot = next_hash & mask;
    const IncomingGroup* group = nullptr;
    for (;;) {
        const std::uint32_t stored = incoming_buckets_[slot];
        if (stored == 0) return false;
        const IncomingGroup& candidate = incoming_single_[stored - 1];
        if (candidate.next == next) {
            group = &candidate;
            break;
        }
        slot = (slot + 1) & mask;
    }
    for (std::string_view source : group->previous) {
        for (std::size_t i = 0; i < count; ++i) {
            if (source == previous[i]) return true;
        }
    }
    return false;
}

double BigramModel::score(std::string_view previous,
                          std::string_view next) const {
    if (pair_count_ == 0 || previous.empty() || next.empty()) return 0.0;
    return score_hashed(previous, hash_word(previous), next,
                        hash_word(next));
}

}  // namespace qingwu
