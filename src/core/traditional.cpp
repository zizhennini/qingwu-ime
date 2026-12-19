// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
#include "traditional.h"

#include <fstream>
#include <utility>

namespace qingwu {
namespace {

constexpr std::size_t kMaxPhraseChars = 64;

std::string join_path(const std::string& dir, const std::string& name) {
    if (dir.empty()) return name;
    return dir.back() == '/' ? dir + name : dir + "/" + name;
}

std::size_t utf8_char_length(unsigned char lead) {
    if (lead < 0x80) return 1;
    if ((lead & 0xe0) == 0xc0) return 2;
    if ((lead & 0xf0) == 0xe0) return 3;
    if ((lead & 0xf8) == 0xf0) return 4;
    return 1;
}

std::size_t utf8_codepoint_count(const std::string& text) {
    std::size_t count = 0;
    for (unsigned char byte : text) {
        if ((byte & 0xc0) != 0x80) ++count;
    }
    return count;
}

bool read_table(const std::string& path,
                std::unordered_map<std::string, std::string>* table,
                std::size_t* max_chars) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos || tab == 0) continue;
        std::string key = line.substr(0, tab);
        std::string value = line.substr(tab + 1);
        const std::size_t space = value.find(' ');
        if (space != std::string::npos) value.resize(space);
        if (key.empty() || value.empty()) continue;
        if (max_chars) {
            const std::size_t chars = utf8_codepoint_count(key);
            if (chars > kMaxPhraseChars) continue;
            if (chars > *max_chars) *max_chars = chars;
        }
        table->insert_or_assign(std::move(key), std::move(value));
    }
    return true;
}

}  // namespace

bool TraditionalConverter::load(const std::string& opencc_dir) {
    chars_.clear();
    phrases_.clear();
    max_phrase_chars_ = 0;
    loaded_ = false;
    if (!read_table(join_path(opencc_dir, "STCharacters.txt"), &chars_,
                    nullptr) ||
        !read_table(join_path(opencc_dir, "STPhrases.txt"), &phrases_,
                    &max_phrase_chars_)) {
        chars_.clear();
        phrases_.clear();
        return false;
    }
    if (chars_.empty() || phrases_.empty()) {
        chars_.clear();
        phrases_.clear();
        return false;
    }
    loaded_ = true;
    return true;
}

std::string TraditionalConverter::convert(const std::string& text) const {
    if (!loaded_ || text.empty()) return text;
    std::string out;
    out.reserve(text.size() + text.size() / 4);
    std::size_t i = 0;
    std::size_t ends[kMaxPhraseChars + 1];
    while (i < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        if (lead < 0x80) {
            out.push_back(text[i]);
            ++i;
            continue;
        }

        // Collect up to max_phrase_chars_ UTF-8 character boundaries so the
        // phrase table can be probed longest-first without splitting a
        // multi-byte character.
        ends[0] = i;
        std::size_t count = 0;
        std::size_t pos = i;
        while (pos < text.size() && count < max_phrase_chars_) {
            std::size_t len =
                utf8_char_length(static_cast<unsigned char>(text[pos]));
            if (pos + len > text.size()) break;
            pos += len;
            ends[++count] = pos;
        }

        bool matched = false;
        for (std::size_t chars = count; chars >= 2; --chars) {
            const std::size_t len = ends[chars] - i;
            const auto hit =
                phrases_.find(std::string(text.data() + i, len));
            if (hit != phrases_.end()) {
                out += hit->second;
                i += len;
                matched = true;
                break;
            }
        }
        if (matched) continue;

        const std::size_t len = count > 0 ? ends[1] - i : 1;
        const auto hit = chars_.find(std::string(text.data() + i, len));
        if (hit != chars_.end()) {
            out += hit->second;
        } else {
            out.append(text, i, len);
        }
        i += len;
    }
    return out;
}

}  // namespace qingwu
