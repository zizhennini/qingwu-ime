// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "pinyin.h"

#include "config.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <functional>
#include <json.hpp>

namespace qingwu {
namespace {

int compare_string_view(const std::string& lhs, std::string_view rhs) {
    const std::size_t n = std::min(lhs.size(), rhs.size());
    const int cmp = n == 0 ? 0 : std::memcmp(lhs.data(), rhs.data(), n);
    if (cmp != 0) return cmp;
    if (lhs.size() < rhs.size()) return -1;
    if (lhs.size() > rhs.size()) return 1;
    return 0;
}

struct ViewList {
    std::array<std::string_view, 2> items{};
    std::size_t size = 0;
};

void append_unique_view(ViewList& values, std::string_view value) {
    for (std::size_t i = 0; i < values.size; ++i) {
        if (values.items[i] == value) return;
    }
    if (values.size < values.items.size()) {
        values.items[values.size++] = value;
    }
}

struct SyllablePartsView {
    std::string_view initial;
    std::string_view final;
};

// Split a complete syllable or unfinished tail at its initial. Longer
// initials must be tried first so "zho" is zh + o, never z + ho.
SyllablePartsView split_initial_final(std::string_view piece) {
    static constexpr std::string_view kInitials[] = {
        "zh", "ch", "sh", "b",  "p", "m", "f", "d", "t", "n", "l", "g",
        "k",  "h",  "j",  "q",  "x", "r", "z", "c", "s", "y", "w",
    };
    for (std::string_view initial : kInitials) {
        if (piece.size() >= initial.size() &&
            piece.compare(0, initial.size(), initial) == 0) {
            return {initial, piece.substr(initial.size())};
        }
    }
    return {{}, piece};
}

ViewList fuzzy_initial_variants(std::string_view initial,
                                std::uint32_t mask) {
    ViewList variants;
    append_unique_view(variants, initial);
    if (initial.empty()) return variants;
    auto swap_initial = [&](std::string_view from, std::string_view to) {
        if (initial == from) {
            append_unique_view(variants, to);
        } else if (initial == to) {
            append_unique_view(variants, from);
        }
    };
    if (mask & kFuzzyZZh) swap_initial("zh", "z");
    if (mask & kFuzzyCCh) swap_initial("ch", "c");
    if (mask & kFuzzySSh) swap_initial("sh", "s");
    if (mask & kFuzzyNL) swap_initial("n", "l");
    if (mask & kFuzzyFH) swap_initial("f", "h");
    return variants;
}

// Final rules match the whole final, so an/ang never touches ian/iang or
// uan/uang, and jiang stays jiang unless ian/iang is enabled.
ViewList fuzzy_final_variants(std::string_view final, std::uint32_t mask) {
    ViewList variants;
    append_unique_view(variants, final);
    if (final.empty()) return variants;
    auto swap_final = [&](std::string_view from, std::string_view to) {
        if (final == from) {
            append_unique_view(variants, to);
        } else if (final == to) {
            append_unique_view(variants, from);
        }
    };
    if (mask & kFuzzyAnAng) swap_final("an", "ang");
    if (mask & kFuzzyEnEng) swap_final("en", "eng");
    if (mask & kFuzzyInIng) swap_final("in", "ing");
    if (mask & kFuzzyIanIang) swap_final("ian", "iang");
    if (mask & kFuzzyUanUang) swap_final("uan", "uang");
    return variants;
}

}  // namespace

bool PinyinTable::load(const std::string& path) {
    by_initial_ = {};
    syllable_children_.clear();
    syllable_terminal_.clear();
    max_len_ = 6;
    std::ifstream in(path);
    if (!in) return false;
    struct BuildNode {
        std::array<int, 26> child;
        bool terminal = false;
        BuildNode() { child.fill(-1); }
    };
    std::vector<BuildNode> build(1);
    bool has_any = false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line.size() > 7) continue;
        bool valid = true;
        for (char ch : line) {
            if (ch < 'a' || ch > 'z') {
                valid = false;
                break;
            }
        }
        if (!valid) continue;
        max_len_ = std::max(max_len_, line.size());
        by_initial_[static_cast<std::size_t>(line[0] - 'a')].push_back(line);
        int node = 0;
        for (char ch : line) {
            const int letter = ch - 'a';
            int next = build[node].child[static_cast<std::size_t>(letter)];
            if (next < 0) {
                next = static_cast<int>(build.size());
                build[node].child[static_cast<std::size_t>(letter)] = next;
                build.emplace_back();
            }
            node = next;
        }
        build[node].terminal = true;
        has_any = true;
    }
    for (auto& list : by_initial_) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }
    if (!has_any) return false;
    if (build.size() > 65535) return false;
    syllable_children_.assign(build.size() * 26, 0);
    syllable_terminal_.resize(build.size(), 0);
    for (std::size_t i = 0; i < build.size(); ++i) {
        syllable_terminal_[i] = build[i].terminal ? 1 : 0;
        for (std::size_t c = 0; c < 26; ++c) {
            if (build[i].child[c] >= 0) {
                syllable_children_[i * 26 + c] =
                    static_cast<std::uint16_t>(build[i].child[c] + 1);
            }
        }
    }
    return true;
}

bool PinyinTable::is_syllable_bytes(const char* data, std::size_t len) const {
    if (len == 0 || len > max_len_ || syllable_children_.empty()) return false;
    return (syllable_length_mask(data, len) &
            static_cast<std::uint16_t>(1u << len)) != 0;
}

bool PinyinTable::is_pinyin_prefix(std::string_view input) const {
    if (input.empty()) return false;
    constexpr std::size_t kStackMax = 128;
    int stack_counts[kStackMax + 1];
    std::vector<int> heap_counts;
    int* counts = stack_counts;
    if (input.size() + 1 > kStackMax + 1) {
        heap_counts.resize(input.size() + 1);
        counts = heap_counts.data();
    }
    if (!min_syllable_counts_into(input, counts, input.size() + 1)) {
        return false;
    }
    return is_pinyin_prefix_with_counts(input, counts);
}

bool PinyinTable::is_pinyin_prefix_with_counts(std::string_view input,
                                                const int* counts) const {
    if (input.empty() || !counts || syllable_children_.empty()) return false;
    const std::size_t n = input.size();
    if (counts[n] >= 0) return true;
    // Check whether a reachable complete-syllable boundary is followed by a
    // proper prefix of a syllable ("xian" + "z", "zhong" + "g"). Walking the
    // syllable trie once per reachable boundary is equivalent to the sorted
    // syllables_starting_with() lower-bound probe without the comparisons.
    const char* base = input.data();
    for (std::size_t pos = 0; pos < n; ++pos) {
        if (counts[pos] < 0) continue;
        const std::size_t remain = n - pos;
        if (remain > max_len_) continue;
        std::uint32_t node = 0;
        bool prefix = true;
        for (std::size_t k = 0; k < remain; ++k) {
            const unsigned char ch =
                static_cast<unsigned char>(base[pos + k]);
            if (ch < 'a' || ch > 'z') {
                prefix = false;
                break;
            }
            const std::uint16_t next =
                syllable_children_[node * 26 + (ch - 'a')];
            if (next == 0) {
                prefix = false;
                break;
            }
            node = static_cast<std::uint32_t>(next - 1);
        }
        if (prefix) return true;
    }
    return false;
}

std::size_t PinyinTable::split_views(std::string_view input,
                                      std::string_view* out,
                                      std::size_t capacity) const {
    const std::size_t n = input.size();
    if (n == 0) return 0;
    if (!out || capacity < n) return 0;
    // choice[end] = length of the last syllable on the best (fewest pieces)
    // segmentation reaching `end`, or -1 while `end` is unreachable.
    constexpr std::size_t kStackMax = 128;
    int stack_choice[kStackMax + 1];
    int stack_parts[kStackMax + 1];
    std::vector<int> heap_choice;
    std::vector<int> heap_parts;
    int* choice = stack_choice;
    int* parts = stack_parts;
    if (n + 1 > kStackMax + 1) {
        heap_choice.assign(n + 1, -1);
        heap_parts.assign(n + 1, 0);
        choice = heap_choice.data();
        parts = heap_parts.data();
    } else {
        std::fill(choice, choice + n + 1, -1);
        std::fill(parts, parts + n + 1, 0);
    }
    choice[0] = 0;
    parts[0] = 0;
    const char* base = input.data();
    for (std::size_t i = 0; i < n; ++i) {
        if (choice[i] < 0) continue;
        const std::uint16_t lengths = syllable_length_mask(base + i, n - i);
        for (std::uint16_t bits = lengths; bits != 0;
             bits &= static_cast<std::uint16_t>(bits - 1)) {
            const std::size_t len = static_cast<std::size_t>(
                __builtin_ctz(static_cast<unsigned>(bits)));
            if (choice[i + len] < 0 || parts[i] + 1 < parts[i + len]) {
                choice[i + len] = static_cast<int>(len);
                parts[i + len] = parts[i] + 1;
            }
        }
    }
    // A trailing partial syllable ("nih", "zhongg") cannot be matched, but
    // the complete syllables before it still should be: walk back from the
    // longest reachable prefix, then keep the unfinished suffix as one piece.
    std::size_t end = n;
    while (end > 0 && choice[end] < 0) --end;
    if (end == 0) {
        out[0] = input;
        return 1;
    }
    std::size_t count = 0;
    for (std::size_t i = end; i > 0;) {
        const int len = choice[i];
        if (len <= 0) {
            out[0] = input;
            return 1;
        }
        out[count++] =
            input.substr(i - static_cast<std::size_t>(len),
                         static_cast<std::size_t>(len));
        i -= static_cast<std::size_t>(len);
    }
    std::reverse(out, out + count);
    if (end < n) out[count++] = input.substr(end);
    return count;
}

std::vector<std::string> PinyinTable::split(std::string_view input) const {
    const std::size_t n = input.size();
    if (n == 0) return {};
    constexpr std::size_t kStackMax = 128;
    if (n <= kStackMax) {
        std::string_view stack_pieces[kStackMax];
        const std::size_t count = split_views(input, stack_pieces, kStackMax);
        std::vector<std::string> result;
        result.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            result.emplace_back(stack_pieces[i]);
        }
        return result;
    }
    std::vector<std::string_view> pieces(n);
    const std::size_t count = split_views(input, pieces.data(), pieces.size());
    pieces.resize(count);
    std::vector<std::string> result;
    result.reserve(count);
    for (std::string_view piece : pieces) result.emplace_back(piece);
    return result;
}

bool PinyinTable::min_syllable_counts_into(std::string_view input, int* out,
                                           std::size_t capacity) const {
    const std::size_t n = input.size();
    if (!out || capacity < n + 1) return false;
    std::fill(out, out + n + 1, -1);
    if (n == 0) return true;
    out[0] = 0;
    const char* base = input.data();
    for (std::size_t i = 0; i < n; ++i) {
        if (out[i] < 0) continue;
        const std::uint16_t lengths = syllable_length_mask(base + i, n - i);
        for (std::uint16_t bits = lengths; bits != 0;
             bits &= static_cast<std::uint16_t>(bits - 1)) {
            const std::size_t len = static_cast<std::size_t>(
                __builtin_ctz(static_cast<unsigned>(bits)));
            const int next = out[i] + 1;
            if (out[i + len] < 0 || next < out[i + len]) {
                out[i + len] = next;
            }
        }
    }
    return true;
}

std::vector<int> PinyinTable::min_syllable_counts(std::string_view input) const {
    std::vector<int> dist(input.size() + 1, -1);
    if (!min_syllable_counts_into(input, dist.data(), dist.size())) return {};
    return dist;
}

const std::vector<std::string>& PinyinTable::syllables_starting_with(
    char ch) const {
    static const std::vector<std::string> kEmpty;
    if (ch < 'a' || ch > 'z') return kEmpty;
    return by_initial_[static_cast<std::size_t>(ch - 'a')];
}

std::string PinyinTable::initials(std::string_view input) const {
    std::string out;
    constexpr std::size_t kStackMax = 64;
    if (input.size() <= kStackMax) {
        std::string_view pieces[kStackMax];
        const std::size_t count =
            split_views(input, pieces, kStackMax);
        out.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            if (!pieces[i].empty()) out.push_back(pieces[i][0]);
        }
        return out;
    }
    for (const auto& syllable : split(input)) {
        if (!syllable.empty()) out.push_back(syllable[0]);
    }
    return out;
}

void PinyinTable::fuzzy_variants_into(std::string_view input,
                                       std::uint32_t mask,
                                       FuzzyVariantBuffer& buffer) const {
    const auto finish_single = [&]() {
        buffer.current[0].assign(input.data(), input.size());
        buffer.count = 1;
    };
    buffer.count = 0;
    // Split into syllables first so each fuzzy rule applies to the right part
    // of a syllable, then take the bounded combination of per-syllable
    // alternatives ("sisi" with s/sh yields "shishi", not just one change).
    if (mask == 0 || input.empty()) {
        finish_single();
        return;
    }
    constexpr std::size_t kMaxVariants = FuzzyVariantBuffer::kMaxVariants;
    constexpr std::size_t kStackPieces = 64;
    std::string_view stack_pieces[kStackPieces];
    std::string_view* pieces = stack_pieces;
    std::size_t piece_count = 0;
    if (input.size() <= kStackPieces) {
        piece_count = split_views(input, stack_pieces, kStackPieces);
    } else {
        buffer.heap_pieces.resize(input.size());
        piece_count =
            split_views(input, buffer.heap_pieces.data(),
                        buffer.heap_pieces.size());
        pieces = buffer.heap_pieces.data();
    }
    buffer.current[0].clear();
    buffer.count = 1;
    for (std::size_t piece_index = 0; piece_index < piece_count;
         ++piece_index) {
        const std::string_view piece = pieces[piece_index];
        const bool complete =
            is_syllable_bytes(piece.data(), piece.size());
        const auto parts = split_initial_final(piece);
        const auto initials = fuzzy_initial_variants(parts.initial, mask);
        ViewList finals;
        if (complete) {
            finals = fuzzy_final_variants(parts.final, mask);
        } else {
            append_unique_view(finals, parts.final);
        }
        // Complete syllables combine initial and final variants ("zhang"
        // can become zang/zhan/zan), while an unfinished tail only applies
        // initial rules because its final is not settled yet.
        std::size_t alternative_count = 0;
        for (std::size_t i = 0; i < initials.size; ++i) {
            for (std::size_t j = 0; j < finals.size; ++j) {
                std::string& slot = buffer.alternatives[alternative_count];
                slot.assign(initials.items[i].data(),
                            initials.items[i].size());
                slot.append(finals.items[j].data(),
                            finals.items[j].size());
                bool duplicate = false;
                for (std::size_t k = 0; k < alternative_count; ++k) {
                    if (buffer.alternatives[k] == slot) {
                        duplicate = true;
                        break;
                    }
                }
                if (!duplicate) ++alternative_count;
            }
        }
        if (alternative_count == 0) {
            buffer.alternatives[0].assign(piece.data(), piece.size());
            alternative_count = 1;
        }
        std::size_t next_count = 0;
        for (std::size_t i = 0; i < buffer.count; ++i) {
            for (std::size_t j = 0; j < alternative_count; ++j) {
                if (next_count >= kMaxVariants) break;
                std::string& slot = buffer.next[next_count];
                slot.assign(buffer.current[i].data(),
                            buffer.current[i].size());
                slot.append(buffer.alternatives[j].data(),
                            buffer.alternatives[j].size());
                bool duplicate = false;
                for (std::size_t k = 0; k < next_count; ++k) {
                    if (buffer.next[k] == slot) {
                        duplicate = true;
                        break;
                    }
                }
                if (!duplicate) ++next_count;
            }
            if (next_count >= kMaxVariants) break;
        }
        buffer.current.swap(buffer.next);
        buffer.count = next_count;
    }
    if (buffer.count == 0) finish_single();
}

std::vector<std::string> PinyinTable::fuzzy_variants(std::string_view input,
                                                     std::uint32_t mask) const {
    FuzzyVariantBuffer buffer;
    fuzzy_variants_into(input, mask, buffer);
    std::vector<std::string> result;
    result.reserve(buffer.count);
    for (std::size_t i = 0; i < buffer.count; ++i) {
        result.push_back(buffer.current[i]);
    }
    return result;
}

bool ShuangpinTable::load(const std::string& schema_path) {
    clear();
    std::ifstream in(schema_path);
    if (!in) return false;
    try {
        nlohmann::json j;
        in >> j;
        const auto& speller = j.at("speller");
        // A schema value is either one key ("ang": "h") or several keys for
        // the same syllable ("ue": ["t", "v"]). Both forms occur upstream.
        auto each_key = [](const nlohmann::json& value,
                           const std::function<void(const std::string&)>& fn) {
            if (value.is_string()) {
                fn(value.get<std::string>());
            } else if (value.is_array()) {
                for (const auto& item : value) {
                    if (item.is_string()) fn(item.get<std::string>());
                }
            }
        };
        for (auto it = speller.at("initials").begin();
             it != speller.at("initials").end(); ++it) {
            each_key(it.value(), [&](const std::string& key) {
                if (key.size() == 1) initial_by_key_[key[0]] = it.key();
            });
        }
        for (auto it = speller.at("finals").begin();
             it != speller.at("finals").end(); ++it) {
            each_key(it.value(), [&](const std::string& key) {
                if (key.size() != 1) return;
                const auto inserted = final_by_key_.emplace(key[0], it.key());
                // Keep the longest final when a key maps to several.
                if (!inserted.second &&
                    it.key().size() > inserted.first->second.size()) {
                    inserted.first->second = it.key();
                }
            });
        }
        if (speller.contains("zero_initials")) {
            for (auto it = speller["zero_initials"].begin();
                 it != speller["zero_initials"].end(); ++it) {
                each_key(it.value(), [&](const std::string& keys) {
                    if (keys.size() == 2) zero_initial_[keys] = it.key();
                });
            }
        }
    } catch (const std::exception&) {
        clear();
        return false;
    }
    loaded_ = !initial_by_key_.empty() && !final_by_key_.empty();
    return loaded_;
}

void ShuangpinTable::clear() {
    initial_by_key_.clear();
    final_by_key_.clear();
    zero_initial_.clear();
    loaded_ = false;
}


std::string ShuangpinTable::convert(const std::string& keys) const {
    if (!loaded_) return keys;
    std::string out;
    std::size_t i = 0;
    for (; i + 1 < keys.size(); i += 2) {
        const char first = keys[i];
        const char second = keys[i + 1];
        auto initial = initial_by_key_.find(first);
        auto final = final_by_key_.find(second);
        const bool zero = initial == initial_by_key_.end();
        if (zero) {
            // Zero-initial syllables: the two keys encode the whole final.
            const std::string pair = keys.substr(i, 2);
            auto it = zero_initial_.find(pair);
            if (it != zero_initial_.end()) {
                out += it->second;
                continue;
            }
            if (final != final_by_key_.end()) {
                out += final->second;
                continue;
            }
            out += pair;
            continue;
        }
        if (final == final_by_key_.end()) {
            out += initial->second;
            continue;
        }
        out += initial->second + final->second;
    }
    if (i < keys.size()) out += keys.substr(i);
    return out;
}

}  // namespace qingwu
