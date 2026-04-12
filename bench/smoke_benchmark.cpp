#include "saferc/config.hpp"
#include "saferc/diagnostics.hpp"

#include <filesystem>
#include <iostream>
#include <string>

namespace {

std::string value_for_flag(int argc, char** argv, const std::string& flag, const std::string& fallback) {
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == flag) {
            return argv[index + 1];
        }
    }
    return fallback;
}

int int_for_flag(int argc, char** argv, const std::string& flag, const int fallback) {
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == flag) {
            return std::stoi(argv[index + 1]);
        }
    }
    return fallback;
}

}  // namespace

int main(int argc, char** argv) {
    const std::filesystem::path config_path =
        value_for_flag(argc, argv, "--config", std::string(SAFERC_SOURCE_DIR) + "/config/default.json");
    const std::filesystem::path output_path =
        value_for_flag(argc, argv, "--output", "reports/latest/raw/performance-benchmark.json");
    const int iterations = int_for_flag(argc, argv, "--iterations", 60);

    std::string error;
    const auto config = saferc::load_config_file(config_path, error);
    if (!config) {
        std::cerr << error << '\n';
        return 1;
    }

    const auto result = saferc::run_smoke_session(*config, iterations);
    if (!saferc::write_benchmark_json(output_path, *config, result, error)) {
        std::cerr << error << '\n';
        return 1;
    }

    std::cout << "average_latency_ms=" << result.metrics.average_latency_ms
              << " p95_latency_ms=" << result.metrics.p95_latency_ms << '\n';
    return 0;
}
