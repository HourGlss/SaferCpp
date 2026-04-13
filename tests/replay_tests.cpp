#include "saferc/config.hpp"
#include "saferc/ingest.hpp"

#include "test_support.hpp"

#include <iostream>
#include <string>

namespace {

using saferc::test_support::ReplayCase;
using saferc::test_support::require;

std::size_t default_max_message_bytes(int& failures) {
    std::string error;
    const auto config =
        saferc::load_config_file(std::filesystem::path(SAFERC_SOURCE_DIR) / "config/default.json", error);
    failures += require(config.has_value(), "default config should load for replay tests");
    failures += require(error.empty(), "replay tests should load the default config cleanly");
    return config ? config->max_message_bytes : 256;
}

std::vector<ReplayCase> load_replay_manifest(int& failures) {
    std::string error;
    const auto replay_cases = saferc::test_support::load_replay_cases(
        saferc::test_support::replay_manifest_path(),
        error
    );
    failures += require(error.empty(), "replay manifest should parse cleanly");
    failures += require(!replay_cases.empty(), "replay manifest should contain cases");
    return replay_cases;
}

int run_single_replay_case(std::string_view file_name) {
    int failures = 0;
    const std::size_t max_message_bytes = default_max_message_bytes(failures);
    const auto replay_cases = load_replay_manifest(failures);
    if (failures != 0) {
        return failures;
    }

    const ReplayCase* replay_case = saferc::test_support::find_replay_case(replay_cases, file_name);
    failures += require(replay_case != nullptr, std::string(file_name) + " should exist in the replay manifest");
    if (failures != 0 || replay_case == nullptr) {
        return failures;
    }

    std::string error;
    const auto payload = saferc::test_support::read_binary_file(
        saferc::test_support::replay_corpus_root() / replay_case->file_name,
        error
    );
    failures += require(error.empty(), std::string(file_name) + " payload should be readable");
    if (failures != 0) {
        return failures;
    }

    const auto result = saferc::ingest_message(payload, max_message_bytes);
    failures += saferc::test_support::expect_replay_case(*replay_case, result, replay_case->file_name);
    return failures;
}

int run_case(const std::string& case_name) {
    if (case_name == "manifest-loads") {
        int failures = 0;
        const auto replay_cases = load_replay_manifest(failures);
        failures += require(replay_cases.size() >= 4, "replay manifest should preserve multiple interesting cases");
        return failures;
    }

    if (case_name == "message-json") {
        return run_single_replay_case("message.json");
    }
    if (case_name == "message-text") {
        return run_single_replay_case("message.txt");
    }
    if (case_name == "delimiter-dense") {
        return run_single_replay_case("delimiter_dense.txt");
    }
    if (case_name == "oversized-message") {
        return run_single_replay_case("oversized_message.txt");
    }

    if (case_name == "full-corpus") {
        int failures = 0;
        const std::size_t max_message_bytes = default_max_message_bytes(failures);
        const auto replay_cases = load_replay_manifest(failures);
        for (const auto& replay_case : replay_cases) {
            std::string error;
            const auto payload = saferc::test_support::read_binary_file(
                saferc::test_support::replay_corpus_root() / replay_case.file_name,
                error
            );
            failures += require(error.empty(), replay_case.file_name + " payload should be readable");
            if (!error.empty()) {
                continue;
            }
            const auto result = saferc::ingest_message(payload, max_message_bytes);
            failures += saferc::test_support::expect_replay_case(replay_case, result, replay_case.file_name);
        }
        return failures;
    }

    std::cerr << "Unknown replay test case: " << case_name << '\n';
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    std::string case_name = "manifest-loads";
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--case") {
            case_name = argv[index + 1];
        }
    }

    const int failures = run_case(case_name);
    if (failures == 0) {
        std::cout << "Replay test passed: " << case_name << '\n';
    }
    return failures == 0 ? 0 : 1;
}
