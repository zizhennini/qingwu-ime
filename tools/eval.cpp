// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Reproducible lexicon / sentence ranking evaluation.
//
// Reads a versioned TSV corpus (`category<TAB>input<TAB>expected[<TAB>note]`)
// and drives the real Engine with the default configuration in an isolated
// temporary profile, so results do not depend on the developer's installed
// user dictionary or config. Reports per-category top-1/top-3/top-9 and MRR,
// plus a frequency audit of the generated main dictionary.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/dict_format.h"
#include "core/engine.h"

namespace {

struct Case {
    std::string category;
    std::string input;
    std::string expected;
    std::string note;
    std::size_t line = 0;
};

struct Metrics {
    std::size_t cases = 0;
    std::size_t top1 = 0;
    std::size_t top3 = 0;
    std::size_t top9 = 0;
    double mrr = 0.0;
};

struct DictionaryStats {
    bool ok = false;
    std::size_t entries = 0;
    std::size_t zero = 0;
    std::size_t zero_multi = 0;
    std::size_t low = 0;  // 1..999
    std::size_t low_multi = 0;
    std::size_t positive = 0;
};

struct CaseOutcome {
    const Case* item = nullptr;
    std::size_t rank = 0;
    std::size_t candidate_count = 0;
    std::vector<qingwu::Candidate> page;  // first page (top 9)
};

struct CandidateAudit {
    std::size_t slots = 0;
    std::size_t positive = 0;
    std::size_t low = 0;
    std::size_t zero = 0;
    std::size_t composed = 0;  // not a single dictionary entry
    std::size_t zero_multi_slots = 0;
    std::size_t zero_multi_cases = 0;
    std::size_t top1_zero_multi_cases = 0;
    std::size_t top1_zero_multi = 0;
    std::size_t top1_low_multi = 0;
};

std::string trim(const std::string& text) {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::vector<Case> load_corpus(const std::string& path, std::string* error) {
    std::ifstream in(path);
    if (!in) {
        *error = "cannot open corpus: " + path;
        return {};
    }
    std::vector<Case> cases;
    std::string line;
    std::size_t lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (trim(line).empty() || trim(line).front() == '#') continue;
        std::vector<std::string> columns;
        std::string column;
        std::istringstream row(line);
        while (std::getline(row, column, '\t')) columns.push_back(column);
        if (columns.size() < 3) {
            *error = path + ":" + std::to_string(lineno) +
                     ": expected category, input and expected columns";
            return {};
        }
        Case item;
        item.category = trim(columns[0]);
        item.input = trim(columns[1]);
        item.expected = trim(columns[2]);
        if (columns.size() >= 4) item.note = trim(columns[3]);
        item.line = lineno;
        if (item.category.empty() || item.input.empty() ||
            item.expected.empty()) {
            *error = path + ":" + std::to_string(lineno) +
                     ": empty category, input or expected";
            return {};
        }
        cases.push_back(std::move(item));
    }
    return cases;
}

std::size_t utf8_codepoints(const char* text, std::size_t len) {
    std::size_t count = 0;
    for (std::size_t i = 0; i < len; ++i) {
        if ((static_cast<unsigned char>(text[i]) & 0xc0) != 0x80) ++count;
    }
    return count;
}

DictionaryStats audit_dictionary(
    const std::string& path,
    const std::unordered_set<std::string_view>& wanted,
    std::unordered_map<std::string, std::int32_t>* frequencies) {
    DictionaryStats stats;
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return stats;
    struct stat st {};
    if (::fstat(fd, &st) != 0 ||
        st.st_size < static_cast<off_t>(sizeof(qingwu::DictHeader))) {
        ::close(fd);
        return stats;
    }
    const std::size_t size = static_cast<std::size_t>(st.st_size);
    void* mapped = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (mapped == MAP_FAILED) return stats;
    const auto* data = static_cast<const char*>(mapped);
    const auto* header = reinterpret_cast<const qingwu::DictHeader*>(data);
    const bool valid =
        std::memcmp(header->magic, qingwu::kDictMagic,
                    sizeof(qingwu::kDictMagic)) == 0 &&
        header->version == qingwu::kDictVersion &&
        sizeof(qingwu::DictHeader) + header->index_bytes +
                header->strings_bytes <=
            size &&
        header->index_bytes ==
            header->entry_count * sizeof(qingwu::DictEntry);
    if (valid) {
        const auto* entries =
            reinterpret_cast<const qingwu::DictEntry*>(
                data + sizeof(qingwu::DictHeader));
        const char* strings =
            data + sizeof(qingwu::DictHeader) + header->index_bytes;
        const std::size_t strings_size = header->strings_bytes;
        stats.ok = true;
        stats.entries = header->entry_count;
        for (std::size_t i = 0; i < header->entry_count; ++i) {
            const auto& entry = entries[i];
            const bool text_ok = entry.text_off <= strings_size &&
                                 entry.text_len <=
                                     strings_size - entry.text_off;
            const std::size_t chars =
                text_ok ? utf8_codepoints(strings + entry.text_off,
                                          entry.text_len)
                        : 0;
            if (text_ok && frequencies) {
                const std::string_view text(strings + entry.text_off,
                                            entry.text_len);
                if (wanted.find(text) != wanted.end()) {
                    auto inserted = frequencies->emplace(std::string(text),
                                                         entry.freq);
                    if (!inserted.second &&
                        entry.freq > inserted.first->second) {
                        inserted.first->second = entry.freq;
                    }
                }
            }
            const bool multi = chars > 1;
            if (entry.freq == 0) {
                ++stats.zero;
                if (multi) ++stats.zero_multi;
            } else if (entry.freq < 1000) {
                ++stats.low;
                if (multi) ++stats.low_multi;
            } else {
                ++stats.positive;
            }
        }
    }
    ::munmap(mapped, size);
    return stats;
}

void print_row(const std::string& label, const Metrics& m) {
    const double t1 = m.cases ? static_cast<double>(m.top1) / m.cases : 0.0;
    const double t3 = m.cases ? static_cast<double>(m.top3) / m.cases : 0.0;
    const double t9 = m.cases ? static_cast<double>(m.top9) / m.cases : 0.0;
    const double mrr = m.cases ? m.mrr / m.cases : 0.0;
    std::cout << std::left << std::setw(12) << label << std::right
              << std::setw(5) << m.cases << "  " << std::fixed
              << std::setprecision(3) << t1 << "  " << t3 << "  " << t9
              << "  " << mrr << "  " << (m.cases - m.top9) << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string data_dir;
    std::string corpus_path;
    std::string user_dir;
    std::size_t require_top = 0;
    double min_top1 = 0.0;
    bool verbose = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string {
            return i + 1 < argc ? argv[++i] : std::string{};
        };
        if (arg == "--data") {
            data_dir = next();
        } else if (arg == "--corpus") {
            corpus_path = next();
        } else if (arg == "--user") {
            user_dir = next();
        } else if (arg == "--require-top") {
            require_top = static_cast<std::size_t>(
                std::strtoul(next().c_str(), nullptr, 10));
        } else if (arg == "--min-top1") {
            min_top1 = std::strtod(next().c_str(), nullptr);
        } else if (arg == "--verbose") {
            verbose = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout
                << "usage: qingwu-eval --data DIR --corpus FILE "
                   "[--require-top N] [--min-top1 RATIO] [--verbose]\n"
                   "  TSV columns: category<TAB>input<TAB>expected[<TAB>note]\n"
                   "  Runs the engine in a temporary profile (default config, "
                   "empty user dictionary).\n";
            return 0;
        } else {
            std::cerr << "unknown argument: " << arg << "\n";
            return 2;
        }
    }
    if (data_dir.empty() || corpus_path.empty()) {
        std::cerr << "--data and --corpus are required\n";
        return 2;
    }

    std::string error;
    const auto cases = load_corpus(corpus_path, &error);
    if (!error.empty()) {
        std::cerr << error << "\n";
        return 2;
    }
    if (cases.empty()) {
        std::cerr << "corpus is empty: " << corpus_path << "\n";
        return 2;
    }

    // Isolate configuration and user learning data even when the developer has
    // a ~/.config/qingwu/config.json with fuzzy pinyin or custom phrases.
    char temp_template[] = "/tmp/qingwu-eval-XXXXXX";
    char* temp_dir = ::mkdtemp(temp_template);
    if (!temp_dir) {
        std::cerr << "cannot create temporary profile\n";
        return 2;
    }
    const std::string temp_root = temp_dir;
    std::filesystem::create_directories(temp_root + "/qingwu");
    if (user_dir.empty()) user_dir = temp_root + "/data";
    ::setenv("XDG_CONFIG_HOME", temp_root.c_str(), 1);
    ::setenv("QINGWU_CONFIG_NO_RELOAD", "1", 1);

    qingwu::Engine engine;
    const bool ready = engine.initialize(data_dir, user_dir);
    if (!ready) {
        std::cerr << "failed to open dictionary in " << data_dir << "\n";
        std::filesystem::remove_all(temp_root);
        return 2;
    }

    std::map<std::string, Metrics> by_category;
    Metrics total;
    std::size_t required_misses = 0;

    std::vector<CaseOutcome> outcomes;
    outcomes.reserve(cases.size());
    for (const auto& item : cases) {
        engine.reset();
        for (char ch : item.input) {
            qingwu::Key key;
            key.kind = qingwu::KeyKind::kChar;
            key.ch = ch;
            engine.process(key);
        }
        const auto candidates = engine.display_candidates();
        CaseOutcome outcome;
        outcome.item = &item;
        outcome.candidate_count = candidates.size();
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].text == item.expected) {
                outcome.rank = i + 1;
                break;
            }
        }
        constexpr std::size_t kPage = 9;
        const std::size_t page_len = std::min(kPage, candidates.size());
        outcome.page.assign(candidates.begin(), candidates.begin() + page_len);
        outcomes.push_back(std::move(outcome));
    }

    // Look up frequencies only for strings that actually appeared on page one,
    // so the candidate-pollution audit costs one scan and almost no memory.
    std::unordered_set<std::string_view> wanted;
    for (const auto& outcome : outcomes) {
        for (const auto& candidate : outcome.page) wanted.insert(candidate.text);
    }
    std::unordered_map<std::string, std::int32_t> frequencies;
    const auto stats = audit_dictionary(data_dir + "/qingwu.dict.bin", wanted,
                                        &frequencies);

    CandidateAudit audit;
    if (verbose) {
        std::cout << "category\tinput\texpected\trank\twinner\ttop1_freq\n";
    }
    for (const auto& outcome : outcomes) {
        const auto& item = *outcome.item;
        const std::size_t rank = outcome.rank;
        const std::string winner =
            outcome.page.empty() ? std::string{} : outcome.page.front().text;

        Metrics& m = by_category[item.category];
        ++m.cases;
        ++total.cases;
        if (rank == 1) {
            ++m.top1;
            ++total.top1;
        }
        if (rank >= 1 && rank <= 3) {
            ++m.top3;
            ++total.top3;
        }
        if (rank >= 1 && rank <= 9) {
            ++m.top9;
            ++total.top9;
        }
        if (rank >= 1) {
            m.mrr += 1.0 / static_cast<double>(rank);
            total.mrr += 1.0 / static_cast<double>(rank);
        }
        if (require_top > 0 && (rank == 0 || rank > require_top)) {
            ++required_misses;
            std::cerr << "required-top miss: line " << item.line << " ["
                      << item.category << "] " << item.input << " -> "
                      << item.expected << " (rank=" << rank << ", top1=\""
                      << winner << "\")";
            if (!item.note.empty()) std::cerr << " [" << item.note << "]";
            std::cerr << "\n";
        }
        if (verbose) {
            const auto winner_freq = frequencies.find(winner);
            const long long freq_value =
                winner_freq == frequencies.end() ? -1 : winner_freq->second;
            std::cout << item.category << "\t" << item.input << "\t"
                      << item.expected << "\t" << rank << "\t" << winner
                      << "\t" << freq_value << "\n";
        }

        bool case_has_zero_multi = false;
        for (std::size_t i = 0; i < outcome.page.size(); ++i) {
            const auto& candidate = outcome.page[i];
            ++audit.slots;
            const bool multi =
                utf8_codepoints(candidate.text.data(), candidate.text.size()) > 1;
            const auto found = frequencies.find(candidate.text);
            if (found == frequencies.end()) {
                ++audit.composed;
                continue;
            }
            const std::int32_t freq = found->second;
            if (freq == 0) {
                ++audit.zero;
                if (multi) {
                    ++audit.zero_multi_slots;
                    case_has_zero_multi = true;
                    if (i == 0) {
                        ++audit.top1_zero_multi;
                        ++audit.top1_zero_multi_cases;
                    }
                }
            } else if (freq < 1000) {
                ++audit.low;
                if (i == 0 && multi) ++audit.top1_low_multi;
            } else {
                ++audit.positive;
            }
        }
        if (case_has_zero_multi) ++audit.zero_multi_cases;
    }

    std::cout << "\ncategory    cases   top1   top3   top9   mrr    miss@9\n";
    static const char* const kOrder[] = {"word",     "sentence", "initials",
                                         "prefix",   "conflict", "lowfreq"};
    std::vector<std::string> printed;
    for (const char* category : kOrder) {
        auto found = by_category.find(category);
        if (found == by_category.end()) continue;
        print_row(found->first, found->second);
        printed.push_back(found->first);
    }
    for (const auto& entry : by_category) {
        if (std::find(printed.begin(), printed.end(), entry.first) !=
            printed.end()) {
            continue;
        }
        print_row(entry.first, entry.second);
    }
    print_row("TOTAL", total);

    if (stats.ok) {
        std::cout << "dictionary: entries=" << stats.entries
                  << " zero_freq=" << stats.zero << " (multi="
                  << stats.zero_multi << ")"
                  << " low_freq_1_999=" << stats.low << " (multi="
                  << stats.low_multi << ")"
                  << " freq_ge_1000=" << stats.positive << "\n";
    } else {
        std::cout << "dictionary: stats unavailable ("
                  << data_dir + "/qingwu.dict.bin" << ")\n";
    }
    std::cout << "candidate_top9: slots=" << audit.slots
              << " freq_ge_1000=" << audit.positive
              << " low_freq_1_999=" << audit.low
              << " zero_freq=" << audit.zero
              << " composed=" << audit.composed << "\n";
    std::cout << "candidate_audit: zero_freq_multi_in_top9="
              << audit.zero_multi_slots << " (cases="
              << audit.zero_multi_cases << ", top1_cases="
              << audit.top1_zero_multi_cases << ", top1_slots="
              << audit.top1_zero_multi << ") top1_low_multi="
              << audit.top1_low_multi << "\n";

    const double top1_ratio =
        total.cases ? static_cast<double>(total.top1) / total.cases : 0.0;
    std::filesystem::remove_all(temp_root);

    int status = 0;
    if (require_top > 0 && required_misses > 0) status = 1;
    if (min_top1 > 0.0 && top1_ratio + 1e-12 < min_top1) {
        std::cerr << "top1 ratio " << std::fixed << std::setprecision(4)
                  << top1_ratio << " is below required " << min_top1 << "\n";
        status = 1;
    }
    return status;
}
