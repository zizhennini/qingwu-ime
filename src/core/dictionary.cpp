// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "dictionary.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <queue>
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

struct FreqGreater {
    bool operator()(const DictEntry* a, const DictEntry* b) const {
        return a->freq > b->freq;  // min-heap on frequency
    }
};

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
    if (std::memcmp(header->magic, kDictMagic, sizeof(kDictMagic)) != 0 ||
        header->version != kDictVersion ||
        header->index_bytes != header->entry_count * sizeof(DictEntry) ||
        sizeof(DictHeader) + header->index_bytes + header->strings_bytes > file_size) {
        ::munmap(mapped, file_size);
        return false;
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
    if (e.text_off > strings_size_ || e.text_len > strings_size_ - e.text_off) {
        return {};
    }
    return std::string(strings_ + e.text_off, e.text_len);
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

std::vector<DictCandidate> Dictionary::prefix(const std::string& prefix,
                                              std::size_t limit) const {
    std::vector<DictCandidate> result;
    if (!is_open() || prefix.empty() || limit == 0) return result;
    const std::size_t start = lower_bound(prefix);
    const std::size_t prefix_len = prefix.size();
    // The whole [prefix, nextPrefix) range is contiguous in the code-sorted
    // index.  Do not cap the scan: short prefixes such as "sh" or "y" span
    // 45k-65k rows, and a fixed cap silently dropped high-frequency words
    // ("说", "与", "子", ...) that happened to sort past the cut-off.
    // Compare in place and only materialise strings for rows that enter the
    // bounded top-N heap; that keeps even the widest range allocation-free.
    std::priority_queue<const DictEntry*, std::vector<const DictEntry*>,
                        FreqGreater>
        heap;
    for (std::size_t i = start; i < count_; ++i) {
        const DictEntry& e = entries_[i];
        if (!valid_code(e, strings_size_) || e.code_len < prefix_len ||
            std::memcmp(strings_ + e.code_off, prefix.data(), prefix_len) != 0) {
            break;
        }
        if (heap.size() < limit) {
            heap.push(&e);
        } else if (e.freq > heap.top()->freq) {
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
                  return a.text < b.text;
              });
    return result;
}

bool Dictionary::longest_prefix_word(const std::string& input, std::size_t* consumed,
                                     DictCandidate* out) const {
    if (!is_open() || input.empty()) return false;
    // Probe every prefix length from longest to shortest with an allocation-
    // free binary search.  The engine accepts up to 64 bytes of pinyin; the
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
