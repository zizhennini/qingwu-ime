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

// Word-at-a-time hash for short ASCII pinyin codes. Only the slot selection
// depends on the hash value; full byte comparison on lookup keeps the cache
// exact even if two codes collide.
std::uint64_t hash_code_bytes(const char* data, std::size_t len) {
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

void store_cache_words(char* dest, const char* data, std::size_t len) {
    std::uint64_t* words = reinterpret_cast<std::uint64_t*>(dest);
    words[0] = 0;
    words[1] = 0;
    words[2] = 0;
    if (len <= 8) {
        if (len != 0) std::memcpy(&words[0], data, len);
    } else if (len <= 16) {
        std::memcpy(&words[0], data, 8);
        std::memcpy(&words[1], data + len - 8, len - 8);
    } else {
        std::memcpy(&words[0], data, 8);
        std::memcpy(&words[1], data + 8, 8);
        std::memcpy(&words[2], data + len - 8, len - 16);
    }
}

bool cache_words_equal(const char* stored, const char* data, std::size_t len) {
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

}  // namespace

Dictionary::~Dictionary() { close(); }

void Dictionary::close() {
    std::vector<ExactCacheSlot>().swap(exact_index_cache_);
    std::vector<std::uint32_t>().swap(prefix_lookup_);
    std::vector<std::uint32_t>().swap(code2_offsets_);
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
        std::size_t capacity = 16;
        while (capacity < prefix_count_ * 2) capacity <<= 1;
        prefix_lookup_.assign(capacity, 0);
        const std::size_t mask = capacity - 1;
        for (std::size_t i = 0; i < prefix_count_; ++i) {
            const PrefixNode& node = prefix_nodes_[i];
            if (node.key_off > prefix_keys_size_ ||
                node.key_len > prefix_keys_size_ - node.key_off) {
                continue;
            }
            const std::uint64_t hash = hash_code_bytes(
                prefix_keys_ + node.key_off, node.key_len);
            std::size_t slot = static_cast<std::size_t>(hash) & mask;
            while (prefix_lookup_[slot] != 0) {
                slot = (slot + 1) & mask;
            }
            prefix_lookup_[slot] = static_cast<std::uint32_t>(i + 1);
        }
    }

    data_ = static_cast<const char*>(mapped);
    size_ = file_size;
    count_ = header->entry_count;
    strings_size_ = header->strings_bytes;
    entries_ = reinterpret_cast<const DictEntry*>(data_ + sizeof(DictHeader));
    strings_ = data_ + sizeof(DictHeader) + header->index_bytes;
    exact_index_cache_.assign(kExactCacheSlots, ExactCacheSlot{});
    build_code2_index();
    return true;
}

void Dictionary::build_code2_index() {
    code2_offsets_.clear();
    if (count_ == 0) return;
    if (count_ > 0xffffffffULL) return;
    std::vector<std::uint32_t> offsets(26u * 26u + 1u, 0);
    for (std::size_t bucket = 0; bucket < 26u * 26u; ++bucket) {
        const char prefix[2] = {
            static_cast<char>('a' + bucket / 26u),
            static_cast<char>('a' + bucket % 26u),
        };
        offsets[bucket] = static_cast<std::uint32_t>(
            lower_bound_bytes(prefix, 2));
    }
    offsets[26u * 26u] = static_cast<std::uint32_t>(count_);
    code2_offsets_.swap(offsets);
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
    if (key_len >= 2 && !code2_offsets_.empty()) {
        const unsigned char c0 = static_cast<unsigned char>(key[0]);
        const unsigned char c1 = static_cast<unsigned char>(key[1]);
        if (c0 >= 'a' && c0 <= 'z' && c1 >= 'a' && c1 <= 'z') {
            const std::size_t bucket =
                static_cast<std::size_t>(c0 - 'a') * 26u +
                static_cast<std::size_t>(c1 - 'a');
            lo = code2_offsets_[bucket];
            hi = code2_offsets_[bucket + 1];
        }
    }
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

std::size_t Dictionary::lower_bound(std::string_view key) const {
    return lower_bound_bytes(key.data(), key.size());
}

bool Dictionary::entry_has_code(const DictEntry& e,
                                std::string_view code) const {
    return valid_code(e, strings_size_) && e.code_len == code.size() &&
           std::memcmp(strings_ + e.code_off, code.data(), code.size()) == 0;
}

std::size_t Dictionary::first_exact_index(std::string_view code,
                                          bool* found) const {
    const std::size_t len = code.size();
    if (len == 0 || len > kExactCacheCodeBytes ||
        exact_index_cache_.empty()) {
        const std::size_t index = lower_bound(code);
        if (found) {
            *found = index < count_ &&
                     entry_has_code(entries_[index], code);
        }
        return index;
    }
    const std::uint64_t hash = hash_code_bytes(code.data(), len);
    ExactCacheSlot& slot =
        exact_index_cache_[static_cast<std::size_t>(hash) &
                           (kExactCacheSlots - 1)];
    const std::uint32_t meta = slot.meta;
    if (exact_cache_len(meta) == len &&
        cache_words_equal(reinterpret_cast<const char*>(&slot.code0),
                          code.data(), len)) {
        if (found) *found = (meta & kMetaFound) != 0;
        return meta & kMetaIndexMask;
    }
    const std::size_t index = lower_bound(code);
    const bool ok = index < count_ && entry_has_code(entries_[index], code);
    slot.meta = exact_cache_meta(index, len, ok);
    std::uint64_t words[3] = {0, 0, 0};
    store_cache_words(reinterpret_cast<char*>(words), code.data(), len);
    slot.code0 = words[0];
    slot.code1 = words[1];
    slot.code2 = words[2];
    if (found) *found = ok;
    return index;
}

std::vector<DictCandidate> Dictionary::exact(std::string_view code,
                                             std::size_t limit) const {
    std::vector<DictCandidate> result;
    if (!is_open() || code.empty() || limit == 0) return result;
    bool found = false;
    std::size_t i = first_exact_index(code, &found);
    if (!found || i >= count_) return result;
    // Entries with the same code are stored by frequency descending, so the
    // first `limit` rows already are the best candidates. Only reserve once a
    // match exists: sentence composition issues thousands of lookups for
    // codes that are not dictionary words, and allocating a buffer for every
    // miss was a measurable part of fuzzy-input latency.
    result.reserve(std::min<std::size_t>(limit, 32));
    for (; i < count_ && result.size() < limit; ++i) {
        const DictEntry& e = entries_[i];
        if (result.size() != 0 && !entry_has_code(e, code)) break;
        std::string text = text_at(e);
        if (text.empty() && e.text_len != 0) break;
        result.push_back(DictCandidate{std::move(text), std::string(code),
                                       e.freq});
    }
    return result;
}

std::size_t Dictionary::exact_views_slow(std::string_view code,
                                         std::size_t max_count,
                                         DictCandidateView* out) const {
    const std::size_t len = code.size();
    const bool cacheable =
        len <= kExactCacheCodeBytes && !exact_index_cache_.empty();
    ExactCacheSlot* slot = nullptr;
    bool found = false;
    std::size_t i = 0;
    if (cacheable) {
        // Inline first_exact_index() so the cache slot, hash and key store
        // are reused below to publish the first row; calling the helper and
        // re-hashing here doubled the cache work on every miss.
        const std::uint64_t hash = hash_code_bytes(code.data(), len);
        slot = &exact_index_cache_[static_cast<std::size_t>(hash) &
                                   (kExactCacheSlots - 1)];
        const std::uint32_t meta = slot->meta;
        if (exact_cache_len(meta) == len &&
            cache_words_equal(reinterpret_cast<const char*>(&slot->code0),
                              code.data(), len)) {
            found = (meta & kMetaFound) != 0;
            i = meta & kMetaIndexMask;
        } else {
            i = lower_bound(code);
            found = i < count_ && entry_has_code(entries_[i], code);
            slot->meta = exact_cache_meta(i, len, found);
            std::uint64_t words[3] = {0, 0, 0};
            store_cache_words(reinterpret_cast<char*>(words), code.data(),
                              len);
            slot->code0 = words[0];
            slot->code1 = words[1];
            slot->code2 = words[2];
        }
    } else {
        i = lower_bound(code);
        found = i < count_ && entry_has_code(entries_[i], code);
    }
    if (!found || i >= count_) return 0;
    std::size_t written = 0;
    for (std::size_t row = i; row < count_ && written < max_count; ++row) {
        const DictEntry& e = entries_[row];
        if (written != 0 && !entry_has_code(e, code)) break;
        std::string_view text;
        if (!entry_text_view(e, &text)) {
            if (e.text_len != 0) break;
            text = {};
        }
        out[written++] = DictCandidateView{text, e.freq};
    }
    if (slot != nullptr && written != 0 &&
        out[0].text.size() <= 0xffffu) {
        const bool has_more =
            i + 1 < count_ && entry_has_code(entries_[i + 1], code);
        slot->text_off = static_cast<std::uint32_t>(
            out[0].text.data() - strings_);
        slot->freq = out[0].freq;
        slot->text_len = static_cast<std::uint16_t>(out[0].text.size());
        slot->meta |= kMetaRowCached | kMetaFirstValid;
        if (has_more) slot->meta |= kMetaHasMore;
    }
    return written;
}

bool Dictionary::has_code(std::string_view code) const {
    if (!is_open() || code.empty()) return false;
    bool found = false;
    first_exact_index(code, &found);
    return found;
}

bool Dictionary::has_prefix(std::string_view prefix) const {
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
    if (!prefix_nodes_ || prefix_count_ == 0 || prefix_lookup_.empty()) {
        return nullptr;
    }
    const std::size_t mask = prefix_lookup_.size() - 1;
    std::size_t slot =
        static_cast<std::size_t>(
            hash_code_bytes(prefix.data(), prefix.size())) &
        mask;
    for (;;) {
        const std::uint32_t stored = prefix_lookup_[slot];
        if (stored == 0) return nullptr;
        const PrefixNode& node = prefix_nodes_[stored - 1];
        if (node.key_off <= prefix_keys_size_ &&
            node.key_len <= prefix_keys_size_ - node.key_off &&
            node.key_len == prefix.size() &&
            (prefix.empty() ||
             std::memcmp(prefix_keys_ + node.key_off, prefix.data(),
                         prefix.size()) == 0)) {
            return &node;
        }
        slot = (slot + 1) & mask;
    }
}

std::vector<DictCandidate> Dictionary::prefix(std::string_view prefix,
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

std::size_t Dictionary::prefix_rows(std::string_view prefix,
                                     std::size_t limit, DictRowView* out,
                                     std::size_t capacity) const {
    if (!is_open() || prefix.empty() || limit == 0 || !out || capacity == 0) {
        return 0;
    }
    const auto row_comparator = [](const DictRowView& a, const DictRowView& b) {
        if (a.freq != b.freq) return a.freq > b.freq;
        if (a.text != b.text) return a.text < b.text;
        return a.code < b.code;
    };
    const auto fill_row = [this](const DictEntry& e, std::string_view code,
                                 DictRowView* row) -> bool {
        std::string_view text;
        if (!entry_text_view(e, &text)) {
            if (e.text_len != 0) return false;
            text = {};
        }
        row->text = text;
        row->code = code;
        row->freq = e.freq;
        return true;
    };
    const std::size_t out_limit = std::min(limit, capacity);
    if (limit <= kPrefixTopK) {
        const PrefixNode* node = find_prefix_node(prefix);
        if (node) {
            const std::size_t node_index =
                static_cast<std::size_t>(node - prefix_nodes_);
            const std::uint32_t* top =
                prefix_top_ + node_index * kPrefixTopK;
            // Top entries are scattered across the multi-megabyte index by
            // frequency, so issue their cache-line fetches together before
            // materialising rows; otherwise each row stalls in sequence.
            for (std::size_t k = 0; k < out_limit; ++k) {
                const std::uint32_t index = top[k];
                if (index < count_) {
                    __builtin_prefetch(entries_ + index, 0, 1);
                }
            }
            std::size_t count = 0;
            for (std::size_t k = 0; k < out_limit; ++k) {
                const std::uint32_t index = top[k];
                if (index >= count_) continue;
                const DictEntry& e = entries_[index];
                const bool valid = valid_code(e, strings_size_);
                const std::string_view code =
                    valid ? std::string_view(strings_ + e.code_off, e.code_len)
                          : std::string_view{};
                DictRowView row;
                if (!fill_row(e, code, &row)) continue;
                out[count++] = row;
            }
            std::sort(out, out + count, row_comparator);
            return count;
        }
    }

    const std::size_t start = lower_bound(prefix);
    const std::size_t prefix_len = prefix.size();
    auto better = [this](const DictEntry* a, const DictEntry* b) {
        return entry_better(*a, *b);
    };
    // Bounded top-N heap on the stack for the usual small limits; the engine
    // asks for at most kPrefixCandidates rows, avoiding even the old small
    // vector allocation inside the heap container.
    constexpr std::size_t kStackHeap = 64;
    const DictEntry* stack_heap[kStackHeap];
    std::vector<const DictEntry*> heap_storage;
    const DictEntry** heap = stack_heap;
    if (out_limit > kStackHeap) {
        heap_storage.resize(out_limit);
        heap = heap_storage.data();
    }
    std::size_t heap_size = 0;
    for (std::size_t i = start; i < count_; ++i) {
        const DictEntry& e = entries_[i];
        if (!valid_code(e, strings_size_) || e.code_len < prefix_len ||
            std::memcmp(strings_ + e.code_off, prefix.data(), prefix_len) != 0) {
            break;
        }
        if (!entry_text_view(e, nullptr)) continue;
        if (heap_size < out_limit) {
            heap[heap_size++] = &e;
            std::push_heap(heap, heap + heap_size, better);
        } else if (better(&e, heap[0])) {
            std::pop_heap(heap, heap + heap_size, better);
            heap[heap_size - 1] = &e;
            std::push_heap(heap, heap + heap_size, better);
        }
    }
    std::size_t count = 0;
    for (std::size_t i = 0; i < heap_size; ++i) {
        const DictEntry& e = *heap[i];
        const bool valid = valid_code(e, strings_size_);
        const std::string_view code =
            valid ? std::string_view(strings_ + e.code_off, e.code_len)
                  : std::string_view{};
        DictRowView row;
        if (!fill_row(e, code, &row)) continue;
        out[count++] = row;
    }
    std::sort(out, out + count, row_comparator);
    return count;
}

bool Dictionary::longest_prefix_word(std::string_view input, std::size_t* consumed,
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
            *out = DictCandidate{std::move(text), std::string(base, len),
                                 e.freq};
        }
        return true;
    }
    return false;
}

}  // namespace qingwu
