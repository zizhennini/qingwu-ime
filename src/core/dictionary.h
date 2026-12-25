// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "dict_format.h"

namespace qingwu {

struct DictCandidate {
    std::string text;
    std::string code;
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
    std::vector<DictCandidate> exact(const std::string& code, std::size_t limit) const;

    // Highest-frequency entries whose code starts with `prefix`. The range is
    // contiguous because the index is sorted by code; the full range is
    // scanned in place with a bounded top-N heap, so short prefixes never lose
    // high-frequency candidates to a scan cap.
    std::vector<DictCandidate> prefix(const std::string& prefix, std::size_t limit) const;

    // Longest code in the dictionary that is a prefix of `input`, plus its
    // best candidate. Used by the greedy sentence composer.
    bool longest_prefix_word(const std::string& input, std::size_t* consumed,
                             DictCandidate* out) const;

    bool has_code(const std::string& code) const;

    // True when at least one entry code starts with `prefix`. Used by mixed
    // pinyin expansion to prune combinations that cannot form a word.
    bool has_prefix(const std::string& prefix) const;

private:
    const char* data_ = nullptr;
    std::size_t size_ = 0;
    const DictEntry* entries_ = nullptr;
    const char* strings_ = nullptr;
    std::size_t count_ = 0;
    std::size_t strings_size_ = 0;

    std::string code_at(const DictEntry& e) const;
    std::string text_at(const DictEntry& e) const;
    bool entry_has_code(const DictEntry& e, const std::string& code) const;
    // First entry with code >= key (byte-wise strcmp semantics).
    std::size_t lower_bound(const std::string& key) const;
    std::size_t lower_bound_bytes(const char* key, std::size_t key_len) const;
    // Exact-code lower-bound memo. Sentence composition repeats the same
    // substrings across fuzzy variants and across consecutive keystrokes;
    // keeping the first matching row avoids most of the binary searches.
    std::size_t first_exact_index(const std::string& code) const;

    mutable std::unordered_map<std::string, std::uint32_t> exact_index_cache_;
};

}  // namespace qingwu
