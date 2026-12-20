// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Lightweight offline word-bigram model used to rerank sentence composition.
// The data file is a small, human-readable TSV of common word transitions
// (<prev><TAB><next><TAB><count>); a missing or malformed file simply leaves
// the model empty, so ranking falls back to the unigram scorer unchanged.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace qingwu {

class BigramModel {
public:
    bool load(const std::string& path);
    void clear();
    bool empty() const { return pair_count_ == 0; }
    std::size_t size() const { return pair_count_; }

    // Transition weight as a positive log count, or 0 when the pair is not
    // present. Word tokens never contain the unit-separator byte.
    double score(const std::string& previous, const std::string& next) const;

private:
    std::unordered_map<std::string,
                       std::unordered_map<std::string, std::int32_t>>
        counts_;
    std::size_t pair_count_ = 0;
};

}  // namespace qingwu
