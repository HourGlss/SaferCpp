#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct Metric {
    std::string name;
    std::string json_value;
};

struct Lane {
    std::string slug;
    std::string title;
    std::string status;
    double score{0.0};
    std::string grade;
    std::string formula;
    std::string summary;
    bool would_fail_gate{false};
    std::vector<Metric> metrics;
    std::vector<std::string> findings;
    std::vector<std::string> notes;
    std::vector<std::string> artifacts;
};

struct CoverageMetrics {
    bool available{false};
    double line{0.0};
    double functions{0.0};
    double regions{0.0};
};

struct JUnitMetrics {
    bool available{false};
    int tests{0};
    int failures{0};
    double pass_rate{0.0};
};

struct BenchmarkMetrics {
    bool available{false};
    double average_latency_ms{0.0};
    double p95_latency_ms{0.0};
    double hot_path_latency_ms{0.0};
    std::string hot_path_name{"ingest_message"};
    double peak_memory_bytes{0.0};
};

struct BudgetMetrics {
    bool available{false};
    double average_latency_ms_budget{0.0};
    double p95_latency_ms_budget{0.0};
    std::string hot_path_name{"ingest_message"};
    double hot_path_latency_ms_budget{0.0};
    double peak_memory_bytes_budget{0.0};
};

struct FunctionInfo {
    std::string file;
    std::string name;
    int start_line{0};
    int line_count{0};
    int complexity{1};
    double grade{100.0};
    bool severe{false};
};

struct SourceAnalysis {
    int runtime_files{0};
    int public_headers{0};
    int scored_files{0};
    int line_count{0};
    int meaningful_line_count{0};
    int oversized_runtime_files{0};
    int oversized_headers{0};
    int runtime_test_mixing_count{0};
    int function_count{0};
    double worst_function_grade_average{100.0};
    double per_file_grade_average{100.0};
    double files_without_severe_hotspots_pct{100.0};
    std::vector<FunctionInfo> hotspots;
};

struct CliArgs {
    fs::path source_root;
    fs::path build_root;
    fs::path report_root;
    std::string history_label{"manual"};
    bool deep_mode{false};
};

constexpr double kAdvisoryGateScore = 70.0;

std::string platform_name() {
#ifdef _WIN32
    return "windows";
#elif __APPLE__
    return "macos";
#else
    return "linux";
#endif
}

std::string trim(std::string value) {
    const auto not_space = [](const unsigned char ch) { return std::isspace(ch) == 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::string to_lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](const unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::string read_text(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {};
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

bool write_text(const fs::path& path, const std::string& content) {
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        return false;
    }
    output << content;
    return true;
}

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

std::string quote(const std::string& value) {
    return "\"" + json_escape(value) + "\"";
}

std::string format_double(const double value) {
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(2) << value;
    return stream.str();
}

std::string json_number(const double value) {
    return format_double(value);
}

std::string json_int(const int value) {
    return std::to_string(value);
}

std::string json_bool(const bool value) {
    return value ? "true" : "false";
}

template <typename Container>
std::string json_string_array(const Container& values) {
    std::ostringstream output;
    output << "[";
    bool first = true;
    for (const auto& value : values) {
        if (!first) {
            output << ",";
        }
        first = false;
        output << quote(value);
    }
    output << "]";
    return output.str();
}

std::map<std::string, std::string> parse_key_values(const fs::path& path) {
    std::map<std::string, std::string> data;
    std::istringstream lines(read_text(path));
    for (std::string line; std::getline(lines, line);) {
        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            continue;
        }
        const auto key = trim(line.substr(0, separator));
        const auto value = trim(line.substr(separator + 1));
        if (!key.empty()) {
            data[key] = value;
        }
    }
    return data;
}

int as_int(const std::map<std::string, std::string>& data, const std::string& key, const int fallback = 0) {
    const auto found = data.find(key);
    if (found == data.end()) {
        return fallback;
    }
    try {
        return std::stoi(found->second);
    } catch (...) {
        return fallback;
    }
}

bool as_bool(const std::map<std::string, std::string>& data, const std::string& key) {
    if (!data.contains(key)) {
        return false;
    }
    return as_int(data, key, 0) != 0 || to_lower(data.at(key)) == "true";
}

std::optional<double> regex_number(const std::string& text, const std::string& expression) {
    std::smatch match;
    if (std::regex_search(text, match, std::regex(expression)) && match.size() > 1) {
        return std::stod(match[1].str());
    }
    return std::nullopt;
}

std::optional<std::string> regex_string(const std::string& text, const std::string& expression) {
    std::smatch match;
    if (std::regex_search(text, match, std::regex(expression)) && match.size() > 1) {
        return match[1].str();
    }
    return std::nullopt;
}

int count_matches(const std::string& text, const std::regex& pattern) {
    return static_cast<int>(std::distance(std::sregex_iterator(text.begin(), text.end(), pattern),
                                          std::sregex_iterator()));
}

CoverageMetrics parse_coverage(const fs::path& path) {
    const std::string flattened = read_text(path);
    if (flattened.empty()) {
        return {};
    }

    CoverageMetrics metrics;
    metrics.available = true;
    if (const auto line = regex_number(flattened, R"("lines"\s*:\s*\{[^}]*"percent"\s*:\s*([0-9.]+))")) {
        metrics.line = *line;
    }
    if (const auto functions =
            regex_number(flattened, R"("functions"\s*:\s*\{[^}]*"percent"\s*:\s*([0-9.]+))")) {
        metrics.functions = *functions;
    }
    if (const auto branches =
            regex_number(flattened, R"("branches"\s*:\s*\{[^}]*"percent"\s*:\s*([0-9.]+))")) {
        metrics.regions = *branches;
    } else if (const auto regions =
                   regex_number(flattened, R"("regions"\s*:\s*\{[^}]*"percent"\s*:\s*([0-9.]+))")) {
        metrics.regions = *regions;
    }
    return metrics;
}

JUnitMetrics parse_junit(const fs::path& path) {
    const std::string xml = read_text(path);
    if (xml.empty()) {
        return {};
    }

    JUnitMetrics metrics;
    metrics.available = true;
    const auto tests = regex_number(xml, "tests=\"([0-9]+)\"");
    const auto failures = regex_number(xml, "failures=\"([0-9]+)\"");
    metrics.tests = tests ? static_cast<int>(*tests) : 0;
    metrics.failures = failures ? static_cast<int>(*failures) : 0;
    if (metrics.tests > 0) {
        metrics.pass_rate =
            100.0 * static_cast<double>(metrics.tests - metrics.failures) / static_cast<double>(metrics.tests);
    }
    return metrics;
}

BenchmarkMetrics parse_benchmark(const fs::path& path) {
    const std::string json = read_text(path);
    if (json.empty()) {
        return {};
    }

    BenchmarkMetrics metrics;
    metrics.available = true;
    metrics.average_latency_ms =
        regex_number(json, R"("average_latency_ms"\s*:\s*([0-9.]+))").value_or(0.0);
    metrics.p95_latency_ms = regex_number(json, R"("p95_latency_ms"\s*:\s*([0-9.]+))").value_or(0.0);
    metrics.hot_path_latency_ms = regex_number(json, R"("latency_ms"\s*:\s*([0-9.]+))").value_or(0.0);
    metrics.hot_path_name =
        regex_string(json, "\"name\"\\s*:\\s*\"([^\"]+)\"").value_or("ingest_message");
    metrics.peak_memory_bytes =
        regex_number(json, R"("peak_memory_bytes"\s*:\s*([0-9.]+))").value_or(0.0);
    return metrics;
}

BudgetMetrics parse_budgets(const fs::path& path) {
    const std::string json = read_text(path);
    if (json.empty()) {
        return {};
    }

    BudgetMetrics metrics;
    metrics.available = true;
    metrics.average_latency_ms_budget =
        regex_number(json, R"("average_latency_ms_budget"\s*:\s*([0-9.]+))").value_or(0.0);
    metrics.p95_latency_ms_budget =
        regex_number(json, R"("p95_latency_ms_budget"\s*:\s*([0-9.]+))").value_or(0.0);
    metrics.peak_memory_bytes_budget =
        regex_number(json, R"("peak_memory_bytes_budget"\s*:\s*([0-9.]+))").value_or(0.0);

    std::smatch match;
    if (std::regex_search(
            json,
            match,
            std::regex("\"hot_path_budgets_ms\"\\s*:\\s*\\{\\s*\"([^\"]+)\"\\s*:\\s*([0-9.]+)\\s*\\}")
        ) && match.size() > 2) {
        metrics.hot_path_name = match[1].str();
        metrics.hot_path_latency_ms_budget = std::stod(match[2].str());
    }
    return metrics;
}

int count_json_log_lines(const std::string& text) {
    std::istringstream stream(text);
    int count = 0;
    for (std::string line; std::getline(stream, line);) {
        const auto stripped = trim(line);
        if (!stripped.empty() && stripped.front() == '{' && stripped.back() == '}') {
            ++count;
        }
    }
    return count;
}

int count_diagnostic_lines(const fs::path& path) {
    const std::string text = read_text(path);
    if (text.empty()) {
        return 0;
    }
    return count_matches(text, std::regex(R"((warning|error):)"));
}

int count_osv_findings(const fs::path& path) {
    const std::string json = read_text(path);
    if (json.empty()) {
        return 0;
    }
    return count_matches(json, std::regex(R"("id"\s*:\s*")"));
}

std::vector<fs::path> collect_source_files(const fs::path& source_root) {
    std::vector<fs::path> files;
    const std::array<fs::path, 2> roots{source_root / "src", source_root / "include"};
    for (const auto& root : roots) {
        if (!fs::exists(root)) {
            continue;
        }
        for (const auto& entry : fs::recursive_directory_iterator(root)) {
            if (!entry.is_regular_file()) {
                continue;
            }
            const auto extension = entry.path().extension().string();
            if (extension == ".cpp" || extension == ".hpp" || extension == ".h" || extension == ".cc" ||
                extension == ".cxx") {
                files.push_back(entry.path());
            }
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

int count_meaningful_lines(const std::string& text) {
    std::istringstream stream(text);
    int count = 0;
    for (std::string line; std::getline(stream, line);) {
        const auto stripped = trim(line);
        if (stripped.empty()) {
            continue;
        }
        if (stripped.starts_with("//") || stripped.starts_with("/*") || stripped.starts_with("*") ||
            stripped == "*/") {
            continue;
        }
        ++count;
    }
    return count;
}

int count_lines(const std::string& text) {
    return static_cast<int>(std::count(text.begin(), text.end(), '\n')) + (text.empty() ? 0 : 1);
}

bool looks_like_function_signature(const std::string& line, std::string& function_name) {
    static const std::regex signature_with_brace(
        R"(([~A-Za-z_][A-Za-z0-9_:<>~]*)\s*\([^;]*\)\s*(const)?\s*(noexcept)?\s*(->\s*[^ {]+)?\s*\{)"
    );
    std::smatch match;
    if (std::regex_search(line, match, signature_with_brace) && match.size() > 1) {
        const std::string name = match[1].str();
        const std::string lowered = to_lower(name);
        if (lowered != "if" && lowered != "for" && lowered != "while" && lowered != "switch" &&
            lowered != "catch") {
            function_name = name;
            return true;
        }
    }
    return false;
}

bool looks_like_function_prefix(const std::string& line, std::string& function_name) {
    static const std::regex signature_prefix(
        R"(([~A-Za-z_][A-Za-z0-9_:<>~]*)\s*\([^;]*\)\s*(const)?\s*(noexcept)?\s*(->\s*[^ {]+)?\s*$)"
    );
    std::smatch match;
    if (std::regex_search(line, match, signature_prefix) && match.size() > 1) {
        const std::string name = match[1].str();
        const std::string lowered = to_lower(name);
        if (lowered != "if" && lowered != "for" && lowered != "while" && lowered != "switch" &&
            lowered != "catch") {
            function_name = name;
            return true;
        }
    }
    return false;
}

int control_flow_cost(const std::string& line) {
    return count_matches(line, std::regex(R"(\bif\s*\()")) + count_matches(line, std::regex(R"(\bfor\s*\()")) +
           count_matches(line, std::regex(R"(\bwhile\s*\()")) +
           count_matches(line, std::regex(R"(\bcase\b)")) + count_matches(line, std::regex(R"(\bcatch\b)")) +
           count_matches(line, std::regex(R"(&&)")) + count_matches(line, std::regex(R"(\|\|)")) +
           count_matches(line, std::regex(R"(\?)"));
}

SourceAnalysis analyze_source(const fs::path& source_root) {
    SourceAnalysis analysis;
    const auto files = collect_source_files(source_root);
    analysis.scored_files = static_cast<int>(files.size());

    std::map<std::string, std::vector<FunctionInfo>> per_file_functions;

    for (const auto& path : files) {
        const std::string text = read_text(path);
        const auto relative = fs::relative(path, source_root).generic_string();
        const auto extension = path.extension().string();

        if (path.string().find((source_root / "src").string()) == 0) {
            ++analysis.runtime_files;
        }
        if (path.string().find((source_root / "include").string()) == 0) {
            ++analysis.public_headers;
        }

        const int lines = count_lines(text);
        const int meaningful_lines = count_meaningful_lines(text);
        analysis.line_count += lines;
        analysis.meaningful_line_count += meaningful_lines;

        if (extension == ".cpp" && lines > 250) {
            ++analysis.oversized_runtime_files;
        }
        if ((extension == ".hpp" || extension == ".h") && lines > 180) {
            ++analysis.oversized_headers;
        }

        if (text.find("TEST(") != std::string::npos || text.find("EXPECT_") != std::string::npos ||
            text.find("<gtest") != std::string::npos || text.find("assert(") != std::string::npos) {
            ++analysis.runtime_test_mixing_count;
        }

        std::istringstream stream(text);
        bool inside_function = false;
        bool pending_signature = false;
        std::string pending_name;
        std::string current_name;
        int brace_depth = 0;
        int current_start = 0;
        int current_lines = 0;
        int current_complexity = 1;

        for (int line_number = 1; !stream.eof(); ++line_number) {
            std::string line;
            std::getline(stream, line);
            const auto stripped = trim(line);

            if (!inside_function) {
                std::string detected_name;
                if (looks_like_function_signature(stripped, detected_name)) {
                    inside_function = true;
                    current_name = detected_name;
                    current_start = line_number;
                    current_lines = 1;
                    current_complexity = 1 + control_flow_cost(stripped);
                    brace_depth = count_matches(stripped, std::regex(R"(\{)")) -
                                  count_matches(stripped, std::regex(R"(\})"));
                } else if (pending_signature && stripped.find('{') != std::string::npos) {
                    inside_function = true;
                    current_name = pending_name;
                    current_start = line_number;
                    current_lines = 1;
                    current_complexity = 1 + control_flow_cost(stripped);
                    brace_depth = count_matches(stripped, std::regex(R"(\{)")) -
                                  count_matches(stripped, std::regex(R"(\})"));
                    pending_signature = false;
                    pending_name.clear();
                } else {
                    pending_signature = looks_like_function_prefix(stripped, pending_name);
                }
            } else {
                ++current_lines;
                current_complexity += control_flow_cost(stripped);
                brace_depth += count_matches(stripped, std::regex(R"(\{)"));
                brace_depth -= count_matches(stripped, std::regex(R"(\})"));

                if (brace_depth <= 0) {
                    FunctionInfo function;
                    function.file = relative;
                    function.name = current_name;
                    function.start_line = current_start;
                    function.line_count = current_lines;
                    function.complexity = current_complexity;
                    function.grade = std::max(0.0,
                                              100.0 - static_cast<double>(std::max(0, current_complexity - 1) * 5) -
                                                  static_cast<double>(std::max(0, current_lines - 30)));
                    function.severe =
                        function.complexity >= 15 || function.line_count >= 100 || function.grade < 50.0;
                    per_file_functions[relative].push_back(function);
                    inside_function = false;
                    current_name.clear();
                    current_start = 0;
                    current_lines = 0;
                    current_complexity = 1;
                    brace_depth = 0;
                }
            }
        }
    }

    std::vector<FunctionInfo> all_functions;
    std::vector<double> file_grades;
    int files_without_severe = 0;

    for (const auto& [file, functions] : per_file_functions) {
        (void)file;
        if (functions.empty()) {
            file_grades.push_back(100.0);
            ++files_without_severe;
            continue;
        }

        bool severe_in_file = false;
        double grade_sum = 0.0;
        for (const auto& function : functions) {
            all_functions.push_back(function);
            grade_sum += function.grade;
            if (function.severe) {
                severe_in_file = true;
            }
        }
        file_grades.push_back(grade_sum / static_cast<double>(functions.size()));
        if (!severe_in_file) {
            ++files_without_severe;
        }
    }

    analysis.function_count = static_cast<int>(all_functions.size());
    if (!file_grades.empty()) {
        analysis.per_file_grade_average =
            std::accumulate(file_grades.begin(), file_grades.end(), 0.0) / static_cast<double>(file_grades.size());
        analysis.files_without_severe_hotspots_pct =
            100.0 * static_cast<double>(files_without_severe) / static_cast<double>(file_grades.size());
    }

    std::sort(all_functions.begin(), all_functions.end(), [](const FunctionInfo& lhs, const FunctionInfo& rhs) {
        if (lhs.grade != rhs.grade) {
            return lhs.grade < rhs.grade;
        }
        if (lhs.complexity != rhs.complexity) {
            return lhs.complexity > rhs.complexity;
        }
        return lhs.line_count > rhs.line_count;
    });

    const std::size_t hotspot_count = std::min<std::size_t>(5, all_functions.size());
    double worst_sum = 0.0;
    for (std::size_t index = 0; index < hotspot_count; ++index) {
        analysis.hotspots.push_back(all_functions[index]);
        worst_sum += all_functions[index].grade;
    }
    if (hotspot_count > 0) {
        analysis.worst_function_grade_average = worst_sum / static_cast<double>(hotspot_count);
    }

    return analysis;
}

double clamp_score(const double value) {
    return std::max(0.0, std::min(100.0, value));
}

std::string grade_for_score(const double score) {
    if (score >= 90.0) {
        return "A";
    }
    if (score >= 80.0) {
        return "B";
    }
    if (score >= 70.0) {
        return "C";
    }
    if (score >= 60.0) {
        return "D";
    }
    return "F";
}

double budget_score(const double actual, const double budget) {
    if (budget <= 0.0) {
        return 0.0;
    }
    if (actual <= budget) {
        return 100.0;
    }
    const double ratio = actual / budget;
    return clamp_score(100.0 - ((ratio - 1.0) * 100.0));
}

std::string join_notes(const std::vector<std::string>& notes) {
    if (notes.empty()) {
        return {};
    }
    std::ostringstream joined;
    for (std::size_t index = 0; index < notes.size(); ++index) {
        if (index != 0) {
            joined << " ";
        }
        joined << notes[index];
    }
    return joined.str();
}

std::string hotspots_json(const std::vector<FunctionInfo>& hotspots) {
    std::ostringstream output;
    output << "[";
    for (std::size_t index = 0; index < hotspots.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        const auto& hotspot = hotspots[index];
        output << "{"
               << "\"file\":" << quote(hotspot.file) << ","
               << "\"function\":" << quote(hotspot.name) << ","
               << "\"line\":" << hotspot.start_line << ","
               << "\"line_count\":" << hotspot.line_count << ","
               << "\"complexity\":" << hotspot.complexity << ","
               << "\"grade\":" << format_double(hotspot.grade) << "}";
    }
    output << "]";
    return output.str();
}

std::string metrics_json(const std::vector<Metric>& metrics) {
    std::ostringstream output;
    output << "{";
    for (std::size_t index = 0; index < metrics.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        output << quote(metrics[index].name) << ":" << metrics[index].json_value;
    }
    output << "}";
    return output.str();
}

std::string lane_json(const Lane& lane) {
    std::ostringstream output;
    output << "{"
           << "\"slug\":" << quote(lane.slug) << ","
           << "\"title\":" << quote(lane.title) << ","
           << "\"status\":" << quote(lane.status) << ","
           << "\"score\":" << format_double(lane.score) << ","
           << "\"grade\":" << quote(lane.grade) << ","
           << "\"formula\":" << quote(lane.formula) << ","
           << "\"summary\":" << quote(lane.summary) << ","
           << "\"would_fail_gate\":" << json_bool(lane.would_fail_gate) << ","
           << "\"metrics\":" << metrics_json(lane.metrics) << ","
           << "\"findings\":" << json_string_array(lane.findings) << ","
           << "\"notes\":" << json_string_array(lane.notes) << ","
           << "\"artifacts\":" << json_string_array(lane.artifacts) << "}";
    return output.str();
}

Lane build_buildability_lane(const CliArgs& args,
                             const std::map<std::string, std::string>& metadata,
                             const std::map<std::string, std::string>& build_info) {
    Lane lane;
    lane.slug = "buildability";
    lane.title = "Buildability";
    lane.formula =
        "25% configure/build sanity + 25% app smoke + 20% repository metadata + 15% toolchain/C++20 target match + 15% packaging smoke";

    const bool configure_ok = as_int(metadata, "configure_exit", 1) == 0;
    const bool build_ok = as_int(metadata, "build_exit", 1) == 0;
    const bool smoke_ok = as_int(metadata, "smoke_exit", 1) == 0;
    const bool package_ok = as_int(metadata, "package_exit", 1) == 0;
    const bool cpack_available = as_bool(metadata, "cpack_available");
    const bool build_info_available = !build_info.empty();
    const bool cxx20_match = build_info.contains("cxx_standard") && build_info.at("cxx_standard") == "20";

    const std::array<fs::path, 12> required_files{
        args.source_root / "README.md",
        args.source_root / "CMakeLists.txt",
        args.source_root / "CMakePresets.json",
        args.source_root / "config/default.json",
        args.source_root / "config/performance-budgets.json",
        args.source_root / "config/dependency-policy.json",
        args.source_root / "docs/usage.md",
        args.source_root / "docs/reporting.md",
        args.source_root / "docs/debug-handoff.md",
        args.source_root / "docs/porting.md",
        args.source_root / "scripts/quality.sh",
        args.source_root / "scripts/quality.ps1"};

    int present_files = 0;
    for (const auto& file : required_files) {
        present_files += fs::exists(file) ? 1 : 0;
    }

    const double configure_build_score =
        (configure_ok && build_ok) ? 100.0 : (configure_ok || build_ok) ? 50.0 : 0.0;
    const double smoke_score = smoke_ok ? 100.0 : 0.0;
    const double metadata_score =
        100.0 * static_cast<double>(present_files) / static_cast<double>(required_files.size());
    const double toolchain_score = (build_info_available && cxx20_match) ? 100.0 : 0.0;
    const double package_score = package_ok ? 100.0 : 0.0;

    lane.score = clamp_score(0.25 * configure_build_score + 0.25 * smoke_score + 0.20 * metadata_score +
                             0.15 * toolchain_score + 0.15 * package_score);
    lane.grade = grade_for_score(lane.score);
    lane.status = (!configure_ok || !build_ok || !smoke_ok)
                      ? "failed"
                      : (!cpack_available || !package_ok) ? "degraded" : "passed";
    lane.summary = "Configure/build succeeded: " + std::string(configure_ok && build_ok ? "yes" : "no") +
                   "; smoke run succeeded: " + (smoke_ok ? std::string("yes") : std::string("no")) + ".";
    lane.would_fail_gate = lane.status == "failed" || lane.score < kAdvisoryGateScore;
    lane.metrics = {
        {"configure_build_score", json_number(configure_build_score)},
        {"smoke_score", json_number(smoke_score)},
        {"repository_metadata_score", json_number(metadata_score)},
        {"toolchain_score", json_number(toolchain_score)},
        {"packaging_score", json_number(package_score)},
        {"required_repository_files_present", json_int(present_files)},
        {"required_repository_files_total", json_int(static_cast<int>(required_files.size()))}};
    lane.artifacts = {"raw/cmake-configure-stdout.txt",
                      "raw/cmake-configure-stderr.txt",
                      "raw/cmake-build-stdout.txt",
                      "raw/cmake-build-stderr.txt",
                      "raw/app-smoke-stdout.txt",
                      "raw/app-smoke-stderr.txt",
                      "raw/package-build-stdout.txt",
                      "raw/package-build-stderr.txt"};

    if (!cpack_available) {
        lane.notes.push_back("cpack was not available, so packaging smoke could not run.");
    } else if (!package_ok) {
        lane.notes.push_back("packaging smoke failed or produced no package.");
    }
    if (!build_info_available) {
        lane.notes.push_back("build-info.txt was missing, so toolchain verification was incomplete.");
    } else if (!cxx20_match) {
        lane.notes.push_back("configured C++ standard did not resolve to C++20.");
    }
    return lane;
}

Lane build_static_lane(const fs::path& raw_dir, const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "static-correctness";
    lane.title = "Static Correctness";
    lane.formula = "60% linter/static-analysis issue score + 40% secondary analyzer score";

    const bool clang_tidy_available = as_bool(metadata, "clang_tidy_available");
    const bool clang_format_available = as_bool(metadata, "clang_format_available");
    const int tidy_issues = count_diagnostic_lines(raw_dir / "clang-tidy-stdout.txt") +
                            count_diagnostic_lines(raw_dir / "clang-tidy-stderr.txt");
    const int format_issues = count_diagnostic_lines(raw_dir / "clang-format-stdout.txt") +
                              count_diagnostic_lines(raw_dir / "clang-format-stderr.txt");

    const double analyzer_score =
        clang_tidy_available ? clamp_score(100.0 - static_cast<double>(tidy_issues * 5)) : 0.0;
    const double secondary_score =
        clang_format_available ? clamp_score(100.0 - static_cast<double>(format_issues * 20)) : 0.0;

    lane.score = clamp_score(0.60 * analyzer_score + 0.40 * secondary_score);
    lane.grade = grade_for_score(lane.score);
    lane.status = (!clang_tidy_available || !clang_format_available) ? "degraded" : "passed";
    lane.summary = "clang-tidy issues: " + std::to_string(tidy_issues) +
                   "; clang-format violations: " + std::to_string(format_issues) + ".";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"clang_tidy_issue_score", json_number(analyzer_score)},
                    {"clang_tidy_issue_count", json_int(tidy_issues)},
                    {"clang_format_score", json_number(secondary_score)},
                    {"clang_format_issue_count", json_int(format_issues)}};
    lane.artifacts = {"raw/clang-format-stdout.txt",
                      "raw/clang-format-stderr.txt",
                      "raw/clang-tidy-stdout.txt",
                      "raw/clang-tidy-stderr.txt"};

    if (!clang_format_available) {
        lane.notes.push_back("clang-format was not available.");
    }
    if (!clang_tidy_available) {
        lane.notes.push_back("clang-tidy was not available.");
    }
    if (tidy_issues > 0) {
        lane.findings.push_back("Static analysis reported issues that should be triaged before tightening gates.");
    }
    return lane;
}

Lane build_dynamic_lane(const fs::path& raw_dir, const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "dynamic-correctness";
    lane.title = "Dynamic Correctness";
    lane.formula = "100% test pass rate";

    const JUnitMetrics junit = parse_junit(raw_dir / "ctest-junit.xml");
    lane.score = junit.available ? clamp_score(junit.pass_rate) : 0.0;
    lane.grade = grade_for_score(lane.score);
    const bool tests_ok = as_int(metadata, "tests_exit", 1) == 0;
    lane.status = tests_ok ? (junit.available ? "passed" : "degraded") : "failed";
    lane.summary = junit.available ? ("Pass rate: " + format_double(junit.pass_rate) + "% across " +
                                      std::to_string(junit.tests) + " tests.")
                                   : "JUnit evidence was not available.";
    lane.would_fail_gate = lane.status == "failed" || lane.score < kAdvisoryGateScore;
    lane.metrics = {{"pass_rate", json_number(junit.pass_rate)},
                    {"tests", json_int(junit.tests)},
                    {"failures", json_int(junit.failures)}};
    lane.artifacts = {"raw/ctest-stdout.txt", "raw/ctest-stderr.txt", "raw/ctest-junit.xml"};
    if (!junit.available) {
        lane.notes.push_back("CTest JUnit output was missing.");
    }
    if (!tests_ok) {
        lane.findings.push_back("Routine test execution failed.");
    }
    return lane;
}

Lane build_adversarial_lane(const fs::path& raw_dir, const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "adversarial-robustness";
    lane.title = "Adversarial Robustness";
    lane.formula =
        "35% fuzz pass rate + 25% runtime line coverage under fuzz + 20% runtime function coverage + 20% runtime branch/region coverage";

    const bool fuzz_ok = as_int(metadata, "fuzz_exit", 1) == 0;
    const JUnitMetrics junit = parse_junit(raw_dir / "fuzz-junit.xml");
    const CoverageMetrics coverage = parse_coverage(raw_dir / "fuzz-coverage.json");
    const double pass_rate = junit.available ? junit.pass_rate : (fuzz_ok ? 100.0 : 0.0);
    lane.score = clamp_score(0.35 * pass_rate + 0.25 * coverage.line + 0.20 * coverage.functions +
                             0.20 * coverage.regions);
    lane.grade = grade_for_score(lane.score);
    lane.status = !fuzz_ok ? "failed" : (!coverage.available ? "degraded" : "passed");
    lane.summary = "Adversarial smoke " + std::string(fuzz_ok ? "completed" : "failed") +
                   "; fuzz coverage " + (coverage.available ? std::string("was recorded")
                                                            : std::string("was not recorded")) +
                   ".";
    lane.would_fail_gate = lane.status == "failed" || lane.score < kAdvisoryGateScore;
    lane.metrics = {{"pass_rate", json_number(pass_rate)},
                    {"line_coverage", json_number(coverage.line)},
                    {"function_coverage", json_number(coverage.functions)},
                    {"branch_or_region_coverage", json_number(coverage.regions)}};
    lane.artifacts = {"raw/fuzz-stdout.txt",
                      "raw/fuzz-stderr.txt",
                      "raw/fuzz-junit.xml",
                      "raw/fuzz-coverage.json",
                      "raw/fuzz-coverage.xml",
                      "raw/crashes"};
    if (!coverage.available) {
        lane.notes.push_back("Fuzz coverage evidence was unavailable. Build with Clang and llvm-cov to populate it.");
    }
    if (!fuzz_ok) {
        lane.findings.push_back("Adversarial smoke execution failed.");
    }
    return lane;
}

Lane build_coverage_lane(const fs::path& raw_dir) {
    Lane lane;
    lane.slug = "coverage";
    lane.title = "Coverage";
    lane.formula = "50% runtime line coverage + 30% runtime function coverage + 20% runtime branch/region coverage";

    const CoverageMetrics coverage = parse_coverage(raw_dir / "coverage.json");
    lane.score = clamp_score(0.50 * coverage.line + 0.30 * coverage.functions + 0.20 * coverage.regions);
    lane.grade = grade_for_score(lane.score);
    lane.status = coverage.available ? "passed" : "degraded";
    lane.summary = coverage.available ? ("Runtime coverage: line " + format_double(coverage.line) + "%, function " +
                                         format_double(coverage.functions) + "%, region/branch " +
                                         format_double(coverage.regions) + "%.")
                                     : "Coverage evidence was unavailable.";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"line_coverage", json_number(coverage.line)},
                    {"function_coverage", json_number(coverage.functions)},
                    {"branch_or_region_coverage", json_number(coverage.regions)}};
    lane.artifacts = {"raw/coverage.profraw",
                      "raw/coverage.profdata",
                      "raw/coverage.json",
                      "raw/coverage.xml"};
    if (!coverage.available) {
        lane.notes.push_back("Coverage requires a Clang build with llvm-profdata and llvm-cov.");
    }
    return lane;
}

Lane build_complexity_lane(const SourceAnalysis& analysis) {
    Lane lane;
    lane.slug = "complexity";
    lane.title = "Complexity";
    lane.formula =
        "50% average worst-function grade + 30% average per-file function grade + 20% files without severe hotspots";

    lane.score = clamp_score(0.50 * analysis.worst_function_grade_average + 0.30 * analysis.per_file_grade_average +
                             0.20 * analysis.files_without_severe_hotspots_pct);
    lane.grade = grade_for_score(lane.score);
    lane.status = analysis.function_count > 0 ? "passed" : "degraded";
    lane.summary = "Tracked " + std::to_string(analysis.function_count) +
                   " production functions for hotspot scoring.";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"average_worst_function_grade", json_number(analysis.worst_function_grade_average)},
                    {"average_per_file_function_grade", json_number(analysis.per_file_grade_average)},
                    {"files_without_severe_hotspots_pct", json_number(analysis.files_without_severe_hotspots_pct)},
                    {"function_count", json_int(analysis.function_count)},
                    {"hotspots", hotspots_json(analysis.hotspots)}};
    lane.artifacts = {"quality-report.json"};
    for (const auto& hotspot : analysis.hotspots) {
        if (hotspot.severe) {
            lane.findings.push_back("Hotspot: " + hotspot.file + ":" + std::to_string(hotspot.start_line) +
                                    " " + hotspot.name + " complexity=" + std::to_string(hotspot.complexity));
        }
    }
    if (analysis.function_count == 0) {
        lane.notes.push_back("No production functions were detected by the fallback complexity heuristic.");
    }
    return lane;
}

Lane build_clean_code_lane(const SourceAnalysis& analysis, const Lane& static_lane) {
    Lane lane;
    lane.slug = "clean-code";
    lane.title = "Clean Code";
    lane.formula = "80% structural cleanliness + 20% static-analysis issue score";

    const double structural_penalty = static_cast<double>(analysis.oversized_runtime_files * 15 +
                                                          analysis.oversized_headers * 12 +
                                                          analysis.runtime_test_mixing_count * 20);
    const double structural_score = clamp_score(100.0 - structural_penalty);
    lane.score = clamp_score(0.80 * structural_score + 0.20 * static_lane.score);
    lane.grade = grade_for_score(lane.score);
    lane.status = "passed";
    lane.summary = "Scored source scope stayed within src/ and include/ production files.";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"structural_cleanliness", json_number(structural_score)},
                    {"static_issue_score", json_number(static_lane.score)},
                    {"file_inventory", std::string("{\"runtime_files\":") + json_int(analysis.runtime_files) +
                                           ",\"public_headers\":" + json_int(analysis.public_headers) +
                                           ",\"scored_files\":" + json_int(analysis.scored_files) + "}"},
                    {"line_count", json_int(analysis.line_count)},
                    {"meaningful_line_count", json_int(analysis.meaningful_line_count)},
                    {"oversized_runtime_file_count", json_int(analysis.oversized_runtime_files)},
                    {"runtime_test_mixing_count", json_int(analysis.runtime_test_mixing_count)},
                    {"scored_source_scope", std::string("[\"src/**\",\"include/**\"]")}};
    lane.artifacts = {"quality-report.json"};
    if (analysis.oversized_runtime_files > 0) {
        lane.findings.push_back("Oversized runtime translation units detected.");
    }
    if (analysis.runtime_test_mixing_count > 0) {
        lane.findings.push_back("Test-only helpers or assertions leaked into production source.");
    }
    return lane;
}

Lane build_security_lane(const fs::path& raw_dir, const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "security";
    lane.title = "Security And Supply Chain";
    lane.formula = "60% dependency advisory score + 40% code security scan score";

    const bool osv_available = as_bool(metadata, "osv_scanner_available");
    const bool security_tidy_available = as_bool(metadata, "clang_tidy_security_available");
    const int osv_findings = count_osv_findings(raw_dir / "osv-scanner.json");
    const int security_findings = count_diagnostic_lines(raw_dir / "clang-tidy-security-stdout.txt") +
                                  count_diagnostic_lines(raw_dir / "clang-tidy-security-stderr.txt");

    const double dependency_score =
        osv_available ? clamp_score(100.0 - static_cast<double>(osv_findings * 20)) : 0.0;
    const double code_score =
        security_tidy_available ? clamp_score(100.0 - static_cast<double>(security_findings * 5)) : 0.0;

    lane.score = clamp_score(0.60 * dependency_score + 0.40 * code_score);
    lane.grade = grade_for_score(lane.score);
    lane.status = (!osv_available || !security_tidy_available) ? "degraded" : "passed";
    lane.summary = "OSV findings: " + std::to_string(osv_findings) +
                   "; clang-tidy security findings: " + std::to_string(security_findings) + ".";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"dependency_advisory_score", json_number(dependency_score)},
                    {"dependency_finding_count", json_int(osv_findings)},
                    {"code_security_score", json_number(code_score)},
                    {"code_security_finding_count", json_int(security_findings)}};
    lane.artifacts = {"raw/osv-scanner.json",
                      "raw/osv-scanner-stdout.txt",
                      "raw/osv-scanner-stderr.txt",
                      "raw/clang-tidy-security-stdout.txt",
                      "raw/clang-tidy-security-stderr.txt"};
    if (!osv_available) {
        lane.notes.push_back("OSV-Scanner was not available.");
    }
    if (!security_tidy_available) {
        lane.notes.push_back("clang-tidy security checks were not available.");
    }
    if (osv_findings > 0 || security_findings > 0) {
        lane.findings.push_back("Security-related findings were reported by the available scanners.");
    }
    return lane;
}

Lane build_documentation_lane(const CliArgs& args, const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "documentation";
    lane.title = "Documentation";
    lane.formula = "85% required-doc publication coverage + 15% API documentation coverage";

    const std::array<fs::path, 5> required_docs{args.source_root / "README.md",
                                                args.source_root / "docs/reporting.md",
                                                args.source_root / "docs/usage.md",
                                                args.source_root / "docs/debug-handoff.md",
                                                args.source_root / "docs/porting.md"};
    int present = 0;
    for (const auto& file : required_docs) {
        present += fs::exists(file) ? 1 : 0;
    }

    const bool doxygen_available = as_bool(metadata, "doxygen_available");
    const bool api_docs_present = fs::exists(args.report_root / "raw/doxygen/html/index.html");
    const double required_doc_score = 100.0 * static_cast<double>(present) / static_cast<double>(required_docs.size());
    const double api_doc_score = (doxygen_available && api_docs_present) ? 100.0 : 0.0;

    lane.score = clamp_score(0.85 * required_doc_score + 0.15 * api_doc_score);
    lane.grade = grade_for_score(lane.score);
    lane.status = (!doxygen_available || !api_docs_present) ? "degraded" : "passed";
    lane.summary = "Required docs present: " + std::to_string(present) + "/" +
                   std::to_string(required_docs.size()) + ".";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"required_doc_publication_coverage", json_number(required_doc_score)},
                    {"api_documentation_coverage", json_number(api_doc_score)}};
    lane.artifacts = {"raw/doxygen-stdout.txt", "raw/doxygen-stderr.txt", "raw/doxygen/html/index.html"};
    if (!doxygen_available) {
        lane.notes.push_back("Doxygen was not available.");
    } else if (!api_docs_present) {
        lane.notes.push_back("Doxygen did not emit HTML documentation.");
    }
    return lane;
}

Lane build_diagnosability_lane(const CliArgs& args) {
    Lane lane;
    lane.slug = "diagnosability";
    lane.title = "Operational Diagnosability";
    lane.formula =
        "30% diagnostics bundle + 25% structured logs + 20% machine-readable report + 15% subsystem timings + 10% stable paths";

    const auto diagnostics_text = read_text(args.report_root / "runtime/diagnostics.json");
    const auto log_text = read_text(args.report_root / "runtime/application.log");
    const bool diagnostics_bundle = !diagnostics_text.empty();
    const bool structured_logs = !log_text.empty() && count_json_log_lines(log_text) > 0;
    const bool subsystem_timings = diagnostics_text.find("\"timings\"") != std::string::npos;
    const bool stable_paths = fs::exists(args.report_root / "raw") && fs::exists(args.report_root / "runtime");

    const double diagnostics_score = diagnostics_bundle ? 100.0 : 0.0;
    const double logs_score = structured_logs ? 100.0 : 0.0;
    const double machine_score = 100.0;
    const double timings_score = subsystem_timings ? 100.0 : 0.0;
    const double paths_score = stable_paths ? 100.0 : 0.0;

    lane.score = clamp_score(0.30 * diagnostics_score + 0.25 * logs_score + 0.20 * machine_score +
                             0.15 * timings_score + 0.10 * paths_score);
    lane.grade = grade_for_score(lane.score);
    lane.status = diagnostics_bundle && structured_logs ? "passed" : "failed";
    lane.summary = "Diagnostics bundle " + std::string(diagnostics_bundle ? "present" : "missing") +
                   "; structured log " + std::string(structured_logs ? "present" : "missing") + ".";
    lane.would_fail_gate = lane.status == "failed" || lane.score < kAdvisoryGateScore;
    lane.metrics = {{"diagnostics_bundle", json_number(diagnostics_score)},
                    {"structured_logs", json_number(logs_score)},
                    {"machine_readable_report", json_number(machine_score)},
                    {"subsystem_timings", json_number(timings_score)},
                    {"stable_paths", json_number(paths_score)}};
    lane.artifacts = {"runtime/diagnostics.json", "runtime/application.log"};
    if (!diagnostics_bundle) {
        lane.findings.push_back("Smoke run did not emit a diagnostics bundle.");
    }
    if (!structured_logs) {
        lane.findings.push_back("Smoke run did not emit structured JSON logs.");
    }
    return lane;
}

Lane build_performance_lane(const CliArgs& args) {
    Lane lane;
    lane.slug = "performance";
    lane.title = "Performance And Resource Budgets";
    lane.formula =
        "30% average latency budget + 25% p95 latency budget + 20% hot-path latency budget + 25% peak memory budget";

    const BenchmarkMetrics benchmark = parse_benchmark(args.report_root / "raw/performance-benchmark.json");
    const BudgetMetrics budgets = parse_budgets(args.source_root / "config/performance-budgets.json");

    const double average_score = (benchmark.available && budgets.available)
                                     ? budget_score(benchmark.average_latency_ms, budgets.average_latency_ms_budget)
                                     : 0.0;
    const double p95_score = (benchmark.available && budgets.available)
                                 ? budget_score(benchmark.p95_latency_ms, budgets.p95_latency_ms_budget)
                                 : 0.0;
    const double hot_path_score = (benchmark.available && budgets.available)
                                      ? budget_score(benchmark.hot_path_latency_ms, budgets.hot_path_latency_ms_budget)
                                      : 0.0;
    const double memory_score = (benchmark.available && budgets.available)
                                    ? budget_score(benchmark.peak_memory_bytes, budgets.peak_memory_bytes_budget)
                                    : 0.0;

    lane.score =
        clamp_score(0.30 * average_score + 0.25 * p95_score + 0.20 * hot_path_score + 0.25 * memory_score);
    lane.grade = grade_for_score(lane.score);
    lane.status = (benchmark.available && budgets.available) ? "passed" : "degraded";
    lane.summary = benchmark.available ? ("average=" + format_double(benchmark.average_latency_ms) +
                                          "ms, p95=" + format_double(benchmark.p95_latency_ms) + "ms.")
                                       : "Performance benchmark evidence was unavailable.";
    lane.would_fail_gate = lane.score < kAdvisoryGateScore;
    lane.metrics = {{"average_latency_budget_score", json_number(average_score)},
                    {"p95_latency_budget_score", json_number(p95_score)},
                    {"hot_path_latency_budget_score", json_number(hot_path_score)},
                    {"peak_memory_budget_score", json_number(memory_score)},
                    {"average_latency_ms", json_number(benchmark.average_latency_ms)},
                    {"p95_latency_ms", json_number(benchmark.p95_latency_ms)},
                    {"hot_path_name", quote(benchmark.hot_path_name)},
                    {"hot_path_latency_ms", json_number(benchmark.hot_path_latency_ms)},
                    {"peak_memory_bytes", json_number(benchmark.peak_memory_bytes)}};
    lane.artifacts = {"raw/performance-benchmark.json"};
    if (!benchmark.available) {
        lane.notes.push_back("Benchmark JSON was not produced.");
    }
    if (!budgets.available) {
        lane.notes.push_back("Performance budgets were not readable.");
    }
    return lane;
}

std::string coverage_xml(const CoverageMetrics& coverage) {
    std::ostringstream output;
    output << "<coverage line-rate=\"" << std::fixed << std::setprecision(4) << coverage.line / 100.0
           << "\" branch-rate=\"" << coverage.regions / 100.0 << "\">"
           << "<totals lines=\"" << coverage.line << "\" functions=\"" << coverage.functions
           << "\" regions=\"" << coverage.regions << "\"/></coverage>\n";
    return output.str();
}

CliArgs parse_args(int argc, char** argv) {
    CliArgs args;
    for (int index = 1; index < argc; ++index) {
        const std::string flag = argv[index];
        if (flag == "--source-root" && index + 1 < argc) {
            args.source_root = argv[++index];
        } else if (flag == "--build-root" && index + 1 < argc) {
            args.build_root = argv[++index];
        } else if (flag == "--report-root" && index + 1 < argc) {
            args.report_root = argv[++index];
        } else if (flag == "--history-label" && index + 1 < argc) {
            args.history_label = argv[++index];
        } else if (flag == "--deep-mode") {
            args.deep_mode = true;
        }
    }
    return args;
}

std::string planned_deep_checks_json(const fs::path& source_root) {
    const bool mutation_script = fs::exists(source_root / "scripts/mutation.sh");
    std::ostringstream output;
    output << "["
           << "{\"slug\":\"mutation\",\"title\":\"Mutation Testing\",\"status\":"
           << quote(mutation_script ? "configured" : "missing")
           << ",\"notes\":" << quote("Run scripts/mutation.sh to populate reports/mutation/summary.json") << "},"
           << "{\"slug\":\"asan-ubsan\",\"title\":\"ASan/UBSan\",\"status\":\"configured\",\"notes\":"
           << quote("Use the asan-ubsan preset for deeper dynamic evidence.") << "},"
           << "{\"slug\":\"tsan\",\"title\":\"ThreadSanitizer\",\"status\":\"configured\",\"notes\":"
           << quote("Use the tsan preset when the downstream repository introduces concurrency.") << "},"
           << "{\"slug\":\"extended-fuzz\",\"title\":\"Extended Fuzzing\",\"status\":\"configured\",\"notes\":"
           << quote("Expand the adversarial smoke executable into longer-running libFuzzer or AFL++ campaigns.") << "}"
           << "]";
    return output.str();
}

std::string known_gaps_json(const std::vector<Lane>& lanes) {
    std::ostringstream output;
    output << "[";
    bool first = true;
    for (const auto& lane : lanes) {
        if (lane.notes.empty()) {
            continue;
        }
        if (!first) {
            output << ",";
        }
        first = false;
        output << "{"
               << "\"slug\":" << quote(lane.slug) << ","
               << "\"title\":" << quote(lane.title) << ","
               << "\"detail\":" << quote(join_notes(lane.notes)) << "}";
    }
    output << "]";
    return output.str();
}

std::string artifacts_json() {
    return "{\"json\":\"quality-report.json\",\"html\":\"index.html\",\"png\":\"score-summary.png\","
           "\"raw_dir\":\"raw\",\"runtime_dir\":\"runtime\"}";
}

std::string html_for_report(const std::string& overall_score,
                            const std::string& overall_grade,
                            const std::vector<Lane>& lanes,
                            const std::string& history_label) {
    std::ostringstream html;
    html << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\">"
         << "<title>SaferCpp Quality Report</title>"
         << "<style>"
         << "body{font-family:Segoe UI,Arial,sans-serif;background:#f4f1ea;color:#182028;margin:0;padding:2rem;}"
         << ".hero{background:linear-gradient(135deg,#f7d8a8,#d2e7de);padding:1.5rem;border-radius:18px;}"
         << ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:1rem;margin-top:1.5rem;}"
         << ".card{background:#fff;border-radius:16px;padding:1rem;box-shadow:0 8px 20px rgba(0,0,0,.08);}"
         << ".status{font-weight:700;text-transform:uppercase;font-size:.8rem;letter-spacing:.06em;}"
         << ".passed{color:#1f6f43;}.degraded{color:#8a6100;}.failed{color:#a83f39;}"
         << "code{background:#eef2f4;padding:.1rem .3rem;border-radius:6px;}"
         << "ul{padding-left:1.2rem;}li{margin:.25rem 0;}"
         << "</style></head><body>";
    html << "<section class=\"hero\"><h1>SaferCpp Quality Report</h1>"
         << "<p>Overall advisory score: <strong>" << overall_score << "</strong> (<strong>" << overall_grade
         << "</strong>)</p>"
         << "<p>History label: <code>" << json_escape(history_label) << "</code></p></section>";
    html << "<section class=\"grid\">";
    for (const auto& lane : lanes) {
        html << "<article class=\"card\"><div class=\"status " << lane.status << "\">" << lane.status
             << "</div><h2>" << lane.title << "</h2><p><strong>Score:</strong> " << format_double(lane.score)
             << " (" << lane.grade << ")</p><p>" << lane.summary << "</p><p><strong>Formula:</strong> "
             << lane.formula << "</p>";
        if (!lane.findings.empty()) {
            html << "<p><strong>Findings</strong></p><ul>";
            for (const auto& finding : lane.findings) {
                html << "<li>" << json_escape(finding) << "</li>";
            }
            html << "</ul>";
        }
        if (!lane.notes.empty()) {
            html << "<p><strong>Notes</strong></p><ul>";
            for (const auto& note : lane.notes) {
                html << "<li>" << json_escape(note) << "</li>";
            }
            html << "</ul>";
        }
        html << "</article>";
    }
    html << "</section></body></html>";
    return html.str();
}

uint32_t crc32(const std::vector<std::uint8_t>& data) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const auto byte : data) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t mask = (crc & 1U) ? 0xEDB88320U : 0U;
            crc = (crc >> 1U) ^ mask;
        }
    }
    return ~crc;
}

uint32_t adler32(const std::vector<std::uint8_t>& data) {
    constexpr std::uint32_t mod = 65521U;
    std::uint32_t a = 1U;
    std::uint32_t b = 0U;
    for (const auto byte : data) {
        a = (a + byte) % mod;
        b = (b + a) % mod;
    }
    return (b << 16U) | a;
}

void append_u32(std::vector<std::uint8_t>& bytes, const std::uint32_t value) {
    bytes.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU));
}

void append_chunk(std::vector<std::uint8_t>& png,
                  const std::string& name,
                  const std::vector<std::uint8_t>& data) {
    append_u32(png, static_cast<std::uint32_t>(data.size()));
    std::vector<std::uint8_t> crc_payload(name.begin(), name.end());
    png.insert(png.end(), name.begin(), name.end());
    png.insert(png.end(), data.begin(), data.end());
    crc_payload.insert(crc_payload.end(), data.begin(), data.end());
    append_u32(png, crc32(crc_payload));
}

std::vector<std::uint8_t> deflate_uncompressed(const std::vector<std::uint8_t>& raw) {
    std::vector<std::uint8_t> compressed{0x78U, 0x01U};
    std::size_t offset = 0;
    while (offset < raw.size()) {
        const std::size_t remaining = raw.size() - offset;
        const std::uint16_t block = static_cast<std::uint16_t>(std::min<std::size_t>(65535U, remaining));
        const bool is_last = (offset + block) == raw.size();
        compressed.push_back(is_last ? 0x01U : 0x00U);
        compressed.push_back(static_cast<std::uint8_t>(block & 0xFFU));
        compressed.push_back(static_cast<std::uint8_t>((block >> 8U) & 0xFFU));
        const std::uint16_t nlen = static_cast<std::uint16_t>(~block);
        compressed.push_back(static_cast<std::uint8_t>(nlen & 0xFFU));
        compressed.push_back(static_cast<std::uint8_t>((nlen >> 8U) & 0xFFU));
        compressed.insert(compressed.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
                          raw.begin() + static_cast<std::ptrdiff_t>(offset + block));
        offset += block;
    }
    append_u32(compressed, adler32(raw));
    return compressed;
}

struct Color {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
    std::uint8_t a;
};

void set_pixel(std::vector<std::uint8_t>& pixels, const int width, const int x, const int y, const Color color) {
    const std::size_t index = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                               static_cast<std::size_t>(x)) *
                              4U;
    if (index + 3U >= pixels.size()) {
        return;
    }
    pixels[index] = color.r;
    pixels[index + 1U] = color.g;
    pixels[index + 2U] = color.b;
    pixels[index + 3U] = color.a;
}

void fill_rect(std::vector<std::uint8_t>& pixels,
               const int width,
               const int height,
               const int x,
               const int y,
               const int rect_width,
               const int rect_height,
               const Color color) {
    for (int row = std::max(0, y); row < std::min(height, y + rect_height); ++row) {
        for (int column = std::max(0, x); column < std::min(width, x + rect_width); ++column) {
            set_pixel(pixels, width, column, row, color);
        }
    }
}

Color score_color(const Lane& lane) {
    if (lane.status == "failed") {
        return {187, 72, 62, 255};
    }
    if (lane.status == "degraded") {
        return {210, 154, 54, 255};
    }
    if (lane.score >= 85.0) {
        return {52, 132, 82, 255};
    }
    if (lane.score >= 70.0) {
        return {92, 146, 64, 255};
    }
    return {182, 118, 44, 255};
}

bool write_png_summary(const fs::path& path, const std::vector<Lane>& lanes, const double overall_score) {
    constexpr int width = 960;
    const int height = 80 + static_cast<int>(lanes.size()) * 46;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width * height * 4), 255U);

    fill_rect(pixels, width, height, 0, 0, width, height, {244, 241, 234, 255});
    fill_rect(pixels, width, height, 32, 24, 896, 24, {215, 221, 227, 255});
    fill_rect(pixels, width, height, 32, 24, static_cast<int>(overall_score / 100.0 * 896.0), 24,
              {28, 101, 158, 255});

    for (std::size_t index = 0; index < lanes.size(); ++index) {
        const int y = 64 + static_cast<int>(index) * 46;
        fill_rect(pixels, width, height, 48, y, 864, 18, {223, 227, 231, 255});
        fill_rect(pixels,
                  width,
                  height,
                  48,
                  y,
                  static_cast<int>(lanes[index].score / 100.0 * 864.0),
                  18,
                  score_color(lanes[index]));
        if (lanes[index].would_fail_gate) {
            fill_rect(pixels, width, height, 24, y, 12, 18, {168, 63, 57, 255});
        } else {
            fill_rect(pixels, width, height, 24, y, 12, 18, {63, 128, 77, 255});
        }
    }

    std::vector<std::uint8_t> scanlines;
    scanlines.reserve(static_cast<std::size_t>((width * 4 + 1) * height));
    for (int row = 0; row < height; ++row) {
        scanlines.push_back(0U);
        const auto offset = static_cast<std::size_t>(row * width * 4);
        scanlines.insert(scanlines.end(),
                         pixels.begin() + static_cast<std::ptrdiff_t>(offset),
                         pixels.begin() + static_cast<std::ptrdiff_t>(offset + width * 4));
    }

    const auto compressed = deflate_uncompressed(scanlines);

    std::vector<std::uint8_t> png{137U, 80U, 78U, 71U, 13U, 10U, 26U, 10U};
    std::vector<std::uint8_t> ihdr;
    append_u32(ihdr, width);
    append_u32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8U);
    ihdr.push_back(6U);
    ihdr.push_back(0U);
    ihdr.push_back(0U);
    ihdr.push_back(0U);
    append_chunk(png, "IHDR", ihdr);
    append_chunk(png, "IDAT", compressed);
    append_chunk(png, "IEND", {});

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        return false;
    }
    output.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return static_cast<bool>(output);
}

}  // namespace

int main(int argc, char** argv) {
    const CliArgs args = parse_args(argc, argv);
    if (args.source_root.empty() || args.report_root.empty()) {
        std::cerr << "quality_reporter requires --source-root and --report-root\n";
        return 1;
    }

    const auto raw_dir = args.report_root / "raw";
    const auto metadata = parse_key_values(raw_dir / "command-metadata.txt");
    const auto build_info = parse_key_values(raw_dir / "build-info.txt");
    const SourceAnalysis source_analysis = analyze_source(args.source_root);

    Lane buildability = build_buildability_lane(args, metadata, build_info);
    Lane static_correctness = build_static_lane(raw_dir, metadata);
    Lane dynamic_correctness = build_dynamic_lane(raw_dir, metadata);
    Lane adversarial = build_adversarial_lane(raw_dir, metadata);
    Lane coverage = build_coverage_lane(raw_dir);
    Lane complexity = build_complexity_lane(source_analysis);
    Lane clean_code = build_clean_code_lane(source_analysis, static_correctness);
    Lane performance = build_performance_lane(args);
    Lane security = build_security_lane(raw_dir, metadata);
    Lane documentation = build_documentation_lane(args, metadata);
    Lane diagnosability = build_diagnosability_lane(args);

    const std::vector<std::pair<double, const Lane*>> weighted{
        {0.12, &buildability},
        {0.14, &static_correctness},
        {0.14, &dynamic_correctness},
        {0.10, &adversarial},
        {0.14, &coverage},
        {0.12, &complexity},
        {0.12, &clean_code},
        {0.10, &performance},
        {0.10, &security},
        {0.05, &documentation},
        {0.05, &diagnosability}};

    std::vector<Lane> lanes{buildability,
                            static_correctness,
                            dynamic_correctness,
                            adversarial,
                            coverage,
                            complexity,
                            clean_code,
                            performance,
                            security,
                            documentation,
                            diagnosability};

    int degraded_count = 0;
    int failed_count = 0;
    double overall_score = 0.0;
    for (const auto& [weight, lane] : weighted) {
        overall_score += weight * lane->score;
        degraded_count += lane->status == "degraded" ? 1 : 0;
        failed_count += lane->status == "failed" ? 1 : 0;
    }
    overall_score = clamp_score(overall_score);
    const std::string overall_grade = grade_for_score(overall_score);
    const std::string overall_status = failed_count > 0 ? "failed" : degraded_count > 0 ? "degraded" : "passed";
    const bool overall_would_fail = overall_status == "failed" || overall_score < kAdvisoryGateScore;

    const CoverageMetrics runtime_coverage = parse_coverage(raw_dir / "coverage.json");
    if (runtime_coverage.available) {
        write_text(raw_dir / "coverage.xml", coverage_xml(runtime_coverage));
    }
    const CoverageMetrics fuzz_coverage = parse_coverage(raw_dir / "fuzz-coverage.json");
    if (fuzz_coverage.available) {
        write_text(raw_dir / "fuzz-coverage.xml", coverage_xml(fuzz_coverage));
    }

    std::ostringstream report;
    report << "{";
    report << "\"metadata\":{"
           << "\"project\":" << quote("SaferCpp") << ","
           << "\"platform\":" << quote(platform_name()) << ","
           << "\"history_label\":" << quote(args.history_label) << ","
           << "\"deep_mode\":" << json_bool(args.deep_mode) << ","
           << "\"git_commit\":" << quote(metadata.contains("git_commit") ? metadata.at("git_commit") : "unknown") << ","
           << "\"compiler_id\":" << quote(build_info.contains("compiler_id") ? build_info.at("compiler_id") : "unknown")
           << ","
           << "\"compiler_version\":"
           << quote(build_info.contains("compiler_version") ? build_info.at("compiler_version") : "unknown") << ","
           << "\"cxx_standard\":"
           << quote(build_info.contains("cxx_standard") ? build_info.at("cxx_standard") : "unknown") << ","
           << "\"source_root\":" << quote(args.source_root.generic_string()) << ","
           << "\"report_root\":" << quote(args.report_root.generic_string()) << "},";
    report << "\"overall\":{"
           << "\"status\":" << quote(overall_status) << ","
           << "\"score\":" << format_double(overall_score) << ","
           << "\"grade\":" << quote(overall_grade) << ","
           << "\"formula\":" << quote("weighted average of routine lanes using configured weights") << ","
           << "\"summary\":"
           << quote("Advisory quality score with " + std::to_string(degraded_count) + " degraded lanes and " +
                    std::to_string(failed_count) + " failed lanes.") << ","
           << "\"would_fail_gate\":" << json_bool(overall_would_fail) << "},";
    report << "\"quality_vector\":[";
    for (std::size_t index = 0; index < weighted.size(); ++index) {
        if (index != 0) {
            report << ",";
        }
        const auto& [weight, lane] = weighted[index];
        report << "{"
               << "\"slug\":" << quote(lane->slug) << ","
               << "\"score\":" << format_double(lane->score) << ","
               << "\"grade\":" << quote(lane->grade) << ","
               << "\"weight\":" << format_double(weight) << ","
               << "\"weighted_score\":" << format_double(weight * lane->score) << "}";
    }
    report << "],";
    report << "\"lanes\":[";
    for (std::size_t index = 0; index < lanes.size(); ++index) {
        if (index != 0) {
            report << ",";
        }
        report << lane_json(lanes[index]);
    }
    report << "],";
    report << "\"known_gaps\":" << known_gaps_json(lanes) << ",";
    report << "\"planned_deep_checks\":" << planned_deep_checks_json(args.source_root) << ",";
    report << "\"artifacts\":" << artifacts_json();
    report << "}\n";

    if (!write_text(args.report_root / "quality-report.json", report.str())) {
        std::cerr << "Unable to write quality-report.json\n";
        return 1;
    }

    if (!write_text(args.report_root / "index.html",
                    html_for_report(format_double(overall_score), overall_grade, lanes, args.history_label))) {
        std::cerr << "Unable to write index.html\n";
        return 1;
    }

    if (!write_png_summary(args.report_root / "score-summary.png", lanes, overall_score)) {
        std::cerr << "Unable to write score-summary.png\n";
        return 1;
    }

    return 0;
}
