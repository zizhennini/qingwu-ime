// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
#include "bigram.h"

#include <cmath>
#include <fstream>
#include <string>

namespace qingwu {
namespace {

std::string trim(const std::string& value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const std::size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

}  // namespace

void BigramModel::clear() {
    counts_.clear();
    pair_count_ = 0;
}

bool BigramModel::load(const std::string& path) {
    clear();
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    bool first_line = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first_line) {
            first_line = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xef &&
                static_cast<unsigned char>(line[1]) == 0xbb &&
                static_cast<unsigned char>(line[2]) == 0xbf) {
                line.erase(0, 3);
            }
        }
        const std::string stripped = trim(line);
        if (stripped.empty() || stripped.front() == '#') continue;
        const std::size_t first = stripped.find('\t');
        const std::size_t second =
            first == std::string::npos ? std::string::npos
                                       : stripped.find('\t', first + 1);
        if (first == std::string::npos || second == std::string::npos ||
            stripped.find('\t', second + 1) != std::string::npos) {
            continue;
        }
        const std::string previous = trim(stripped.substr(0, first));
        const std::string next =
            trim(stripped.substr(first + 1, second - first - 1));
        const std::string count_text = trim(stripped.substr(second + 1));
        if (previous.empty() || next.empty() || previous.size() > 512 ||
            next.size() > 512 || count_text.empty()) {
            continue;
        }
        long value = 0;
        try {
            std::size_t parsed = 0;
            value = std::stol(count_text, &parsed);
            if (parsed != count_text.size() || value <= 0 ||
                value > 1000000000L) {
                continue;
            }
        } catch (const std::exception&) {
            continue;
        }
        auto& row = counts_[previous];
        auto found = row.find(next);
        if (found == row.end()) {
            // Keep a damaged or unexpectedly large file bounded; the bundled
            // table is far smaller than this, and extra rows are ignored
            // after the limit so loading stays predictable.
            if (pair_count_ >= 200000) continue;
            row.emplace(next, static_cast<std::int32_t>(value));
            ++pair_count_;
        } else if (value > found->second) {
            found->second = static_cast<std::int32_t>(value);
        }
    }
    return pair_count_ > 0;
}

double BigramModel::score(const std::string& previous,
                          const std::string& next) const {
    if (pair_count_ == 0 || previous.empty() || next.empty()) return 0.0;
    const auto row = counts_.find(previous);
    if (row == counts_.end()) return 0.0;
    const auto found = row->second.find(next);
    if (found == row->second.end()) return 0.0;
    return std::log10(1.0 + static_cast<double>(found->second));
}

}  // namespace qingwu
