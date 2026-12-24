// Copyright (c) 2026 Zhiyi IME Linux port contributors. (original work)
// Copyright (c) 2026 Qingwu IME contributors. (fork modifications)
// GPL-3.0-only.
//
// Lightweight startup / key-latency / RSS probe for the headless engine.
// Uses an isolated temporary profile and the checked-in sample inputs, so
// numbers are comparable between local runs before any timing gate is set.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <sys/resource.h>
#include <vector>

#include "core/engine.h"

namespace {

qingwu::Key key_from_char(char ch) {
    qingwu::Key key;
    key.kind = qingwu::KeyKind::kChar;
    key.ch = ch;
    return key;
}

double percentile_us(const std::vector<double>& sorted, double fraction) {
    if (sorted.empty()) return 0.0;
    const double position =
        fraction * static_cast<double>(sorted.size() - 1);
    const std::size_t index = static_cast<std::size_t>(position);
    const double weight = position - static_cast<double>(index);
    if (index + 1 >= sorted.size()) return sorted.back();
    return sorted[index] * (1.0 - weight) + sorted[index + 1] * weight;
}

}  // namespace

int main(int argc, char** argv) {
    std::string data_dir;
    std::size_t iterations = 40;
    bool has_fuzzy = false;
    long fuzzy = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&]() -> std::string {
            return i + 1 < argc ? argv[++i] : std::string{};
        };
        if (arg == "--data") {
            data_dir = next();
        } else if (arg == "--iterations") {
            iterations = static_cast<std::size_t>(
                std::strtoul(next().c_str(), nullptr, 10));
        } else if (arg == "--fuzzy") {
            const std::string value = next();
            char* end = nullptr;
            fuzzy = std::strtol(value.c_str(), &end, 10);
            if (value.empty() || !end || *end != '\0') {
                std::cerr << "--fuzzy requires a mask from 0 to 1023\n";
                return 2;
            }
            has_fuzzy = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout
                << "usage: qingwu-bench --data DIR [--iterations N] "
                   "[--fuzzy MASK]\n";
            return 0;
        } else {
            std::cerr << "unknown argument: " << arg << "\n";
            return 2;
        }
    }
    if (data_dir.empty() || iterations == 0) {
        std::cerr << "--data is required and --iterations must be > 0\n";
        return 2;
    }
    if (has_fuzzy && (fuzzy < 0 || fuzzy > 1023)) {
        std::cerr << "--fuzzy must be between 0 and 1023\n";
        return 2;
    }

    char temp_template[] = "/tmp/qingwu-bench-XXXXXX";
    char* temp_dir = ::mkdtemp(temp_template);
    if (!temp_dir) {
        std::cerr << "cannot create temporary profile\n";
        return 2;
    }
    const std::string temp_root = temp_dir;
    std::filesystem::create_directories(temp_root + "/qingwu");
    if (has_fuzzy) {
        std::ofstream config(temp_root + "/qingwu/config.json");
        config << "{\"fuzzy\": " << fuzzy << "}\n";
        if (!config) {
            std::cerr << "cannot write temporary config\n";
            std::filesystem::remove_all(temp_root);
            return 2;
        }
    }
    ::setenv("XDG_CONFIG_HOME", temp_root.c_str(), 1);
    ::setenv("QINGWU_CONFIG_NO_RELOAD", "1", 1);

    const auto start = std::chrono::steady_clock::now();
    qingwu::Engine engine;
    const bool ready = engine.initialize(data_dir, temp_root + "/data");
    const auto initialized = std::chrono::steady_clock::now();
    if (!ready) {
        std::cerr << "failed to open dictionary in " << data_dir << "\n";
        std::filesystem::remove_all(temp_root);
        return 2;
    }
    const double init_ms =
        std::chrono::duration<double, std::milli>(initialized - start).count();

    static const char* const kSamples[] = {
        "nihao",
        "zhongguo",
        "shurufa",
        "mingtiandeshijie",
        "womenyiqiqugongyuanba",
        "shenghuobuzhiyanqiandegouqie",
        "woxiangquxi'anlvyou",
        "beijingdaxu",
        "qingwushurufa",
    };
    // Warm the mmap pages and candidate buffers before timing.
    for (const char* sample : kSamples) {
        engine.reset();
        for (const char* p = sample; *p; ++p) {
            engine.process(key_from_char(*p));
        }
    }

    std::vector<double> latency_us;
    latency_us.reserve(iterations * 64);
    for (std::size_t i = 0; i < iterations; ++i) {
        for (const char* sample : kSamples) {
            engine.reset();
            for (const char* p = sample; *p; ++p) {
                const auto key_start = std::chrono::steady_clock::now();
                engine.process(key_from_char(*p));
                const auto key_end = std::chrono::steady_clock::now();
                latency_us.push_back(
                    std::chrono::duration<double, std::micro>(key_end -
                                                              key_start)
                        .count());
            }
        }
    }
    std::sort(latency_us.begin(), latency_us.end());
    double average = 0.0;
    for (double value : latency_us) average += value;
    average = latency_us.empty()
                  ? 0.0
                  : average / static_cast<double>(latency_us.size());

    struct rusage usage {};
    getrusage(RUSAGE_SELF, &usage);
    std::cout << std::fixed << std::setprecision(2)
              << "initialize_ms=" << init_ms << "\n"
              << "iterations=" << iterations << "\n"
              << "keys=" << latency_us.size() << "\n"
              << "latency_us_avg=" << average << "\n"
              << "latency_us_p50=" << percentile_us(latency_us, 0.50) << "\n"
              << "latency_us_p95=" << percentile_us(latency_us, 0.95) << "\n"
              << "latency_us_p99=" << percentile_us(latency_us, 0.99) << "\n"
              << "latency_us_max=" << percentile_us(latency_us, 1.0) << "\n"
              << "maxrss_kb=" << usage.ru_maxrss << "\n";
    std::filesystem::remove_all(temp_root);
    return 0;
}
