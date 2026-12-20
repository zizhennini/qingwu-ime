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
// plus a frequency audit of the generated main dictionary and a page-one
// candidate audit. Supports saving/comparing TSV baselines and JSON reports.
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

std::string case_key(const std::string& category, const std::string& input,
                     const std::string& expected) {
    return category + "\t" + input + "\t" + expected;
}

bool load_baseline(const std::string& path,
                   std::unordered_map<std::string, std::size_t>* ranks,
                   std::string* error) {
    std::ifstream in(path);
    if (!in) {
        *error = "cannot open baseline: " + path;
        return false;
    }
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
        if (columns.size() < 4) {
            *error = path + ":" + std::to_string(lineno) +
                     ": baseline row needs category, input, expected, rank";
            return false;
        }
        const std::string key =
            case_key(trim(columns[0]), trim(columns[1]), trim(columns[2]));
        ranks->emplace(key, static_cast<std::size_t>(
                                std::strtoul(trim(columns[3]).c_str(),
                                             nullptr, 10)));
    }
    if (ranks->empty()) {
        *error = "baseline is empty: " + path;
        return false;
    }
    return true;
}

bool write_baseline(const std::string& path,
                    const std::vector<CaseOutcome>& outcomes,
                    std::string* error) {
    std::ofstream out(path);
    if (!out) {
        *error = "cannot write baseline: " + path;
        return false;
    }
    out << "# category\tinput\texpected\trank\twinner\n";
    for (const auto& outcome : outcomes) {
        const auto& item = *outcome.item;
        const std::string winner =
            outcome.page.empty() ? std::string{} : outcome.page.front().text;
        out << item.category << '\t' << item.input << '\t' << item.expected
            << '\t' << outcome.rank << '\t' << winner << '\n';
    }
    if (!out) {
        *error = "failed while writing baseline: " + path;
        return false;
    }
    return true;
}

std::string json_escape(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (unsigned char c : text) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                    out += buffer;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

void write_metrics_json(std::ostream& out, const Metrics& m) {
    const double t1 = m.cases ? static_cast<double>(m.top1) / m.cases : 0.0;
    const double t3 = m.cases ? static_cast<double>(m.top3) / m.cases : 0.0;
    const double t9 = m.cases ? static_cast<double>(m.top9) / m.cases : 0.0;
    const double mrr = m.cases ? m.mrr / m.cases : 0.0;
    out << std::fixed << std::setprecision(6)
        << "{\"cases\":" << m.cases << ",\"top1\":" << m.top1
        << ",\"top3\":" << m.top3 << ",\"top9\":" << m.top9
        << ",\"miss_top9\":" << (m.cases - m.top9)
        << ",\"top1_ratio\":" << t1 << ",\"top3_ratio\":" << t3
        << ",\"top9_ratio\":" << t9 << ",\"mrr\":" << mrr << "}";
}

}  // namespace

int main(int argc, char** argv) {
    std::string data_dir;
    std::string corpus_path;
    std::string user_dir;
    std::string baseline_path;
    std::string write_baseline_path;
    std::string json_path;
    std::size_t require_top = 0;
    double min_top1 = 0.0;
    bool verbose = false;
    std::vector<std::pair<std::string, double>> min_category_top1;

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
        } else if (arg == "--baseline") {
            baseline_path = next();
        } else if (arg == "--write-baseline") {
            write_baseline_path = next();
        } else if (arg == "--json") {
            json_path = next();
        } else if (arg == "--require-top") {
            require_top = static_cast<std::size_t>(
                std::strtoul(next().c_str(), nullptr, 10));
        } else if (arg == "--min-top1") {
            min_top1 = std::strtod(next().c_str(), nullptr);
        } else if (arg == "--min-top1-category") {
            const std::string spec = next();
            const std::size_t eq = spec.rfind('=');
            if (eq == std::string::npos || eq == 0 || eq + 1 >= spec.size()) {
                std::cerr << "--min-top1-category expects CATEGORY=RATIO\n";
                return 2;
            }
            const std::string category = spec.substr(0, eq);
            const double ratio = std::strtod(spec.c_str() + eq + 1, nullptr);
            if (ratio < 0.0 || ratio > 1.0) {
                std::cerr << "--min-top1-category ratio must be 0..1\n";
                return 2;
            }
            min_category_top1.emplace_back(category, ratio);
        } else if (arg == "--verbose") {
            verbose = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout
                << "usage: qingwu-eval --data DIR --corpus FILE "
                   "[--require-top N] [--min-top1 RATIO] "
                   "[--min-top1-category CATEGORY=RATIO]... "
                   "[--baseline FILE] [--write-baseline FILE] "
                   "[--json FILE] [--verbose]\n"
                   "  TSV columns: category<TAB>input<TAB>expected[<TAB>note]\n"
                   "  Runs the engine in a temporary profile (default config, "
                   "empty user dictionary).\n"
                   "  --baseline fails on any case whose rank gets worse; "
                   "--write-baseline saves the current ranks.\n";
            return 0;
        } else {
            std::cerr << "unknown argument: " << arg << "\n";
            return 2;
        }
    }
    if (min_top1 < 0.0 || min_top1 > 1.0) {
        std::cerr << "--min-top1 must be 0..1\n";
        return 2;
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
    std::unordered_map<std::string, std::size_t> baseline;
    if (!baseline_path.empty()) {
        std::string baseline_error;
        if (!load_baseline(baseline_path, &baseline, &baseline_error)) {
            std::cerr << baseline_error << "\n";
            return 2;
        }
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

    std::size_t baseline_regressions = 0;
    if (!baseline_path.empty()) {
        for (const auto& outcome : outcomes) {
            const auto& item = *outcome.item;
            const std::string key =
                case_key(item.category, item.input, item.expected);
            const auto found = baseline.find(key);
            if (found == baseline.end()) {
                ++baseline_regressions;
                std::cerr << "baseline miss: line " << item.line << " ["
                          << item.category << "] " << item.input << " -> "
                          << item.expected << " is not in baseline\n";
                continue;
            }
            const std::size_t old_rank = found->second;
            const std::size_t new_rank = outcome.rank;
            const bool worse =
                (old_rank > 0 && (new_rank == 0 || new_rank > old_rank));
            if (worse) {
                ++baseline_regressions;
                const std::string winner =
                    outcome.page.empty() ? std::string{}
                                         : outcome.page.front().text;
                std::cerr << "rank regression: line " << item.line << " ["
                          << item.category << "] " << item.input << " -> "
                          << item.expected << " rank " << old_rank << " -> "
                          << new_rank << " (top1=\"" << winner << "\")\n";
            }
        }
    }

    if (!write_baseline_path.empty()) {
        std::string baseline_error;
        if (!write_baseline(write_baseline_path, outcomes, &baseline_error)) {
            std::cerr << baseline_error << "\n";
            std::filesystem::remove_all(temp_root);
            return 2;
        }
        std::cout << "baseline written: " << write_baseline_path << "\n";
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
    int status = 0;
    if (require_top > 0 && required_misses > 0) status = 1;
    if (baseline_regressions > 0) {
        std::cerr << baseline_regressions << " baseline regression(s) / "
                  << "missing case(s)\n";
        status = 1;
    }
    if (min_top1 > 0.0 && top1_ratio + 1e-12 < min_top1) {
        std::cerr << "top1 ratio " << std::fixed << std::setprecision(4)
                  << top1_ratio << " is below required " << min_top1 << "\n";
        status = 1;
    }
    for (const auto& requirement : min_category_top1) {
        const std::string& category = requirement.first;
        const double required = requirement.second;
        const Metrics* metrics = nullptr;
        if (category == "TOTAL") {
            metrics = &total;
        } else {
            const auto found = by_category.find(category);
            if (found != by_category.end()) metrics = &found->second;
        }
        if (!metrics || metrics->cases == 0) {
            std::cerr << "unknown category for --min-top1-category: "
                      << category << "\n";
            status = 1;
            continue;
        }
        const double actual =
            static_cast<double>(metrics->top1) / metrics->cases;
        if (actual + 1e-12 < required) {
            std::cerr << "category " << category << " top1 ratio "
                      << std::fixed << std::setprecision(4) << actual
                      << " is below required " << required << "\n";
            status = 1;
        }
    }

    if (!json_path.empty()) {
        std::ofstream json(json_path);
        if (!json) {
            std::cerr << "cannot write JSON report: " << json_path << "\n";
            status = 1;
        } else {
            json << "{\n  \"summary\": ";
            write_metrics_json(json, total);
            json << ",\n  \"categories\": {\n";
            std::vector<std::string> names;
            static const char* const kOrder[] = {
                "word", "sentence", "initials", "prefix", "conflict", "lowfreq"};
            for (const char* name : kOrder) {
                if (by_category.count(name)) names.push_back(name);
            }
            for (const auto& entry : by_category) {
                if (std::find(names.begin(), names.end(), entry.first) ==
                    names.end()) {
                    names.push_back(entry.first);
                }
            }
            for (std::size_t i = 0; i < names.size(); ++i) {
                json << "    \"" << json_escape(names[i]) << "\": ";
                write_metrics_json(json, by_category.at(names[i]));
                if (i + 1 != names.size()) json << ",";
                json << "\n";
            }
            json << "  },\n  \"dictionary\": {\n"
                 << "    \"entries\": " << stats.entries
                 << ",\n    \"zero_freq\": " << stats.zero
                 << ",\n    \"zero_freq_multi\": " << stats.zero_multi
                 << ",\n    \"low_freq_1_999\": " << stats.low
                 << ",\n    \"low_freq_multi\": " << stats.low_multi
                 << ",\n    \"freq_ge_1000\": " << stats.positive
                 << "\n  },\n  \"candidate_audit\": {\n"
                 << "    \"top9_slots\": " << audit.slots
                 << ",\n    \"freq_ge_1000\": " << audit.positive
                 << ",\n    \"low_freq_1_999\": " << audit.low
                 << ",\n    \"zero_freq\": " << audit.zero
                 << ",\n    \"composed\": " << audit.composed
                 << ",\n    \"zero_freq_multi_slots\": "
                 << audit.zero_multi_slots
                 << ",\n    \"zero_freq_multi_cases\": "
                 << audit.zero_multi_cases
                 << ",\n    \"top1_zero_freq_multi_cases\": "
                 << audit.top1_zero_multi_cases
                 << ",\n    \"top1_zero_freq_multi_slots\": "
                 << audit.top1_zero_multi
                 << ",\n    \"top1_low_multi\": " << audit.top1_low_multi
                 << "\n  },\n  \"results\": [\n";
            for (std::size_t i = 0; i < outcomes.size(); ++i) {
                const auto& outcome = outcomes[i];
                const auto& item = *outcome.item;
                const std::string winner =
                    outcome.page.empty() ? std::string{}
                                         : outcome.page.front().text;
                json << "    {\"category\":\""
                     << json_escape(item.category) << "\",\"input\":\""
                     << json_escape(item.input) << "\",\"expected\":\""
                     << json_escape(item.expected) << "\",\"rank\":"
                     << outcome.rank << ",\"winner\":\""
                     << json_escape(winner) << "\"}";
                if (i + 1 != outcomes.size()) json << ",";
                json << "\n";
            }
            json << "  ]\n}\n";
            if (!json) {
                std::cerr << "failed while writing JSON report: " << json_path
                          << "\n";
                status = 1;
            }
        }
    }
    std::filesystem::remove_all(temp_root);
    return status;
}
