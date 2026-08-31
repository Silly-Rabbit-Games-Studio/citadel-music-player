#include <fstream>
#include <iostream>
#include <string_view>

#include "rabbitstudio/release/acceptance.hpp"

int main(int argc, char** argv) {
    std::string output_path;
    for (int index = 1; index + 1 < argc; ++index) {
        if (std::string_view(argv[index]) == "--json") {
            output_path = argv[index + 1];
        }
    }

    const auto report = rabbitstudio::ReleaseAcceptance::run(rabbitstudio::AcceptanceProfile::standard_1080p60());
    for (const auto& gate : report.gates) {
        std::cout << (gate.passed ? "PASS " : "FAIL ") << gate.name << ": " << gate.detail << '\n';
    }
    if (!output_path.empty()) {
        std::ofstream output(output_path, std::ios::trunc);
        output << "{\n  \"all_passed\": " << (report.all_passed() ? "true" : "false") << ",\n  \"gates\": [\n";
        for (std::size_t index = 0; index < report.gates.size(); ++index) {
            const auto& gate = report.gates[index];
            output << "    {\"name\": \"" << gate.name << "\", \"passed\": "
                   << (gate.passed ? "true" : "false") << ", \"detail\": \"" << gate.detail << "\"}"
                   << (index + 1 == report.gates.size() ? "\n" : ",\n");
        }
        output << "  ]\n}\n";
    }
    return report.all_passed() ? 0 : 1;
}
