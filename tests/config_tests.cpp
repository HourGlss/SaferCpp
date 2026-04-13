#include "saferc/config.hpp"

#include "test_support.hpp"

#include <filesystem>
#include <iostream>
#include <string>

namespace {

using saferc::test_support::require;

std::filesystem::path temp_root_for_case(const std::string& case_name) {
    std::filesystem::path root =
        std::filesystem::temp_directory_path() / ("safercpp-config-tests-" + case_name);
    std::error_code error;
    std::filesystem::remove_all(root, error);
    std::filesystem::create_directories(root, error);
    return root;
}

int run_default_load() {
    int failures = 0;
    std::string error;
    const auto config =
        saferc::load_config_file(std::filesystem::path(SAFERC_SOURCE_DIR) / "config/default.json", error);
    failures += require(config.has_value(), "default config should load");
    failures += require(error.empty(), "default config should not set an error");
    if (config) {
        failures += require(config->service_name == "safercpp-smoke", "service_name should round-trip");
        failures += require(config->iterations == 25, "iterations should round-trip");
        failures += require(config->max_message_bytes == 256, "max_message_bytes should round-trip");
        failures += require(config->emit_metrics, "emit_metrics should round-trip");
    }
    return failures;
}

int run_missing_file() {
    int failures = 0;
    std::string error;
    const auto config =
        saferc::load_config_file(std::filesystem::path(SAFERC_SOURCE_DIR) / "config/does-not-exist.json", error);
    failures += require(!config.has_value(), "missing config should not load");
    failures += require(error.find("Unable to open config file") != std::string::npos,
                        "missing config should report an open failure");
    return failures;
}

int run_invalid_config_case(const std::string& case_name,
                            const std::string& json,
                            const std::string& expected_error_fragment) {
    int failures = 0;
    const auto root = temp_root_for_case(case_name);
    std::string file_error;
    const auto path = root / "config.json";
    failures += require(saferc::test_support::write_text_file(path, json, file_error),
                        "temporary config should be written");
    if (failures != 0) {
        return failures;
    }

    std::string load_error;
    const auto config = saferc::load_config_file(path, load_error);
    failures += require(!config.has_value(), case_name + " should be rejected");
    failures += require(load_error.find(expected_error_fragment) != std::string::npos,
                        case_name + " should report the expected validation failure");
    return failures;
}

int run_case(const std::string& case_name) {
    if (case_name == "default-load") {
        return run_default_load();
    }
    if (case_name == "missing-file") {
        return run_missing_file();
    }
    if (case_name == "invalid-iterations") {
        return run_invalid_config_case(
            case_name,
            "{\n  \"service_name\": \"cfg\",\n  \"iterations\": 0,\n  \"max_message_bytes\": 256,\n  "
            "\"emit_metrics\": true\n}\n",
            "iterations must be positive"
        );
    }
    if (case_name == "invalid-max-bytes") {
        return run_invalid_config_case(
            case_name,
            "{\n  \"service_name\": \"cfg\",\n  \"iterations\": 5,\n  \"max_message_bytes\": 0,\n  "
            "\"emit_metrics\": true\n}\n",
            "max_message_bytes must be positive"
        );
    }
    if (case_name == "negative-max-bytes") {
        return run_invalid_config_case(
            case_name,
            "{\n  \"service_name\": \"cfg\",\n  \"iterations\": 5,\n  \"max_message_bytes\": -16,\n  "
            "\"emit_metrics\": true\n}\n",
            "max_message_bytes must be positive"
        );
    }

    std::cerr << "Unknown config test case: " << case_name << '\n';
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    std::string case_name = "default-load";
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--case") {
            case_name = argv[index + 1];
        }
    }

    const int failures = run_case(case_name);
    if (failures == 0) {
        std::cout << "Config test passed: " << case_name << '\n';
    }
    return failures == 0 ? 0 : 1;
}
