#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string_view>

#include "rabbitstudio/diagnostics/benchmark.hpp"

namespace {

int argument_int(int argc, char** argv, std::string_view name, int fallback) {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) != name) {
            continue;
        }

        int value = fallback;
        const auto text = std::string_view(argv[index + 1]);
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (error == std::errc{} && end == text.data() + text.size() && value > 0) {
            return value;
        }
    }
    return fallback;
}

std::string argument_string(int argc, char** argv, std::string_view name) {
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) == name) {
            return argv[index + 1];
        }
    }
    return {};
}

void write_json(const std::string& path,
                const rabbitstudio::BenchmarkScenario& scenario,
                const rabbitstudio::BenchmarkReport& report) {
    std::ofstream output(path, std::ios::trunc);
    output << "{\n"
           << "  \"scenario\": \"" << scenario.name << "\",\n"
           << "  \"width\": " << scenario.width << ",\n"
           << "  \"height\": " << scenario.height << ",\n"
           << "  \"frames_per_second\": " << scenario.frames_per_second << ",\n"
           << "  \"mean_cpu_percent\": " << report.mean_cpu_percent << ",\n"
           << "  \"p95_cpu_percent\": " << report.p95_cpu_percent << ",\n"
           << "  \"peak_resident_bytes\": " << report.peak_resident_bytes << ",\n"
           << "  \"mean_resident_bytes\": " << report.mean_resident_bytes << ",\n"
           << "  \"dropped_frames\": " << report.dropped_frames << ",\n"
           << "  \"memory_pass\": " << (report.memory_pass ? "true" : "false") << ",\n"
           << "  \"cpu_pass\": " << (report.cpu_pass ? "true" : "false") << "\n"
           << "}\n";
}

}  // namespace

int main(int argc, char** argv) {
    const auto scenario = rabbitstudio::BenchmarkScenario::standard_1080p60();
    const int seconds = argument_int(argc, argv, "--seconds", 10);
    const std::string json_path = argument_string(argc, argv, "--json");

    rabbitstudio::ResourceMonitor monitor;
    const auto report = rabbitstudio::BenchmarkRunner{monitor}.run(
        scenario, std::chrono::seconds(seconds));

    std::cout << "scenario=" << scenario.name << '\n'
              << "mean_cpu_percent=" << report.mean_cpu_percent << '\n'
              << "p95_cpu_percent=" << report.p95_cpu_percent << '\n'
              << "peak_resident_bytes=" << report.peak_resident_bytes << '\n'
              << "memory_pass=" << (report.memory_pass ? "true" : "false") << '\n'
              << "cpu_pass=" << (report.cpu_pass ? "true" : "false") << '\n';

    if (!json_path.empty()) {
        write_json(json_path, scenario, report);
    }

    return report.memory_pass && report.cpu_pass ? 0 : 1;
}
