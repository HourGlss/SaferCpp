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
    const std::filesystem::path diagnostics_dir =
        value_for_flag(argc, argv, "--diagnostics-dir", "reports/latest/runtime");
    const int iterations = int_for_flag(argc, argv, "--iterations", 0);

    std::string error;
    const auto config = saferc::load_config_file(config_path, error);
    if (!config) {
        std::cerr << error << '\n';
        return 1;
    }

    const auto smoke = saferc::run_smoke_session(*config, iterations);
    if (!saferc::write_runtime_bundle(diagnostics_dir, *config, smoke, error)) {
        std::cerr << error << '\n';
        return 1;
    }

    std::cout << "{"
              << "\"service_name\":\"" << saferc::json_escape(config->service_name) << "\","
              << "\"average_latency_ms\":" << smoke.metrics.average_latency_ms << ","
              << "\"p95_latency_ms\":" << smoke.metrics.p95_latency_ms << ","
              << "\"accepted_messages\":" << smoke.metrics.accepted_messages << ","
              << "\"rejected_messages\":" << smoke.metrics.rejected_messages << "}\n";
    return 0;
}
