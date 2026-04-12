#include "saferc/config.hpp"
#include "saferc/ingest.hpp"

#include <filesystem>
#include <iostream>
#include <string>

namespace {

int require(bool condition, const std::string& label) {
    if (!condition) {
        std::cerr << "FAILED: " << label << '\n';
        return 1;
    }
    return 0;
}

}  // namespace

int main() {
    int failures = 0;

    std::string error;
    const auto config =
        saferc::load_config_file(std::filesystem::path(SAFERC_SOURCE_DIR) / "config/default.json", error);
    failures += require(config.has_value(), "config/default.json should load");
    if (config) {
        failures += require(config->service_name == "safercpp-smoke", "service_name should round-trip");
        failures += require(config->max_message_bytes == 256, "max_message_bytes should round-trip");
    }

    const auto accepted = saferc::ingest_message(saferc::canonical_smoke_payload(), 256);
    failures += require(accepted.accepted, "canonical payload should be accepted");
    failures += require(accepted.category == "structured", "canonical payload should be structured");

    const auto oversized = saferc::ingest_message(std::string(300, 'x'), 256);
    failures += require(!oversized.accepted, "oversized payload should be rejected");
    failures += require(oversized.category == "oversized", "oversized category should be reported");

    const auto binary = saferc::ingest_message(std::string("cmd=alpha\x00omega", 15), 256);
    failures += require(!binary.accepted, "binary payload should be rejected");
    failures += require(binary.category == "binary", "binary category should be reported");

    if (failures == 0) {
        std::cout << "All runtime tests passed.\n";
    }
    return failures == 0 ? 0 : 1;
}

