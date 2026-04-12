#pragma once

#include "saferc/config.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace saferc {

struct RuntimeMetrics {
    double average_latency_ms{0.0};
    double p95_latency_ms{0.0};
    double hot_path_latency_ms{0.0};
    double total_duration_ms{0.0};
    std::size_t peak_memory_bytes{0};
    int iterations{0};
    std::size_t accepted_messages{0};
    std::size_t rejected_messages{0};
    std::vector<double> iteration_latencies_ms{};
};

struct SmokeResult {
    RuntimeMetrics metrics{};
    std::vector<std::string> findings{};
};

SmokeResult run_smoke_session(const AppConfig& config, int override_iterations = 0);
bool write_runtime_bundle(const std::filesystem::path& directory,
                          const AppConfig& config,
                          const SmokeResult& result,
                          std::string& error);
bool write_benchmark_json(const std::filesystem::path& file,
                          const AppConfig& config,
                          const SmokeResult& result,
                          std::string& error);
std::size_t current_peak_memory_bytes();
std::string json_escape(std::string_view input);

}  // namespace saferc

