#include "saferc/config.hpp"
#include "saferc/diagnostics.hpp"

#include "test_support.hpp"

#include <filesystem>
#include <iostream>
#include <string>

namespace {

using saferc::test_support::require;

std::filesystem::path temp_root_for_case(const std::string& case_name) {
    std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("safercpp-diagnostics-tests-" + case_name);
    std::error_code error;
    std::filesystem::remove_all(root, error);
    std::filesystem::create_directories(root, error);
    return root;
}

saferc::AppConfig load_default_config(int& failures) {
    std::string error;
    const auto config =
        saferc::load_config_file(std::filesystem::path(SAFERC_SOURCE_DIR) / "config/default.json", error);
    failures += require(config.has_value(), "default config should load for diagnostics tests");
    failures += require(error.empty(), "default config should not set an error for diagnostics tests");
    return config.value_or(saferc::AppConfig{});
}

int run_case(const std::string& case_name) {
    int failures = 0;
    const saferc::AppConfig config = load_default_config(failures);
    if (failures != 0) {
        return failures;
    }

    if (case_name == "smoke-session-metrics") {
        const auto result = saferc::run_smoke_session(config, 6);
        failures += require(result.metrics.iterations == 6, "override iterations should be honored");
        failures += require(result.metrics.iteration_latencies_ms.size() == 6,
                            "latency samples should match the number of iterations");
        failures += require(result.metrics.accepted_messages == 6,
                            "the deterministic smoke payload should be accepted on every iteration");
        failures += require(result.metrics.average_latency_ms >= 0.0, "average latency should be populated");
        failures += require(result.metrics.p95_latency_ms >= 0.0, "p95 latency should be populated");
        return failures;
    }

    if (case_name == "runtime-bundle-written" || case_name == "runtime-bundle-fields") {
        const auto result = saferc::run_smoke_session(config, 4);
        const auto root = temp_root_for_case(case_name);
        std::string error;
        failures += require(saferc::write_runtime_bundle(root, config, result, error),
                            "write_runtime_bundle should succeed");
        failures += require(error.empty(), "write_runtime_bundle should not set an error");
        failures += require(std::filesystem::exists(root / "diagnostics.json"),
                            "diagnostics.json should be written");
        failures += require(std::filesystem::exists(root / "application.log"),
                            "application.log should be written");

        if (case_name == "runtime-bundle-fields") {
            std::string read_error;
            const std::string diagnostics =
                saferc::test_support::read_binary_file(root / "diagnostics.json", read_error);
            const std::string log = saferc::test_support::read_binary_file(root / "application.log", read_error);
            failures += require(read_error.empty(), "diagnostics artifacts should be readable");
            failures += require(diagnostics.find("\"service_name\": \"" + config.service_name + "\"") !=
                                    std::string::npos,
                                "diagnostics bundle should retain the configured service name");
            failures += require(diagnostics.find("\"timings\": {") != std::string::npos,
                                "diagnostics bundle should contain timings");
            failures += require(log.find("\"event\":\"startup\"") != std::string::npos,
                                "application log should contain the startup event");
            failures += require(log.find("\"event\":\"shutdown\"") != std::string::npos,
                                "application log should contain the shutdown event");
        }
        return failures;
    }

    if (case_name == "benchmark-json-written") {
        const auto result = saferc::run_smoke_session(config, 8);
        const auto root = temp_root_for_case(case_name);
        std::string error;
        const auto output_path = root / "performance-benchmark.json";
        failures += require(saferc::write_benchmark_json(output_path, config, result, error),
                            "write_benchmark_json should succeed");
        failures += require(error.empty(), "write_benchmark_json should not set an error");

        std::string read_error;
        const std::string json = saferc::test_support::read_binary_file(output_path, read_error);
        failures += require(read_error.empty(), "benchmark JSON should be readable");
        failures += require(json.find("\"service_name\": \"" + config.service_name + "\"") != std::string::npos,
                            "benchmark JSON should include the service name");
        failures += require(json.find("\"hot_paths\": [") != std::string::npos,
                            "benchmark JSON should include hot path data");
        return failures;
    }

    std::cerr << "Unknown diagnostics test case: " << case_name << '\n';
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    std::string case_name = "smoke-session-metrics";
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--case") {
            case_name = argv[index + 1];
        }
    }

    const int failures = run_case(case_name);
    if (failures == 0) {
        std::cout << "Diagnostics test passed: " << case_name << '\n';
    }
    return failures == 0 ? 0 : 1;
}
