#include "saferc/ingest.hpp"

#include "test_support.hpp"

#include <iostream>
#include <string>

namespace {

using saferc::test_support::require;

int run_case(const std::string& case_name) {
    int failures = 0;

    if (case_name == "canonical-structured") {
        const auto payload = saferc::canonical_smoke_payload();
        const auto result = saferc::ingest_message(payload, 256);
        failures += require(result.accepted, "canonical payload should be accepted");
        failures += require(result.category == "structured", "canonical payload should be structured");
        failures += require(result.accepted_bytes == payload.size(),
                            "accepted_bytes should reflect the canonical payload");
        failures += require(result.token_count > 0, "structured payload should have tokens");
        return failures;
    }

    if (case_name == "empty-message") {
        const auto result = saferc::ingest_message("", 256);
        failures += require(!result.accepted, "empty payload should not be accepted");
        failures += require(result.category == "empty", "empty payload should keep the empty category");
        failures += require(saferc::test_support::warning_contains(result, "empty message"),
                            "empty payload should emit an empty-message warning");
        return failures;
    }

    if (case_name == "max-boundary") {
        const auto payload = std::string(256, 'A');
        const auto result = saferc::ingest_message(payload, 256);
        failures += require(result.accepted, "max-sized payload should be accepted");
        failures += require(result.category == "plain-text", "max-sized payload should be plain text");
        failures += require(result.accepted_bytes == payload.size(), "accepted_bytes should match boundary payload");
        return failures;
    }

    if (case_name == "oversized") {
        const auto result = saferc::ingest_message(std::string(300, 'x'), 256);
        failures += require(!result.accepted, "oversized payload should be rejected");
        failures += require(result.category == "oversized", "oversized category should be reported");
        failures += require(saferc::test_support::warning_contains(result, "message exceeds configured maximum"),
                            "oversized payload should emit the max-byte warning");
        return failures;
    }

    if (case_name == "binary") {
        const auto result = saferc::ingest_message(std::string("cmd=alpha\x00omega", 15), 256);
        failures += require(!result.accepted, "binary payload should be rejected");
        failures += require(result.category == "binary", "binary payload should be categorized");
        failures += require(saferc::test_support::warning_contains(result, "binary or control bytes detected"),
                            "binary payload should emit the binary warning");
        return failures;
    }

    if (case_name == "delimiter-warning") {
        const auto result = saferc::ingest_message(",,,,::::,,,,::::", 256);
        failures += require(result.accepted, "delimiter-dense text should still be accepted");
        failures += require(result.category == "plain-text", "delimiter-dense text should be plain text");
        failures += require(saferc::test_support::warning_contains(result, "high delimiter density"),
                            "delimiter-dense text should emit a warning");
        return failures;
    }

    std::cerr << "Unknown ingest test case: " << case_name << '\n';
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    std::string case_name = "canonical-structured";
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--case") {
            case_name = argv[index + 1];
        }
    }

    const int failures = run_case(case_name);
    if (failures == 0) {
        std::cout << "Ingest test passed: " << case_name << '\n';
    }
    return failures == 0 ? 0 : 1;
}
