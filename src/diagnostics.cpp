#include "saferc/diagnostics.hpp"

#include "saferc/ingest.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace saferc {
namespace {

std::string iso8601_now() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t current = std::chrono::system_clock::to_time_t(now);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc, &current);
#else
    gmtime_r(&current, &utc);
#endif
    std::ostringstream output;
    output << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return output.str();
}

double percentile95(std::vector<double> values) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const std::size_t index =
        std::min(values.size() - 1, static_cast<std::size_t>(values.size() * 95 / 100));
    return values[index];
}

}  // namespace

std::string json_escape(std::string_view input) {
    std::ostringstream escaped;
    for (const unsigned char ch : input) {
        switch (ch) {
            case '\\':
                escaped << "\\\\";
                break;
            case '"':
                escaped << "\\\"";
                break;
            case '\n':
                escaped << "\\n";
                break;
            case '\r':
                escaped << "\\r";
                break;
            case '\t':
                escaped << "\\t";
                break;
            default:
                if (ch < 0x20) {
                    escaped << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                            << static_cast<int>(ch) << std::dec;
                } else {
                    escaped << static_cast<char>(ch);
                }
        }
    }
    return escaped.str();
}

std::size_t current_peak_memory_bytes() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) == 0) {
        return 0;
    }
    return static_cast<std::size_t>(counters.PeakWorkingSetSize);
#else
    struct rusage usage {};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        return 0;
    }
    return static_cast<std::size_t>(usage.ru_maxrss) * 1024ULL;
#endif
}

SmokeResult run_smoke_session(const AppConfig& config, const int override_iterations) {
    const int iterations = override_iterations > 0 ? override_iterations : config.iterations;
    SmokeResult result;
    result.metrics.iterations = iterations;

    const auto suite_start = std::chrono::steady_clock::now();
    const auto boundary_inputs = generated_adversarial_inputs(config.max_message_bytes);

    for (int index = 0; index < iterations; ++index) {
        std::string payload = canonical_smoke_payload();
        payload += "\"sequence\":" + std::to_string(index) + "}";

        const auto begin = std::chrono::steady_clock::now();
        const MessageResult message_result = ingest_message(payload, config.max_message_bytes);
        const auto end = std::chrono::steady_clock::now();

        const std::chrono::duration<double, std::milli> elapsed = end - begin;
        result.metrics.iteration_latencies_ms.push_back(elapsed.count());

        if (message_result.accepted) {
            ++result.metrics.accepted_messages;
        } else {
            ++result.metrics.rejected_messages;
            result.findings.push_back("deterministic smoke payload rejected");
        }
    }

    for (const auto& sample : boundary_inputs) {
        const MessageResult boundary_result = ingest_message(sample, config.max_message_bytes);
        if (!sample.empty() && sample.size() <= config.max_message_bytes && !boundary_result.accepted) {
            result.findings.push_back("bounded adversarial sample rejected unexpectedly");
        }
    }

    const auto suite_end = std::chrono::steady_clock::now();
    const std::chrono::duration<double, std::milli> total = suite_end - suite_start;

    const double latency_sum = std::accumulate(
        result.metrics.iteration_latencies_ms.begin(),
        result.metrics.iteration_latencies_ms.end(),
        0.0
    );
    result.metrics.average_latency_ms =
        result.metrics.iteration_latencies_ms.empty()
            ? 0.0
            : latency_sum / static_cast<double>(result.metrics.iteration_latencies_ms.size());
    result.metrics.p95_latency_ms = percentile95(result.metrics.iteration_latencies_ms);
    result.metrics.hot_path_latency_ms = result.metrics.p95_latency_ms;
    result.metrics.total_duration_ms = total.count();
    result.metrics.peak_memory_bytes = current_peak_memory_bytes();
    return result;
}

bool write_runtime_bundle(const std::filesystem::path& directory,
                          const AppConfig& config,
                          const SmokeResult& result,
                          std::string& error) {
    std::error_code fs_error;
    std::filesystem::create_directories(directory, fs_error);
    if (fs_error) {
        error = fs_error.message();
        return false;
    }

    const auto diagnostics_path = directory / "diagnostics.json";
    const auto log_path = directory / "application.log";

    std::ofstream diagnostics(diagnostics_path);
    std::ofstream log(log_path);
    if (!diagnostics || !log) {
        error = "Unable to open runtime artifact files";
        return false;
    }

    diagnostics << "{\n"
                << "  \"generated_at\": \"" << iso8601_now() << "\",\n"
                << "  \"service_name\": \"" << json_escape(config.service_name) << "\",\n"
                << "  \"iterations\": " << result.metrics.iterations << ",\n"
                << "  \"accepted_messages\": " << result.metrics.accepted_messages << ",\n"
                << "  \"rejected_messages\": " << result.metrics.rejected_messages << ",\n"
                << "  \"peak_memory_bytes\": " << result.metrics.peak_memory_bytes << ",\n"
                << "  \"timings\": {\n"
                << "    \"average_latency_ms\": " << std::fixed << std::setprecision(3)
                << result.metrics.average_latency_ms << ",\n"
                << "    \"p95_latency_ms\": " << result.metrics.p95_latency_ms << ",\n"
                << "    \"hot_path_latency_ms\": " << result.metrics.hot_path_latency_ms << ",\n"
                << "    \"total_duration_ms\": " << result.metrics.total_duration_ms << "\n"
                << "  },\n"
                << "  \"findings\": [";

    for (std::size_t index = 0; index < result.findings.size(); ++index) {
        if (index != 0) {
            diagnostics << ", ";
        }
        diagnostics << "\"" << json_escape(result.findings[index]) << "\"";
    }

    diagnostics << "]\n}\n";

    log << "{\"level\":\"info\",\"message\":\"startup\",\"event\":\"startup\",\"service\":\""
        << json_escape(config.service_name) << "\",\"generated_at\":\"" << iso8601_now() << "\"}\n";
    log << "{\"level\":\"info\",\"message\":\"metrics\",\"event\":\"metrics\",\"average_latency_ms\":"
        << std::fixed << std::setprecision(3) << result.metrics.average_latency_ms << ",\"p95_latency_ms\":"
        << result.metrics.p95_latency_ms << ",\"peak_memory_bytes\":" << result.metrics.peak_memory_bytes << "}\n";
    log << "{\"level\":\"info\",\"message\":\"shutdown\",\"event\":\"shutdown\",\"accepted_messages\":"
        << result.metrics.accepted_messages << ",\"rejected_messages\":" << result.metrics.rejected_messages
        << "}\n";

    return true;
}

bool write_benchmark_json(const std::filesystem::path& file,
                          const AppConfig& config,
                          const SmokeResult& result,
                          std::string& error) {
    std::error_code fs_error;
    std::filesystem::create_directories(file.parent_path(), fs_error);
    if (fs_error) {
        error = fs_error.message();
        return false;
    }

    std::ofstream output(file);
    if (!output) {
        error = "Unable to open benchmark JSON output";
        return false;
    }

    output << "{\n"
           << "  \"service_name\": \"" << json_escape(config.service_name) << "\",\n"
           << "  \"iterations\": " << result.metrics.iterations << ",\n"
           << "  \"average_latency_ms\": " << std::fixed << std::setprecision(3)
           << result.metrics.average_latency_ms << ",\n"
           << "  \"p95_latency_ms\": " << result.metrics.p95_latency_ms << ",\n"
           << "  \"peak_memory_bytes\": " << result.metrics.peak_memory_bytes << ",\n"
           << "  \"hot_paths\": [\n"
           << "    {\n"
           << "      \"name\": \"ingest_message\",\n"
           << "      \"latency_ms\": " << result.metrics.hot_path_latency_ms << "\n"
           << "    }\n"
           << "  ]\n"
           << "}\n";
    return true;
}

}  // namespace saferc
