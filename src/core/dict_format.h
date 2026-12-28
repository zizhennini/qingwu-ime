// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// On-disk format of the runtime dictionary. Fixed-width little-endian PODs only:
// the file is mmap'ed read-only and never byte-swapped, so the generator
// (scripts/build_dictionary.py) must run on a little-endian host.
//
// Layout (version 2):
//   [0, 32)                  DictHeader
//   [32, 32+index_bytes)     DictEntry[entry_count], sorted by (code, freq desc, text)
//   [.., +strings_bytes)     string blob (codes shared per entry, texts)
//   pad to 8-byte alignment
//   prefix section (prefix_bytes):
//     PrefixNode[prefix_count]
//     uint32_t top[prefix_count * kPrefixTopK]
//     key bytes (referenced by PrefixNode::key_off / key_len)
//
// The prefix index stores the top-k highest-frequency entries for every
// prefix whose entry range exceeds kPrefixHeavyThreshold, in lexicographic
// prefix order. Short prefixes such as "s", "sh" or "zhong" otherwise scan
// tens of thousands of rows on every keystroke; looking up the precomputed
// list keeps those queries fast. Prefixes absent from the table have a tiny
// range and still use the in-place scan fallback.
#pragma once

#include <cstdint>

namespace qingwu {

inline constexpr char kDictMagic[8] = {'Q', 'W', 'D', 'I', 'C', 'T', '0', '2'};
inline constexpr std::uint32_t kDictVersion = 2;

struct DictHeader {
    char magic[8];
    std::uint32_t version;
    std::uint32_t entry_count;
    std::uint32_t index_bytes;
    std::uint32_t strings_bytes;
    std::uint32_t prefix_count;
    std::uint32_t prefix_bytes;
};

// Sorted by (code ascending, frequency descending, text ascending). Entries
// sharing a code also share the same code_off/code_len, so code strings are
// stored once.
struct DictEntry {
    std::uint32_t code_off;
    std::uint32_t text_off;
    std::int32_t freq;
    std::uint16_t code_len;
    std::uint16_t text_len;
};

// Keep in sync with scripts/build_dictionary.py (PREFIX_TOP_K and
// PREFIX_HEAVY_THRESHOLD). Every stored node has a range larger than the
// threshold, which is greater than kPrefixTopK, so each node has exactly
// kPrefixTopK entry indices.
inline constexpr std::uint32_t kPrefixTopK = 16;
inline constexpr std::uint32_t kPrefixHeavyThreshold = 128;

struct PrefixNode {
    std::uint32_t key_off;  // offset into the prefix key blob
    std::uint16_t key_len;
    std::uint16_t reserved;
};

static_assert(sizeof(DictHeader) == 32, "DictHeader layout changed");
static_assert(sizeof(DictEntry) == 16, "DictEntry layout changed");
static_assert(sizeof(PrefixNode) == 8, "PrefixNode layout changed");

}  // namespace qingwu
