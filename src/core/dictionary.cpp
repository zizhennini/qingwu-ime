// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "dictionary.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <queue>
#include <string_view>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace qingwu {
namespace {

int compare_code(const char* a, std::size_t alen, const char* b,
                 std::size_t blen) {
    const std::size_t n = std::min(alen, blen);
    const int cmp = n == 0 ? 0 : std::memcmp(a, b, n);
    if (cmp != 0) return cmp;
    if (alen < blen) return -1;
    if (alen > blen) return 1;
    return 0;
}

bool valid_code(const DictEntry& e, std::size_t strings_size) {
    return e.code_off <= strings_size &&
           e.code_len <= strings_size - e.code_off;
}

}  // namespace

Dictionary::~Dictionary() { close(); }

void Dictionary::close() {
    exact_index_cache_.clear();
    if (data_) {
        ::munmap(const_cast<char*>(data_), size_);
        data_ = nullptr;
    }
    entries_ = nullptr;
    strings_ = nullptr;
    count_ = 0;
    size_ = 0;
    strings_size_ = 0;
    prefix_nodes_ = nullptr;
    prefix_top_ = nullptr;
    prefix_keys_ = nullptr;
    prefix_count_ = 0;
    prefix_keys_size_ = 0;
}

bool Dictionary::open(const std::string& path) {
    close();
    int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat st {};
    if (::fstat(fd, &st) != 0 || st.st_size < static_cast<off_t>(sizeof(DictHeader))) {
        ::close(fd);
        return false;
    }
    const std::size_t file_size = static_cast<std::size_t>(st.st_size);
    void* mapped = ::mmap(nullptr, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (mapped == MAP_FAILED) return false;
    ::madvise(mapped, file_size, MADV_WILLNEED);

    exact_index_cache_.clear();
    const auto* header = static_cast<const DictHeader*>(mapped);
    const std::size_t base_size =
        sizeof(DictHeader) + static_cast<std::size_t>(header->index_bytes) +
        static_cast<std::size_t>(header->strings_bytes);
    if (std::memcmp(header->magic, kDictMagic, sizeof(kDictMagic)) != 0 ||
        header->version != kDictVersion ||
        header->index_bytes != header->entry_count * sizeof(DictEntry) ||
        base_size > file_size) {
        ::munmap(mapped, file_size);
        return false;
    }

    const std::size_t prefix_count = header->prefix_count;
    const std::size_t prefix_bytes = header->prefix_bytes;
    const std::size_t prefix_off = (base_size + 7u) & ~std::size_t(7u);
    if (prefix_count == 0) {
        if (prefix_bytes != 0) {
            ::munmap(mapped, file_size);
            return false;
        }
    } else {
        if (prefix_count > header->entry_count || prefix_off > file_size ||
            prefix_bytes > file_size - prefix_off) {
            ::munmap(mapped, file_size);
            return false;
        }
        const std::uint64_t nodes_bytes =
            static_cast<std::uint64_t>(prefix_count) * sizeof(PrefixNode);
        const std::uint64_t top_bytes = static_cast<std::uint64_t>(prefix_count) *
                                        kPrefixTopK * sizeof(std::uint32_t);
        if (nodes_bytes + top_bytes > prefix_bytes) {
            ::munmap(mapped, file_size);
            return false;
        }
        const char* prefix = static_cast<const char*>(mapped) + prefix_off;
        prefix_nodes_ = reinterpret_cast<const PrefixNode*>(prefix);
        prefix_top_ = reinterpret_cast<const std::uint32_t*>(prefix + nodes_bytes);
        prefix_keys_ = prefix + nodes_bytes + top_bytes;
        prefix_keys_size_ = prefix_bytes - nodes_bytes - top_bytes;
        prefix_count_ = prefix_count;
    }

    data_ = static_cast<const char*>(mapped);
    size_ = file_size;
    count_ = header->entry_count;
    strings_size_ = header->strings_bytes;
    entries_ = reinterpret_cast<const DictEntry*>(data_ + sizeof(DictHeader));
    strings_ = data_ + sizeof(DictHeader) + header->index_bytes;
    return true;
}

std::string Dictionary::code_at(const DictEntry& e) const {
    // Validate against the string blob before doing pointer arithmetic: a
    // truncated/corrupt file must not turn into an out-of-bounds read.
    if (!valid_code(e, strings_size_)) return {};
    return std::string(strings_ + e.code_off, e.code_len);
}

std::string Dictionary::text_at(const DictEntry& e) const {
    std::string_view view;
    if (!entry_text_view(e, &view)) return {};
    return std::string(view);
}

bool Dictionary::entry_text_view(const DictEntry& e,
                                 std::string_view* out) const {
    if (e.text_off > strings_size_ || e.text_len > strings_size_ - e.text_off) {
        return false;
    }
    if (out) *out = std::string_view(strings_ + e.text_off, e.text_len);
    return true;
}

bool Dictionary::entry_better(const DictEntry& a, const DictEntry& b) const {
    if (a.freq != b.freq) return a.freq > b.freq;
    // Ties prefer the lexicographically earliest code, matching the scan
    // order of the full-range fallback (the index is code-sorted).
    const int code_cmp = compare_code(strings_ + a.code_off, a.code_len,
                                      strings_ + b.code_off, b.code_len);
    if (code_cmp != 0) return code_cmp < 0;
    std::string_view at;
    std::string_view bt;
    if (!entry_text_view(a, &at) || !entry_text_view(b, &bt)) {
        return entry_text_view(a, &at);
    }
    return at.compare(bt) < 0;
}

std::size_t Dictionary::lower_bound_bytes(const char* key,
                                          std::size_t key_len) const {
    std::size_t lo = 0, hi = count_;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        const DictEntry& e = entries_[mid];
        // Bound-checked in-place comparison: this runs O(log n) times per
        // keystroke and must not allocate a std::string for the code.
        const int cmp = valid_code(e, strings_size_)
                            ? compare_code(strings_ + e.code_off, e.code_len,
                                           key, key_len)
                            : -1;
        if (cmp < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

std::size_t Dictionary::lower_bound(const std::string& key) const {
    return lower_bound_bytes(key.data(), key.size());
}

bool Dictionary::entry_has_code(const DictEntry& e,
                                const std::string& code) const {
    return valid_code(e, strings_size_) && e.code_len == code.size() &&
           std::memcmp(strings_ + e.code_off, code.data(), code.size()) == 0;
}

std::size_t Dictionary::first_exact_index(const std::string& code) const {
    const auto found = exact_index_cache_.find(code);
    if (found != exact_index_cache_.end()) return found->second;
    const std::size_t index = lower_bound(code);
    // Keep the hot lookup memo bounded. Clearing wholesale is cheap, rare,
    // and cannot affect results: a miss simply re-runs the binary search.
    constexpr std::size_t kMaxExactCacheEntries = 4096;
    if (exact_index_cache_.size() >= kMaxExactCacheEntries) {
        exact_index_cache_.clear();
    }
    if (index <= UINT32_MAX) {
        exact_index_cache_.emplace(code, static_cast<std::uint32_t>(index));
    }
    return index;
}

std::vector<DictCandidate> Dictionary::exact(const std::string& code,
                                             std::size_t limit) const {
    std::vector<DictCandidate> result;
    if (!is_open() || code.empty() || limit == 0) return result;
    std::size_t i = first_exact_index(code);
    if (i >= count_ || !entry_has_code(entries_[i], code)) return result;
    // Entries with the same code are stored by frequency descending, so the
    // first `limit` rows already are the best candidates. Only reserve once a
    // match exists: sentence composition issues thousands of lookups for
    // codes that are not dictionary words, and allocating a buffer for every
    // miss was a measurable part of fuzzy-input latency.
    result.reserve(std::min<std::size_t>(limit, 32));
    for (; i < count_ && result.size() < limit; ++i) {
        const DictEntry& e = entries_[i];
        if (!entry_has_code(e, code)) break;
        std::string text = text_at(e);
        if (text.empty() && e.text_len != 0) break;
        result.push_back(DictCandidate{std::move(text), code, e.freq});
    }
    return result;
}

bool Dictionary::has_code(const std::string& code) const {
    if (!is_open() || code.empty()) return false;
    const std::size_t i = first_exact_index(code);
    return i < count_ && entry_has_code(entries_[i], code);
}

bool Dictionary::has_prefix(const std::string& prefix) const {
    if (!is_open() || prefix.empty()) return false;
    const std::size_t i = lower_bound(prefix);
    if (i >= count_) return false;
    const DictEntry& e = entries_[i];
    return valid_code(e, strings_size_) && e.code_len >= prefix.size() &&
           std::memcmp(strings_ + e.code_off, prefix.data(),
                       prefix.size()) == 0;
}

const PrefixNode* Dictionary::find_prefix_node(
    std::string_view prefix) const {
    if (!prefix_nodes_ || prefix_count_ == 0) return nullptr;
    std::size_t lo = 0, hi = prefix_count_;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        const PrefixNode& node = prefix_nodes_[mid];
        if (node.key_off > prefix_keys_size_ ||
            node.key_len > prefix_keys_size_ - node.key_off) {
            return nullptr;
        }
        const char* key = prefix_keys_ + node.key_off;
        const std::size_t n = std::min<std::size_t>(prefix.size(), node.key_len);
        int cmp = n == 0 ? 0 : std::memcmp(key, prefix.data(), n);
        if (cmp == 0) {
            if (node.key_len < prefix.size()) {
                cmp = -1;
            } else if (node.key_len > prefix.size()) {
                cmp = 1;
            }
        }
        if (cmp < 0) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo >= prefix_count_) return nullptr;
    const PrefixNode& node = prefix_nodes_[lo];
    if (node.key_off > prefix_keys_size_ ||
        node.key_len > prefix_keys_size_ - node.key_off ||
        node.key_len != prefix.size() ||
        (prefix.size() != 0 &&
         std::memcmp(prefix_keys_ + node.key_off, prefix.data(),
                     prefix.size()) != 0)) {
        return nullptr;
    }
    return &node;
}

std::vector<DictCandidate> Dictionary::prefix(const std::string& prefix,
                                              std::size_t limit) const {
    std::vector<DictCandidate> result;
    if (!is_open() || prefix.empty() || limit == 0) return result;

    // Wide prefixes have a precomputed top-k list; materialising eight rows
    // from the index avoids scanning tens of thousands of entries on the
    // first keystrokes of common syllables. Prefixes absent from the table
    // have a small range (below the generator threshold) and use the scan.
    if (limit <= kPrefixTopK) {
        const PrefixNode* node = find_prefix_node(prefix);
        if (node) {
            const std::size_t node_index =
                static_cast<std::size_t>(node - prefix_nodes_);
            const std::uint32_t* top =
                prefix_top_ + node_index * kPrefixTopK;
            result.reserve(limit);
            for (std::size_t k = 0; k < limit; ++k) {
                const std::uint32_t index = top[k];
                if (index >= count_) continue;
                const DictEntry& e = entries_[index];
                std::string text = text_at(e);
                if (text.empty() && e.text_len != 0) continue;
                result.push_back(DictCandidate{
                    std::move(text), code_at(e), e.freq});
            }
            std::sort(result.begin(), result.end(),
                      [](const DictCandidate& a, const DictCandidate& b) {
                          if (a.freq != b.freq) return a.freq > b.freq;
                          if (a.text != b.text) return a.text < b.text;
                          return a.code < b.code;
                      });
            return result;
        }
    }

    const std::size_t start = lower_bound(prefix);
    const std::size_t prefix_len = prefix.size();
    // The whole [prefix, nextPrefix) range is contiguous in the code-sorted
    // index. Do not cap the scan: short prefixes such as "sh" or "y" span
    // 45k-100k rows, and a fixed cap silently dropped high-frequency words
    // ("说", "与", "子", ...) that happened to sort past the cut-off. Compare
    // in place and only materialise strings for rows that enter the bounded
    // top-N heap; that keeps even the widest fallback allocation-free.
    auto better = [this](const DictEntry* a, const DictEntry* b) {
        return entry_better(*a, *b);
    };
    std::priority_queue<const DictEntry*, std::vector<const DictEntry*>,
                        decltype(better)>
        heap(better);
    for (std::size_t i = start; i < count_; ++i) {
        const DictEntry& e = entries_[i];
        if (!valid_code(e, strings_size_) || e.code_len < prefix_len ||
            std::memcmp(strings_ + e.code_off, prefix.data(), prefix_len) != 0) {
            break;
        }
        if (!entry_text_view(e, nullptr)) continue;
        if (heap.size() < limit) {
            heap.push(&e);
        } else if (better(&e, heap.top())) {
            heap.pop();
            heap.push(&e);
        }
    }
    result.reserve(heap.size());
    while (!heap.empty()) {
        const DictEntry* e = heap.top();
        heap.pop();
        std::string text = text_at(*e);
        if (text.empty() && e->text_len != 0) continue;
        result.push_back(DictCandidate{std::move(text), code_at(*e), e->freq});
    }
    std::sort(result.begin(), result.end(),
              [](const DictCandidate& a, const DictCandidate& b) {
                  if (a.freq != b.freq) return a.freq > b.freq;
                  if (a.text != b.text) return a.text < b.text;
                  return a.code < b.code;
              });
    return result;
}

bool Dictionary::longest_prefix_word(const std::string& input, std::size_t* consumed,
                                     DictCandidate* out) const {
    if (!is_open() || input.empty()) return false;
    // Probe every prefix length from longest to shortest with an allocation-
    // free binary search. The engine accepts up to 64 bytes of pinyin; the
    // old 24-byte limit missed 25-64-byte codes such as the 29-byte
    // quanmianjianshexiaokangshehui (全面建设小康社会).
    const char* base = input.data();
    const std::size_t max_len = input.size();
    for (std::size_t len = max_len; len > 0; --len) {
        const std::size_t i = lower_bound_bytes(base, len);
        if (i >= count_) continue;
        const DictEntry& e = entries_[i];
        if (!valid_code(e, strings_size_) || e.code_len != len ||
            std::memcmp(strings_ + e.code_off, base, len) != 0) {
            continue;
        }
        std::string text = text_at(e);
        if (text.empty() && e.text_len != 0) continue;
        if (consumed) *consumed = len;
        if (out) {
            const std::string code(base, len);
            *out = DictCandidate{std::move(text), code, e.freq};
        }
        return true;
    }
    return false;
}

}  // namespace qingwu
