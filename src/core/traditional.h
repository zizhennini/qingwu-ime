// Copyright (c) 2026 Qingwu IME contributors.
// GPL-3.0-only.
//
// Optional Simplified-to-Traditional output. The character and phrase tables
// are OpenCC's STCharacters/STPhrases data (Apache-2.0), bundled under
// vendor/data/opencc and installed next to the Qingwu dictionaries. Conversion
// follows OpenCC's Simplified-to-Traditional chain: longest matching phrase
// first, then the first listed Traditional variant for each character.
#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>

namespace qingwu {

class TraditionalConverter {
public:
    // Load STCharacters.txt and STPhrases.txt from `<opencc_dir>`. Returns
    // false (and leaves conversion disabled) when either file is missing or
    // unusable.
    bool load(const std::string& opencc_dir);
    bool loaded() const { return loaded_; }

    // Convert one UTF-8 string. Without loaded tables the input is returned
    // unchanged, so a missing optional data file never breaks typing.
    std::string convert(const std::string& text) const;

private:
    std::unordered_map<std::string, std::string> chars_;
    std::unordered_map<std::string, std::string> phrases_;
    std::size_t max_phrase_chars_ = 0;
    bool loaded_ = false;
};

}  // namespace qingwu
