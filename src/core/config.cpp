// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "config.h"

#include <fstream>
#include <utility>

#include <json.hpp>

namespace qingwu {
namespace {

template <typename T>
void get_if(const nlohmann::json& j, const char* key, T& out) {
    if (j.contains(key)) {
        try {
            out = j.at(key).get<T>();
        } catch (const std::exception&) {
            // Keep the default on malformed user config.
        }
    }
}

}  // namespace

bool Config::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    // Parse into a fresh set of defaults: a key that is absent from the file
    // must fall back to its default even when this Config object already holds
    // values from an earlier reload. Otherwise a partial edit (for example
    // writing only {"page_size": 7}) would silently keep stale options.
    Config next;
    try {
        nlohmann::json j;
        in >> j;
        get_if(j, "page_size", next.page_size);
        get_if(j, "chinese_punctuation", next.chinese_punctuation);
        get_if(j, "full_shape", next.full_shape);
        get_if(j, "enable_initials", next.enable_initials);
        get_if(j, "enable_mixed", next.enable_mixed);
        get_if(j, "enable_sentence", next.enable_sentence);
        get_if(j, "enable_phrases", next.enable_phrases);
        get_if(j, "enable_memory", next.enable_memory);
        get_if(j, "enable_bigram", next.enable_bigram);
        get_if(j, "default_english", next.default_english);
        get_if(j, "paired_punctuation", next.paired_punctuation);
        get_if(j, "traditional", next.traditional);
        get_if(j, "fuzzy", next.fuzzy);
        get_if(j, "shuangpin", next.shuangpin);
        get_if(j, "layout", next.layout);
    } catch (const std::exception&) {
        return false;
    }
    if (next.page_size < 1 || next.page_size > 10) next.page_size = 9;
    if (next.layout != "horizontal") next.layout = "vertical";
    *this = std::move(next);
    return true;
}

bool Config::save(const std::string& path) const {
    nlohmann::json j = {
        {"page_size", page_size},
        {"chinese_punctuation", chinese_punctuation},
        {"full_shape", full_shape},
        {"enable_initials", enable_initials},
        {"enable_mixed", enable_mixed},
        {"enable_sentence", enable_sentence},
        {"enable_phrases", enable_phrases},
        {"enable_memory", enable_memory},
        {"enable_bigram", enable_bigram},
        {"default_english", default_english},
        {"paired_punctuation", paired_punctuation},
        {"traditional", traditional},
        {"fuzzy", fuzzy},
        {"shuangpin", shuangpin},
        {"layout", layout},
    };
    std::ofstream out(path);
    if (!out) return false;
    out << j.dump(4) << "\n";
    return true;
}

}  // namespace qingwu
