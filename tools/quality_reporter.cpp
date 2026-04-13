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
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct Metric {
    std::string name;
    std::string json_value;
};

struct Artifact {
    std::string label;
    std::string path;
};

struct Lane {
    std::string slug;
    std::string title;
    std::string status;
    std::optional<double> score{};
    std::optional<std::string> grade{};
    std::string formula;
    std::string summary;
    bool would_fail_gate{false};
    std::vector<Metric> metrics;
    std::vector<std::string> findings;
    std::vector<std::string> notes;
    std::vector<Artifact> artifacts;
};

struct CoverageMetrics {
    bool available{false};
    double line{0.0};
    double functions{0.0};
    double regions{0.0};
};

struct CoverageFileMetrics {
    std::string path;
    double line{0.0};
    double functions{0.0};
    double regions{0.0};
    std::optional<double> line_threshold{};
    std::optional<double> function_threshold{};
    bool would_fail_gate{false};
};

struct CoverageReport {
    CoverageMetrics totals{};
    std::vector<CoverageFileMetrics> per_file;
    std::vector<std::string> reached_files;
    std::vector<std::string> critical_findings;
};

struct JUnitMetrics {
    bool available{false};
    int tests{0};
    int failures{0};
    int skipped{0};
    double pass_rate{0.0};
    std::vector<std::string> test_names;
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

struct FuzzTargetInfo {
    std::string name;
    std::string ingress;
    int corpus_file_count{0};
    int replay_case_count{0};
    int replay_case_pass_count{0};
    int generated_case_count{0};
    int executed_case_count{0};
    int rejected_case_count{0};
    int warning_case_count{0};
    int interesting_case_count{0};
    std::vector<std::string> observed_categories;
    std::vector<std::string> corpus_files;
};

struct FuzzReport {
    bool available{false};
    std::vector<FuzzTargetInfo> targets;
};

struct MutationSummary {
    bool artifact_present{false};
    bool completed{false};
    std::optional<double> score{};
    int killed{0};
    int survived{0};
    int suspicious{0};
    int timed_out{0};
    std::vector<std::string> notes;
    std::string summary;
    std::vector<Artifact> artifacts;
};

struct DiagnosticsSummary {
    bool bundle_present{false};
    bool valid_json{false};
    bool timings_present{false};
    bool findings_present{false};
    std::string service_name;
    std::string generated_at;
    double average_latency_ms{0.0};
    double p95_latency_ms{0.0};
    double hot_path_latency_ms{0.0};
    double total_duration_ms{0.0};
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
    int oclint_function_count{0};
    int heuristic_completion_count{0};
    std::string complexity_evidence_engine{"heuristic"};
    std::vector<FunctionInfo> functions;
    std::vector<FunctionInfo> hotspots;
};

struct CliArgs {
    fs::path source_root;
    fs::path build_root;
    fs::path report_root;
    std::string history_label{"manual"};
    bool deep_mode{false};
};

struct ToolAvailability {
    std::string slug;
    std::string title;
    std::string expected_in;
    bool available{false};
    std::vector<std::string> impacted_lanes;
    std::string note;
};

struct CoverageThreshold {
    double line{0.0};
    double function{0.0};
};

bool write_telemetry_png(const fs::path& path, const DiagnosticsSummary& summary);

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

struct JsonValue {
    enum class Kind {
        null_value,
        boolean,
        number,
        string,
        array,
        object,
    };

    Kind kind{Kind::null_value};
    bool boolean_value{false};
    double number_value{0.0};
    std::string string_value;
    std::vector<JsonValue> array_value;
    std::map<std::string, JsonValue> object_value;

    [[nodiscard]] bool is_object() const { return kind == Kind::object; }
    [[nodiscard]] bool is_array() const { return kind == Kind::array; }
    [[nodiscard]] bool is_string() const { return kind == Kind::string; }
    [[nodiscard]] bool is_number() const { return kind == Kind::number; }
    [[nodiscard]] bool is_boolean() const { return kind == Kind::boolean; }
    [[nodiscard]] const JsonValue* get(std::string_view key) const {
        if (!is_object()) {
            return nullptr;
        }
        const auto found = object_value.find(std::string(key));
        return found == object_value.end() ? nullptr : &found->second;
    }
    [[nodiscard]] const JsonValue* at(const std::size_t index) const {
        if (!is_array() || index >= array_value.size()) {
            return nullptr;
        }
        return &array_value[index];
    }
};

class JsonParser {
  public:
    explicit JsonParser(std::string_view text) : text_(text) {}

    JsonValue parse() {
        skip_whitespace();
        JsonValue value = parse_value();
        skip_whitespace();
        if (position_ != text_.size()) {
            throw std::runtime_error("trailing JSON content");
        }
        return value;
    }

  private:
    std::string_view text_;
    std::size_t position_{0};

    [[nodiscard]] char peek() const {
        return position_ < text_.size() ? text_[position_] : '\0';
    }

    char consume() {
        if (position_ >= text_.size()) {
            throw std::runtime_error("unexpected end of JSON");
        }
        return text_[position_++];
    }

    void skip_whitespace() {
        while (position_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[position_])) != 0) {
            ++position_;
        }
    }

    void expect(std::string_view token) {
        if (text_.substr(position_, token.size()) != token) {
            throw std::runtime_error("unexpected JSON token");
        }
        position_ += token.size();
    }

    static void append_codepoint(std::string& output, const unsigned int codepoint) {
        if (codepoint <= 0x7FU) {
            output.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7FFU) {
            output.push_back(static_cast<char>(0xC0U | ((codepoint >> 6U) & 0x1FU)));
            output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        } else {
            output.push_back(static_cast<char>(0xE0U | ((codepoint >> 12U) & 0x0FU)));
            output.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
            output.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        }
    }

    JsonValue parse_value() {
        skip_whitespace();
        const char current = peek();
        if (current == '{') {
            return parse_object();
        }
        if (current == '[') {
            return parse_array();
        }
        if (current == '"') {
            JsonValue value;
            value.kind = JsonValue::Kind::string;
            value.string_value = parse_string();
            return value;
        }
        if (current == '-' || std::isdigit(static_cast<unsigned char>(current)) != 0) {
            JsonValue value;
            value.kind = JsonValue::Kind::number;
            value.number_value = parse_number();
            return value;
        }
        if (current == 't') {
            expect("true");
            JsonValue value;
            value.kind = JsonValue::Kind::boolean;
            value.boolean_value = true;
            return value;
        }
        if (current == 'f') {
            expect("false");
            JsonValue value;
            value.kind = JsonValue::Kind::boolean;
            value.boolean_value = false;
            return value;
        }
        if (current == 'n') {
            expect("null");
            return {};
        }
        throw std::runtime_error("unsupported JSON value");
    }

    JsonValue parse_object() {
        JsonValue object;
        object.kind = JsonValue::Kind::object;
        consume();
        skip_whitespace();
        if (peek() == '}') {
            consume();
            return object;
        }
        while (true) {
            skip_whitespace();
            const std::string key = parse_string();
            skip_whitespace();
            if (consume() != ':') {
                throw std::runtime_error("expected ':' in object");
            }
            skip_whitespace();
            object.object_value.emplace(key, parse_value());
            skip_whitespace();
            const char next = consume();
            if (next == '}') {
                break;
            }
            if (next != ',') {
                throw std::runtime_error("expected ',' or '}' in object");
            }
        }
        return object;
    }

    JsonValue parse_array() {
        JsonValue array;
        array.kind = JsonValue::Kind::array;
        consume();
        skip_whitespace();
        if (peek() == ']') {
            consume();
            return array;
        }
        while (true) {
            array.array_value.push_back(parse_value());
            skip_whitespace();
            const char next = consume();
            if (next == ']') {
                break;
            }
            if (next != ',') {
                throw std::runtime_error("expected ',' or ']' in array");
            }
            skip_whitespace();
        }
        return array;
    }

    std::string parse_string() {
        if (consume() != '"') {
            throw std::runtime_error("expected string");
        }
        std::string output;
        while (true) {
            const char current = consume();
            if (current == '"') {
                break;
            }
            if (current == '\\') {
                const char escaped = consume();
                switch (escaped) {
                    case '"':
                    case '\\':
                    case '/':
                        output.push_back(escaped);
                        break;
                    case 'b':
                        output.push_back('\b');
                        break;
                    case 'f':
                        output.push_back('\f');
                        break;
                    case 'n':
                        output.push_back('\n');
                        break;
                    case 'r':
                        output.push_back('\r');
                        break;
                    case 't':
                        output.push_back('\t');
                        break;
                    case 'u': {
                        if (position_ + 4 > text_.size()) {
                            throw std::runtime_error("invalid unicode escape");
                        }
                        const unsigned int codepoint =
                            static_cast<unsigned int>(std::stoul(std::string(text_.substr(position_, 4)), nullptr, 16));
                        append_codepoint(output, codepoint);
                        position_ += 4;
                        break;
                    }
                    default:
                        throw std::runtime_error("invalid string escape");
                }
                continue;
            }
            output.push_back(current);
        }
        return output;
    }

    double parse_number() {
        const std::size_t start = position_;
        if (peek() == '-') {
            ++position_;
        }
        while (std::isdigit(static_cast<unsigned char>(peek())) != 0) {
            ++position_;
        }
        if (peek() == '.') {
            ++position_;
            while (std::isdigit(static_cast<unsigned char>(peek())) != 0) {
                ++position_;
            }
        }
        if (peek() == 'e' || peek() == 'E') {
            ++position_;
            if (peek() == '+' || peek() == '-') {
                ++position_;
            }
            while (std::isdigit(static_cast<unsigned char>(peek())) != 0) {
                ++position_;
            }
        }
        return std::stod(std::string(text_.substr(start, position_ - start)));
    }
};

std::optional<JsonValue> parse_json_text(const std::string& text) {
    if (text.empty()) {
        return std::nullopt;
    }
    try {
        return JsonParser(text).parse();
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<JsonValue> parse_json_document(const fs::path& path) {
    return parse_json_text(read_text(path));
}

std::string normalize_slashes(std::string value) {
    std::replace(value.begin(), value.end(), '\\', '/');
    return value;
}

std::string normalize_reported_source_path(const std::string& reported, const fs::path& source_root) {
    std::string normalized = normalize_slashes(reported);
    const std::string root = normalize_slashes(source_root.generic_string());
    const std::string normalized_lower = to_lower(normalized);
    const std::string root_lower = to_lower(root);
    if (normalized_lower.starts_with(root_lower + "/")) {
        normalized = normalized.substr(root.size() + 1);
    }
    if (normalized.starts_with("./")) {
        normalized = normalized.substr(2);
    }
    return normalized;
}

bool is_scored_production_path(const std::string& normalized_path) {
    return normalized_path.starts_with("src/") || normalized_path.starts_with("include/");
}

double percentage(const double covered, const double total) {
    if (total <= 0.0) {
        return 0.0;
    }
    return 100.0 * covered / total;
}

std::optional<double> json_number_value(const JsonValue* value) {
    if (value == nullptr) {
        return std::nullopt;
    }
    if (value->is_number()) {
        return value->number_value;
    }
    if (value->is_string()) {
        try {
            return std::stod(value->string_value);
        } catch (...) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

double json_number_or(const JsonValue* value, const double fallback = 0.0) {
    return json_number_value(value).value_or(fallback);
}

int json_int_or(const JsonValue* value, const int fallback = 0) {
    return static_cast<int>(std::lround(json_number_or(value, static_cast<double>(fallback))));
}

std::string json_string_or(const JsonValue* value, const std::string& fallback = {}) {
    if (value == nullptr) {
        return fallback;
    }
    if (value->is_string()) {
        return value->string_value;
    }
    if (value->is_number()) {
        return format_double(value->number_value);
    }
    if (value->is_boolean()) {
        return value->boolean_value ? "true" : "false";
    }
    return fallback;
}

bool json_bool_or(const JsonValue* value, const bool fallback = false) {
    if (value == nullptr) {
        return fallback;
    }
    if (value->is_boolean()) {
        return value->boolean_value;
    }
    if (value->is_number()) {
        return std::abs(value->number_value) > 0.0001;
    }
    if (value->is_string()) {
        const auto lowered = to_lower(value->string_value);
        return lowered == "true" || lowered == "1";
    }
    return fallback;
}

const std::map<std::string, CoverageThreshold> kCriticalCoverageThresholds{
    {"src/config.cpp", {75.0, 70.0}},
    {"src/diagnostics.cpp", {80.0, 75.0}},
    {"src/ingest.cpp", {80.0, 75.0}},
};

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

CoverageMetrics coverage_metrics_from_summary(const JsonValue* summary) {
    CoverageMetrics metrics;
    if (summary == nullptr || !summary->is_object()) {
        return metrics;
    }

    const auto* lines = summary->get("lines");
    const auto* functions = summary->get("functions");
    const auto* branches = summary->get("branches");
    const auto* regions = summary->get("regions");

    const double line_count = json_number_or(lines ? lines->get("count") : nullptr, 0.0);
    const double line_covered = json_number_or(lines ? lines->get("covered") : nullptr, 0.0);
    const double function_count = json_number_or(functions ? functions->get("count") : nullptr, 0.0);
    const double function_covered = json_number_or(functions ? functions->get("covered") : nullptr, 0.0);
    const JsonValue* region_source = branches != nullptr ? branches : regions;
    const double region_count = json_number_or(region_source ? region_source->get("count") : nullptr, 0.0);
    const double region_covered = json_number_or(region_source ? region_source->get("covered") : nullptr, 0.0);

    metrics.available = line_count > 0.0 || function_count > 0.0 || region_count > 0.0;
    metrics.line = percentage(line_covered, line_count);
    metrics.functions = percentage(function_covered, function_count);
    metrics.regions = percentage(region_covered, region_count);
    return metrics;
}

CoverageReport parse_coverage_report(const fs::path& path,
                                     const fs::path& source_root,
                                     const bool include_thresholds) {
    CoverageReport report;
    const auto parsed = parse_json_document(path);
    if (!parsed || !parsed->is_object()) {
        return report;
    }

    std::map<std::string, CoverageFileMetrics> per_file;
    double total_line_count = 0.0;
    double total_line_covered = 0.0;
    double total_function_count = 0.0;
    double total_function_covered = 0.0;
    double total_region_count = 0.0;
    double total_region_covered = 0.0;

    const auto* data = parsed->get("data");
    if (data == nullptr || !data->is_array()) {
        return report;
    }

    for (const auto& entry : data->array_value) {
        const auto* totals = entry.get("totals");
        if (totals != nullptr) {
            const auto* lines = totals->get("lines");
            const auto* functions = totals->get("functions");
            const auto* branches = totals->get("branches");
            const auto* regions = totals->get("regions");
            total_line_count += json_number_or(lines ? lines->get("count") : nullptr, 0.0);
            total_line_covered += json_number_or(lines ? lines->get("covered") : nullptr, 0.0);
            total_function_count += json_number_or(functions ? functions->get("count") : nullptr, 0.0);
            total_function_covered += json_number_or(functions ? functions->get("covered") : nullptr, 0.0);
            const JsonValue* region_source = branches != nullptr ? branches : regions;
            total_region_count += json_number_or(region_source ? region_source->get("count") : nullptr, 0.0);
            total_region_covered += json_number_or(region_source ? region_source->get("covered") : nullptr, 0.0);
        }

        const auto* files = entry.get("files");
        if (files == nullptr || !files->is_array()) {
            continue;
        }
        for (const auto& file : files->array_value) {
            const std::string normalized =
                normalize_reported_source_path(json_string_or(file.get("filename")), source_root);
            if (!is_scored_production_path(normalized)) {
                continue;
            }

            CoverageFileMetrics file_metrics;
            file_metrics.path = normalized;
            const CoverageMetrics summary_metrics = coverage_metrics_from_summary(file.get("summary"));
            file_metrics.line = summary_metrics.line;
            file_metrics.functions = summary_metrics.functions;
            file_metrics.regions = summary_metrics.regions;
            per_file[normalized] = file_metrics;
        }
    }

    report.totals.available = total_line_count > 0.0 || total_function_count > 0.0 || total_region_count > 0.0;
    report.totals.line = percentage(total_line_covered, total_line_count);
    report.totals.functions = percentage(total_function_covered, total_function_count);
    report.totals.regions = percentage(total_region_covered, total_region_count);

    if (include_thresholds) {
        for (const auto& [path_key, threshold] : kCriticalCoverageThresholds) {
            if (!per_file.contains(path_key)) {
                CoverageFileMetrics file_metrics;
                file_metrics.path = path_key;
                per_file[path_key] = file_metrics;
            }
            auto& file_metrics = per_file[path_key];
            file_metrics.line_threshold = threshold.line;
            file_metrics.function_threshold = threshold.function;
            file_metrics.would_fail_gate =
                file_metrics.line < threshold.line || file_metrics.functions < threshold.function;
            if (file_metrics.would_fail_gate) {
                report.critical_findings.push_back(
                    path_key + " is below its non-blocking coverage threshold (line " +
                    format_double(file_metrics.line) + "%, function " + format_double(file_metrics.functions) + "%)."
                );
            }
        }
    }

    for (const auto& [path_key, file_metrics] : per_file) {
        report.per_file.push_back(file_metrics);
        if (file_metrics.line > 0.0) {
            report.reached_files.push_back(path_key);
        }
    }
    return report;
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
    const auto skipped = regex_number(xml, "skipped=\"([0-9]+)\"");
    metrics.tests = tests ? static_cast<int>(*tests) : 0;
    metrics.failures = failures ? static_cast<int>(*failures) : 0;
    metrics.skipped = skipped ? static_cast<int>(*skipped) : 0;
    if (metrics.tests > 0) {
        metrics.pass_rate =
            100.0 * static_cast<double>(metrics.tests - metrics.failures) / static_cast<double>(metrics.tests);
    }

    static const std::regex testcase_pattern(R"ctest(testcase name="([^"]+)")ctest");
    for (std::sregex_iterator match(xml.begin(), xml.end(), testcase_pattern), end; match != end; ++match) {
        if (match->size() > 1) {
            metrics.test_names.push_back((*match)[1].str());
        }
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

int count_replay_manifest_cases(const fs::path& path) {
    std::istringstream lines(read_text(path));
    int count = 0;
    for (std::string line; std::getline(lines, line);) {
        const auto stripped = trim(line);
        if (stripped.empty() || stripped.starts_with('#')) {
            continue;
        }
        ++count;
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

std::string html_escape(std::string_view input) {
    std::ostringstream escaped;
    for (const char ch : input) {
        switch (ch) {
            case '&':
                escaped << "&amp;";
                break;
            case '<':
                escaped << "&lt;";
                break;
            case '>':
                escaped << "&gt;";
                break;
            case '"':
                escaped << "&quot;";
                break;
            default:
                escaped << ch;
                break;
        }
    }
    return escaped.str();
}

std::optional<double> lane_score_value(const Lane& lane) {
    return lane.score;
}

double lane_score_or_zero(const Lane& lane) {
    return lane.score.value_or(0.0);
}

std::string lane_grade_text(const Lane& lane) {
    return lane.grade.value_or({});
}

std::string json_optional_number(const std::optional<double>& value) {
    return value ? json_number(*value) : "null";
}

std::string json_optional_string(const std::optional<std::string>& value) {
    return value ? quote(*value) : "null";
}

std::vector<std::string> detected_dynamic_suites(const JUnitMetrics& metrics) {
    std::set<std::string> suites;
    for (const auto& test_name : metrics.test_names) {
        if (!test_name.starts_with("saferc.unit.")) {
            continue;
        }
        const auto suffix = test_name.substr(std::string("saferc.unit.").size());
        const auto separator = suffix.find('.');
        if (separator == std::string::npos) {
            continue;
        }
        suites.insert(suffix.substr(0, separator));
    }
    return {suites.begin(), suites.end()};
}

int count_replay_case_tests(const JUnitMetrics& metrics) {
    int count = 0;
    for (const auto& test_name : metrics.test_names) {
        if (!test_name.starts_with("saferc.unit.replay.")) {
            continue;
        }
        if (test_name.ends_with(".manifest-loads") || test_name.ends_with(".full-corpus")) {
            continue;
        }
        ++count;
    }
    return count;
}

std::vector<ToolAvailability> build_tool_availability(const std::map<std::string, std::string>& metadata) {
    return {
        {"clang-format",
         "clang-format",
         "routine",
         as_bool(metadata, "clang_format_available"),
         {"static-correctness"},
         "Formatter evidence for the routine static lane."},
        {"clang-tidy",
         "clang-tidy",
         "routine",
         as_bool(metadata, "clang_tidy_available"),
         {"static-correctness", "security"},
         "Primary static-analysis engine and the base for security-focused tidy checks."},
        {"llvm-profdata",
         "llvm-profdata",
         "routine",
         as_bool(metadata, "llvm_profdata_available"),
         {"coverage", "adversarial-robustness"},
         "Needed to merge Clang source-based coverage profiles."},
        {"llvm-cov",
         "llvm-cov",
         "routine",
         as_bool(metadata, "llvm_cov_available"),
         {"coverage", "adversarial-robustness"},
         "Needed to export runtime and adversarial coverage summaries."},
        {"doxygen",
         "Doxygen",
         "routine",
         as_bool(metadata, "doxygen_available"),
         {"documentation"},
         "Publishes the mirrored API documentation artifact."},
        {"osv-scanner",
         "OSV-Scanner",
         "routine",
         as_bool(metadata, "osv_scanner_available"),
         {"security"},
         "Supplies dependency advisory evidence for the security lane."},
        {"cpack",
         "CPack",
         "routine",
         as_bool(metadata, "cpack_available"),
         {"buildability"},
         "Provides the packaging smoke evidence in the buildability lane."},
        {"oclint",
         "OCLint",
         "routine-optional",
         as_bool(metadata, "oclint_available"),
         {},
         "Optional complexity evidence. When missing, the heuristic complexity fallback stays active."}};
}

std::string tool_availability_json(const std::vector<ToolAvailability>& tools) {
    std::ostringstream output;
    output << "[";
    for (std::size_t index = 0; index < tools.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        output << "{"
               << "\"slug\":" << quote(tools[index].slug) << ","
               << "\"title\":" << quote(tools[index].title) << ","
               << "\"expected_in\":" << quote(tools[index].expected_in) << ","
               << "\"available\":" << json_bool(tools[index].available) << ","
               << "\"status\":" << quote(tools[index].available ? "available" : "missing") << ","
               << "\"impacted_lanes\":" << json_string_array(tools[index].impacted_lanes) << ","
               << "\"note\":" << quote(tools[index].note) << "}";
    }
    output << "]";
    return output.str();
}

std::string artifacts_json_map(const std::vector<Artifact>& artifacts) {
    std::ostringstream output;
    output << "{";
    for (std::size_t index = 0; index < artifacts.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        output << quote(artifacts[index].label) << ":" << quote(artifacts[index].path);
    }
    output << "}";
    return output.str();
}

std::string metrics_pretty_json(const std::string& json_value) {
    const auto trimmed = trim(json_value);
    if (trimmed.empty()) {
        return {};
    }
    if (trimmed.front() == '"' && trimmed.back() == '"' && trimmed.size() >= 2) {
        return trimmed.substr(1, trimmed.size() - 2);
    }
    return trimmed;
}

std::string coverage_per_file_json(const CoverageReport& report) {
    std::ostringstream output;
    output << "[";
    for (std::size_t index = 0; index < report.per_file.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        const auto& file = report.per_file[index];
        output << "{"
               << "\"path\":" << quote(file.path) << ","
               << "\"line_coverage\":" << json_number(file.line) << ","
               << "\"function_coverage\":" << json_number(file.functions) << ","
               << "\"branch_or_region_coverage\":" << json_number(file.regions);
        if (file.line_threshold || file.function_threshold) {
            output << ",\"critical_thresholds\":{"
                   << "\"line\":" << json_number(file.line_threshold.value_or(0.0)) << ","
                   << "\"function\":" << json_number(file.function_threshold.value_or(0.0)) << "}";
            output << ",\"would_fail_gate\":" << json_bool(file.would_fail_gate);
        }
        output << "}";
    }
    output << "]";
    return output.str();
}

std::string fuzz_targets_json(const FuzzReport& report) {
    std::ostringstream output;
    output << "[";
    for (std::size_t index = 0; index < report.targets.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        const auto& target = report.targets[index];
        output << "{"
               << "\"name\":" << quote(target.name) << ","
               << "\"ingress\":" << quote(target.ingress) << ","
               << "\"corpus_file_count\":" << json_int(target.corpus_file_count) << ","
               << "\"replay_case_count\":" << json_int(target.replay_case_count) << ","
               << "\"replay_case_pass_count\":" << json_int(target.replay_case_pass_count) << ","
               << "\"generated_case_count\":" << json_int(target.generated_case_count) << ","
               << "\"executed_case_count\":" << json_int(target.executed_case_count) << ","
               << "\"rejected_case_count\":" << json_int(target.rejected_case_count) << ","
               << "\"warning_case_count\":" << json_int(target.warning_case_count) << ","
               << "\"interesting_case_count\":" << json_int(target.interesting_case_count) << ","
               << "\"observed_categories\":" << json_string_array(target.observed_categories) << ","
               << "\"corpus_files\":" << json_string_array(target.corpus_files) << "}";
    }
    output << "]";
    return output.str();
}

FuzzReport parse_fuzz_report(const fs::path& path) {
    FuzzReport report;
    const auto parsed = parse_json_document(path);
    if (!parsed || !parsed->is_object()) {
        return report;
    }

    const auto* targets = parsed->get("targets");
    if (targets == nullptr || !targets->is_array()) {
        return report;
    }
    for (const auto& entry : targets->array_value) {
        if (!entry.is_object()) {
            continue;
        }
        FuzzTargetInfo target;
        target.name = json_string_or(entry.get("name"), "adversarial-smoke");
        target.ingress = json_string_or(entry.get("ingress"), "saferc::ingest_message");
        target.corpus_file_count = json_int_or(entry.get("corpus_file_count"));
        target.replay_case_count = json_int_or(entry.get("replay_case_count"));
        target.replay_case_pass_count = json_int_or(entry.get("replay_case_pass_count"));
        target.generated_case_count = json_int_or(entry.get("generated_case_count"));
        target.executed_case_count = json_int_or(entry.get("executed_case_count"));
        target.rejected_case_count = json_int_or(entry.get("rejected_case_count"));
        target.warning_case_count = json_int_or(entry.get("warning_case_count"));
        target.interesting_case_count = json_int_or(entry.get("interesting_case_count"));
        if (const auto* observed_categories = entry.get("observed_categories");
            observed_categories != nullptr && observed_categories->is_array()) {
            for (const auto& category : observed_categories->array_value) {
                target.observed_categories.push_back(json_string_or(&category));
            }
        }
        if (const auto* corpus_files = entry.get("corpus_files"); corpus_files != nullptr && corpus_files->is_array()) {
            for (const auto& corpus_file : corpus_files->array_value) {
                target.corpus_files.push_back(json_string_or(&corpus_file));
            }
        }
        report.targets.push_back(target);
    }
    report.available = !report.targets.empty();
    return report;
}

MutationSummary parse_mutation_summary(const fs::path& path) {
    MutationSummary summary;
    const auto parsed = parse_json_document(path);
    if (!parsed || !parsed->is_object()) {
        return summary;
    }

    summary.artifact_present = true;
    summary.completed = json_bool_or(parsed->get("completed"));
    summary.summary = json_string_or(parsed->get("summary"), "Mutation testing artifact was present.");
    summary.score = json_number_value(parsed->get("mutation_score"));

    if (const auto* counts = parsed->get("counts"); counts != nullptr && counts->is_object()) {
        summary.killed = json_int_or(counts->get("killed"));
        summary.survived = json_int_or(counts->get("survived"));
        summary.suspicious = json_int_or(counts->get("suspicious"));
        summary.timed_out = json_int_or(counts->get("timeout"));
    } else {
        summary.killed = json_int_or(parsed->get("killed_mutants"));
        summary.survived = json_int_or(parsed->get("survived_mutants"));
        summary.suspicious = json_int_or(parsed->get("suspicious_mutants"));
        summary.timed_out = json_int_or(parsed->get("timeout_mutants"));
        if (!summary.score) {
            summary.score = json_number_value(parsed->get("mutation_score"));
        }
    }

    if (const auto* notes = parsed->get("notes"); notes != nullptr && notes->is_array()) {
        for (const auto& note : notes->array_value) {
            summary.notes.push_back(json_string_or(&note));
        }
    }
    summary.artifacts.push_back({"mutation summary", "mutation/summary.json"});
    if (const auto* artifacts = parsed->get("artifacts"); artifacts != nullptr && artifacts->is_object()) {
        if (artifacts->get("run_stdout") != nullptr) {
            summary.artifacts.push_back({"mutation run stdout", "mutation/mull-stdout.txt"});
        }
        if (artifacts->get("run_stderr") != nullptr) {
            summary.artifacts.push_back({"mutation run stderr", "mutation/mull-stderr.txt"});
        }
        if (artifacts->get("report_dir") != nullptr) {
            summary.artifacts.push_back({"mutation report directory", "mutation/mull-report"});
        }
    }
    return summary;
}

DiagnosticsSummary parse_diagnostics_summary(const fs::path& path) {
    DiagnosticsSummary summary;
    const auto parsed = parse_json_document(path);
    if (!parsed || !parsed->is_object()) {
        return summary;
    }

    summary.bundle_present = true;
    summary.valid_json = true;
    summary.service_name = json_string_or(parsed->get("service_name"));
    summary.generated_at = json_string_or(parsed->get("generated_at"));
    if (const auto* findings = parsed->get("findings"); findings != nullptr && findings->is_array()) {
        summary.findings_present = !findings->array_value.empty();
    }
    if (const auto* timings = parsed->get("timings"); timings != nullptr && timings->is_object()) {
        summary.average_latency_ms = json_number_or(timings->get("average_latency_ms"));
        summary.p95_latency_ms = json_number_or(timings->get("p95_latency_ms"));
        summary.hot_path_latency_ms = json_number_or(timings->get("hot_path_latency_ms"));
        summary.total_duration_ms = json_number_or(timings->get("total_duration_ms"));
        summary.timings_present = timings->get("average_latency_ms") != nullptr && timings->get("p95_latency_ms") != nullptr &&
                                  timings->get("hot_path_latency_ms") != nullptr &&
                                  timings->get("total_duration_ms") != nullptr;
    }
    return summary;
}

bool validate_structured_logs(const fs::path& path, int& valid_line_count, bool& level_and_message_present) {
    valid_line_count = 0;
    level_and_message_present = false;
    std::istringstream lines(read_text(path));
    bool saw_any = false;
    for (std::string line; std::getline(lines, line);) {
        const auto stripped = trim(line);
        if (stripped.empty()) {
            continue;
        }
        saw_any = true;
        const auto parsed = parse_json_text(stripped);
        if (!parsed || !parsed->is_object()) {
            return false;
        }
        ++valid_line_count;
        level_and_message_present =
            level_and_message_present || (parsed->get("level") != nullptr && parsed->get("message") != nullptr);
    }
    return saw_any && valid_line_count > 0;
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

double function_grade(const int complexity, const int line_count) {
    return std::max(0.0,
                    100.0 - static_cast<double>(std::max(0, complexity - 1) * 5) -
                        static_cast<double>(std::max(0, line_count - 30)));
}

void refresh_function_severity(FunctionInfo& function) {
    function.grade = function_grade(function.complexity, function.line_count);
    function.severe = function.complexity >= 15 || function.line_count >= 100 || function.grade < 50.0;
}

std::string function_key(const std::string& file, const int start_line) {
    return file + ":" + std::to_string(start_line);
}

void summarize_complexity(SourceAnalysis& analysis) {
    std::map<std::string, std::vector<FunctionInfo>> per_file_functions;
    for (const auto& function : analysis.functions) {
        per_file_functions[function.file].push_back(function);
    }

    analysis.hotspots.clear();
    analysis.function_count = static_cast<int>(analysis.functions.size());
    analysis.per_file_grade_average = 100.0;
    analysis.files_without_severe_hotspots_pct = 100.0;
    analysis.worst_function_grade_average = 100.0;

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

    if (!file_grades.empty()) {
        analysis.per_file_grade_average =
            std::accumulate(file_grades.begin(), file_grades.end(), 0.0) / static_cast<double>(file_grades.size());
        analysis.files_without_severe_hotspots_pct =
            100.0 * static_cast<double>(files_without_severe) / static_cast<double>(file_grades.size());
    }

    std::sort(analysis.functions.begin(), analysis.functions.end(), [](const FunctionInfo& lhs, const FunctionInfo& rhs) {
        if (lhs.grade != rhs.grade) {
            return lhs.grade < rhs.grade;
        }
        if (lhs.complexity != rhs.complexity) {
            return lhs.complexity > rhs.complexity;
        }
        return lhs.line_count > rhs.line_count;
    });

    const std::size_t hotspot_count = std::min<std::size_t>(5, analysis.functions.size());
    double worst_sum = 0.0;
    for (std::size_t index = 0; index < hotspot_count; ++index) {
        analysis.hotspots.push_back(analysis.functions[index]);
        worst_sum += analysis.functions[index].grade;
    }
    if (hotspot_count > 0) {
        analysis.worst_function_grade_average = worst_sum / static_cast<double>(hotspot_count);
    }
}

SourceAnalysis analyze_source(const fs::path& source_root) {
    SourceAnalysis analysis;
    const auto files = collect_source_files(source_root);
    analysis.scored_files = static_cast<int>(files.size());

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
                    refresh_function_severity(function);
                    analysis.functions.push_back(function);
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
    summarize_complexity(analysis);
    return analysis;
}

std::string xml_unescape(std::string value) {
    struct Entity {
        const char* encoded;
        const char* decoded;
    };
    constexpr std::array<Entity, 5> entities{{
        {"&lt;", "<"},
        {"&gt;", ">"},
        {"&quot;", "\""},
        {"&apos;", "'"},
        {"&amp;", "&"},
    }};

    for (const auto& entity : entities) {
        std::size_t position = 0;
        while ((position = value.find(entity.encoded, position)) != std::string::npos) {
            value.replace(position, std::string(entity.encoded).size(), entity.decoded);
            position += std::string(entity.decoded).size();
        }
    }
    return value;
}

bool merge_oclint_complexity(const fs::path& report_path, const fs::path& source_root, SourceAnalysis& analysis) {
    const std::string report = read_text(report_path);
    if (report.empty()) {
        return false;
    }

    static const std::regex violation_pattern(
        R"oclint(<file name="([^"]+)">\s*<violation [^>]*beginline="([0-9]+)"[^>]*rule="([^"]+)"[^>]*>\s*([\s\S]*?)\s*</violation>\s*</file>)oclint"
    );
    static const std::regex complexity_pattern(R"(Cyclomatic Complexity Number ([0-9]+) exceeds limit of ([0-9]+))");
    static const std::regex line_count_pattern(R"(Method with ([0-9]+) lines exceeds limit of ([0-9]+))");

    std::map<std::string, int> complexities;
    std::map<std::string, int> line_counts;
    std::map<std::string, FunctionInfo> merged_functions;

    for (const auto& function : analysis.functions) {
        merged_functions[function_key(function.file, function.start_line)] = function;
    }

    for (std::sregex_iterator match(report.begin(), report.end(), violation_pattern), end; match != end; ++match) {
        const std::string file = normalize_reported_source_path(xml_unescape((*match)[1].str()), source_root);
        if (!is_scored_production_path(file)) {
            continue;
        }

        int begin_line = 0;
        try {
            begin_line = std::stoi((*match)[2].str());
        } catch (...) {
            continue;
        }

        const std::string rule = to_lower(xml_unescape((*match)[3].str()));
        const std::string message = trim(xml_unescape((*match)[4].str()));
        const std::string key = function_key(file, begin_line);
        auto& function = merged_functions[key];
        if (function.file.empty()) {
            function.file = file;
            function.start_line = begin_line;
            function.name = "line_" + std::to_string(begin_line);
        }

        std::smatch value_match;
        if (rule == "high cyclomatic complexity" && std::regex_search(message, value_match, complexity_pattern) &&
            value_match.size() > 1) {
            function.complexity = std::max(1, std::stoi(value_match[1].str()));
            complexities[key] = function.complexity;
            continue;
        }
        if (rule == "long method" && std::regex_search(message, value_match, line_count_pattern) &&
            value_match.size() > 1) {
            function.line_count = std::max(1, std::stoi(value_match[1].str()));
            line_counts[key] = function.line_count;
        }
    }

    if (complexities.empty() && line_counts.empty()) {
        return false;
    }

    analysis.oclint_function_count = 0;
    analysis.heuristic_completion_count = 0;
    analysis.functions.clear();
    analysis.functions.reserve(merged_functions.size());
    for (auto& [key, function] : merged_functions) {
        const bool has_oclint_evidence = complexities.contains(key) || line_counts.contains(key);
        if (has_oclint_evidence) {
            ++analysis.oclint_function_count;
        } else {
            ++analysis.heuristic_completion_count;
        }
        refresh_function_severity(function);
        analysis.functions.push_back(function);
    }
    analysis.complexity_evidence_engine =
        analysis.heuristic_completion_count == 0 ? "oclint" : "oclint+heuristic";
    summarize_complexity(analysis);
    return true;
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

void assign_lane_score(Lane& lane, const double score) {
    lane.score = clamp_score(score);
    lane.grade = grade_for_score(*lane.score);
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

std::string join_values(const std::vector<std::string>& values, std::string_view delimiter) {
    std::ostringstream joined;
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (index != 0) {
            joined << delimiter;
        }
        joined << values[index];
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
           << "\"score\":" << json_optional_number(lane.score) << ","
           << "\"grade\":" << json_optional_string(lane.grade) << ","
           << "\"formula\":" << quote(lane.formula) << ","
           << "\"summary\":" << quote(lane.summary) << ","
           << "\"would_fail_gate\":" << json_bool(lane.would_fail_gate) << ","
           << "\"metrics\":" << metrics_json(lane.metrics) << ","
           << "\"findings\":" << json_string_array(lane.findings) << ","
           << "\"notes\":" << json_string_array(lane.notes) << ","
           << "\"artifacts\":" << artifacts_json_map(lane.artifacts) << "}";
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

    assign_lane_score(
        lane,
        0.25 * configure_build_score + 0.25 * smoke_score + 0.20 * metadata_score + 0.15 * toolchain_score +
            0.15 * package_score
    );
    lane.status = (!configure_ok || !build_ok || !smoke_ok)
                      ? "failed"
                      : (!cpack_available || !package_ok) ? "degraded" : "passed";
    lane.summary = "Configure/build succeeded: " + std::string(configure_ok && build_ok ? "yes" : "no") +
                   "; smoke run succeeded: " + (smoke_ok ? std::string("yes") : std::string("no")) + ".";
    lane.would_fail_gate = lane.status == "failed" || lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {
        {"configure_build_score", json_number(configure_build_score)},
        {"smoke_score", json_number(smoke_score)},
        {"repository_metadata_score", json_number(metadata_score)},
        {"toolchain_score", json_number(toolchain_score)},
        {"packaging_score", json_number(package_score)},
        {"required_repository_files_present", json_int(present_files)},
        {"required_repository_files_total", json_int(static_cast<int>(required_files.size()))}};
    lane.artifacts = {{"configure stdout", "raw/cmake-configure-stdout.txt"},
                      {"configure stderr", "raw/cmake-configure-stderr.txt"},
                      {"build stdout", "raw/cmake-build-stdout.txt"},
                      {"build stderr", "raw/cmake-build-stderr.txt"},
                      {"smoke stdout", "raw/app-smoke-stdout.txt"},
                      {"smoke stderr", "raw/app-smoke-stderr.txt"},
                      {"package stdout", "raw/package-build-stdout.txt"},
                      {"package stderr", "raw/package-build-stderr.txt"}};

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

    assign_lane_score(lane, 0.60 * analyzer_score + 0.40 * secondary_score);
    lane.status = (!clang_tidy_available || !clang_format_available) ? "degraded" : "passed";
    lane.summary = "clang-tidy issues: " + std::to_string(tidy_issues) +
                   "; clang-format violations: " + std::to_string(format_issues) + ".";
    lane.would_fail_gate = lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"clang_tidy_issue_score", json_number(analyzer_score)},
                    {"clang_tidy_issue_count", json_int(tidy_issues)},
                    {"clang_format_score", json_number(secondary_score)},
                    {"clang_format_issue_count", json_int(format_issues)},
                    {"scored_source_scope", std::string("[\"src/**\"]")}};
    lane.artifacts = {{"clang-format stdout", "raw/clang-format-stdout.txt"},
                      {"clang-format stderr", "raw/clang-format-stderr.txt"},
                      {"clang-tidy stdout", "raw/clang-tidy-stdout.txt"},
                      {"clang-tidy stderr", "raw/clang-tidy-stderr.txt"}};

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

Lane build_dynamic_lane(const fs::path& raw_dir,
                        const fs::path& source_root,
                        const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "dynamic-correctness";
    lane.title = "Dynamic Correctness";
    lane.formula = "70% CTest pass rate + 15% focused suite coverage + 15% replay corpus validation coverage";

    const JUnitMetrics junit = parse_junit(raw_dir / "ctest-junit.xml");
    const auto suites = detected_dynamic_suites(junit);
    constexpr int kExpectedFocusedSuites = 4;
    const double suite_coverage =
        junit.available ? percentage(static_cast<double>(suites.size()), static_cast<double>(kExpectedFocusedSuites))
                        : 0.0;
    const int expected_replay_cases = count_replay_manifest_cases(source_root / "fuzz/corpus/replay_manifest.txt");
    const int executed_replay_case_tests = count_replay_case_tests(junit);
    const double replay_coverage = (junit.available && expected_replay_cases > 0)
                                       ? percentage(static_cast<double>(executed_replay_case_tests),
                                                    static_cast<double>(expected_replay_cases))
                                       : 0.0;

    assign_lane_score(lane, 0.70 * (junit.available ? junit.pass_rate : 0.0) + 0.15 * suite_coverage +
                                0.15 * replay_coverage);
    const bool tests_ok = as_int(metadata, "tests_exit", 1) == 0;
    lane.status = !tests_ok
                      ? "failed"
                      : (!junit.available || static_cast<int>(suites.size()) < kExpectedFocusedSuites ||
                         executed_replay_case_tests < expected_replay_cases)
                            ? "degraded"
                            : "passed";
    lane.summary = junit.available ? ("Pass rate: " + format_double(junit.pass_rate) + "% across " +
                                      std::to_string(junit.tests) + " tests spanning " +
                                      std::to_string(suites.size()) + "/" +
                                      std::to_string(kExpectedFocusedSuites) +
                                      " focused suites; replay cases executed " +
                                      std::to_string(executed_replay_case_tests) + "/" +
                                      std::to_string(expected_replay_cases) + ".")
                                   : "JUnit evidence was not available.";
    lane.would_fail_gate = lane.status == "failed" || lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"pass_rate", json_number(junit.pass_rate)},
                    {"tests", json_int(junit.tests)},
                    {"failures", json_int(junit.failures)},
                    {"skipped", json_int(junit.skipped)},
                    {"focused_suite_coverage", json_number(suite_coverage)},
                    {"focused_suite_count", json_int(static_cast<int>(suites.size()))},
                    {"focused_suite_total", json_int(kExpectedFocusedSuites)},
                    {"focused_suites", json_string_array(suites)},
                    {"replay_case_coverage", json_number(replay_coverage)},
                    {"replay_case_tests", json_int(executed_replay_case_tests)},
                    {"replay_case_total", json_int(expected_replay_cases)},
                    {"scored_source_scope", std::string("[\"src/**\"]")}};
    lane.artifacts = {{"ctest stdout", "raw/ctest-stdout.txt"},
                      {"ctest stderr", "raw/ctest-stderr.txt"},
                      {"junit xml", "raw/ctest-junit.xml"}};
    if (!junit.available) {
        lane.notes.push_back("CTest JUnit output was missing.");
    }
    if (!tests_ok) {
        lane.findings.push_back("Routine test execution failed.");
    }
    if (junit.available && static_cast<int>(suites.size()) < kExpectedFocusedSuites) {
        lane.findings.push_back("Focused dynamic suites are incomplete; expected config, ingest, diagnostics, and replay coverage.");
    }
    if (expected_replay_cases == 0) {
        lane.notes.push_back("Replay manifest is empty, so replay validation coverage was zero.");
    } else if (executed_replay_case_tests < expected_replay_cases) {
        lane.findings.push_back("Replay corpus validation did not execute one test per checked-in interesting input.");
    }
    return lane;
}

Lane build_adversarial_lane(const fs::path& raw_dir,
                            const fs::path& source_root,
                            const std::map<std::string, std::string>& metadata) {
    Lane lane;
    lane.slug = "adversarial-robustness";
    lane.title = "Adversarial Robustness";
    lane.formula =
        "25% adversarial pass rate + 25% replay/regression usefulness + 20% runtime line coverage under adversarial inputs + 15% runtime function coverage + 15% runtime branch/region coverage";

    const bool fuzz_ok = as_int(metadata, "fuzz_exit", 1) == 0;
    const JUnitMetrics junit = parse_junit(raw_dir / "fuzz-junit.xml");
    const CoverageReport coverage = parse_coverage_report(raw_dir / "fuzz-coverage.json", source_root, false);
    const FuzzReport fuzz_report = parse_fuzz_report(raw_dir / "fuzz-targets.json");
    const double pass_rate = junit.available ? junit.pass_rate : (fuzz_ok ? 100.0 : 0.0);

    int corpus_file_count = 0;
    int replay_case_count = 0;
    int replay_case_pass_count = 0;
    int generated_case_count = 0;
    int executed_case_count = 0;
    int rejected_case_count = 0;
    int warning_case_count = 0;
    int interesting_case_count = 0;
    std::set<std::string> observed_categories;
    for (const auto& target : fuzz_report.targets) {
        corpus_file_count += target.corpus_file_count;
        replay_case_count += target.replay_case_count;
        replay_case_pass_count += target.replay_case_pass_count;
        generated_case_count += target.generated_case_count;
        executed_case_count += target.executed_case_count;
        rejected_case_count += target.rejected_case_count;
        warning_case_count += target.warning_case_count;
        interesting_case_count += target.interesting_case_count;
        observed_categories.insert(target.observed_categories.begin(), target.observed_categories.end());
    }

    const double replay_pass_rate = replay_case_count > 0
                                        ? percentage(static_cast<double>(replay_case_pass_count),
                                                     static_cast<double>(replay_case_count))
                                        : 0.0;
    const double category_diversity_score =
        percentage(static_cast<double>(observed_categories.size()), 5.0);
    const double interesting_signal_score =
        executed_case_count > 0
            ? percentage(static_cast<double>(interesting_case_count), static_cast<double>(executed_case_count))
            : 0.0;
    const double replay_usefulness_score =
        clamp_score(0.60 * replay_pass_rate + 0.20 * category_diversity_score + 0.20 * interesting_signal_score);

    assign_lane_score(lane,
                      0.25 * pass_rate + 0.25 * replay_usefulness_score + 0.20 * coverage.totals.line +
                          0.15 * coverage.totals.functions + 0.15 * coverage.totals.regions);
    lane.status = !fuzz_ok
                      ? "failed"
                      : (!coverage.totals.available || !fuzz_report.available || !junit.available ||
                         replay_case_count == 0)
                            ? "degraded"
                            : "passed";
    lane.summary = "Adversarial smoke " + std::string(fuzz_ok ? "completed" : "failed") +
                   "; corpus " + std::to_string(corpus_file_count) + ", generated " +
                   std::to_string(generated_case_count) + ", replay " +
                   std::to_string(replay_case_pass_count) + "/" + std::to_string(replay_case_count) +
                   ", reached " + std::to_string(coverage.reached_files.size()) +
                   " production files across " + std::to_string(fuzz_report.targets.size()) + " target(s).";
    lane.would_fail_gate = lane.status == "failed" || lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"pass_rate", json_number(pass_rate)},
                    {"replay_regression_usefulness", json_number(replay_usefulness_score)},
                    {"replay_pass_rate", json_number(replay_pass_rate)},
                    {"category_diversity_score", json_number(category_diversity_score)},
                    {"interesting_signal_score", json_number(interesting_signal_score)},
                    {"line_coverage", json_number(coverage.totals.line)},
                    {"function_coverage", json_number(coverage.totals.functions)},
                    {"branch_or_region_coverage", json_number(coverage.totals.regions)},
                    {"target_count", json_int(static_cast<int>(fuzz_report.targets.size()))},
                    {"corpus_file_count", json_int(corpus_file_count)},
                    {"replay_case_count", json_int(replay_case_count)},
                    {"replay_case_pass_count", json_int(replay_case_pass_count)},
                    {"generated_case_count", json_int(generated_case_count)},
                    {"executed_case_count", json_int(executed_case_count)},
                    {"rejected_case_count", json_int(rejected_case_count)},
                    {"warning_case_count", json_int(warning_case_count)},
                    {"interesting_case_count", json_int(interesting_case_count)},
                    {"observed_categories", json_string_array(observed_categories)},
                    {"targets", fuzz_targets_json(fuzz_report)},
                    {"reached_source_files", json_string_array(coverage.reached_files)},
                    {"reached_source_file_count", json_int(static_cast<int>(coverage.reached_files.size()))},
                    {"scored_source_scope", std::string("[\"src/**\",\"include/**\"]")}};
    lane.artifacts = {{"fuzz stdout", "raw/fuzz-stdout.txt"},
                      {"fuzz stderr", "raw/fuzz-stderr.txt"},
                      {"fuzz junit xml", "raw/fuzz-junit.xml"},
                      {"fuzz coverage json", "raw/fuzz-coverage.json"},
                      {"fuzz coverage xml", "raw/fuzz-coverage.xml"},
                      {"fuzz targets json", "raw/fuzz-targets.json"},
                      {"adversarial evidence", "raw/adversarial-evidence.json"},
                      {"fuzz crashes", "raw/crashes"}};
    if (!coverage.totals.available) {
        lane.notes.push_back("Fuzz coverage evidence was unavailable. Build with Clang and llvm-cov to populate it.");
    }
    if (!fuzz_report.available) {
        lane.notes.push_back("The adversarial harness did not emit target-level metadata.");
    }
    if (replay_case_count == 0) {
        lane.notes.push_back("Replay/regression corpus metadata was missing from the adversarial harness.");
    }
    if (!junit.available) {
        lane.notes.push_back("Fuzz JUnit output was missing, so pass-rate evidence fell back to the process exit code.");
    }
    if (!fuzz_ok) {
        lane.findings.push_back("Adversarial smoke execution failed.");
    }
    if (coverage.reached_files.empty()) {
        lane.findings.push_back("No src/ or include/ production files were reached by the adversarial coverage run.");
    }
    if (replay_case_count > 0 && replay_case_pass_count < replay_case_count) {
        lane.findings.push_back("Replay corpus expectations drifted from current ingest behavior.");
    }
    return lane;
}

Lane build_coverage_lane(const fs::path& raw_dir, const fs::path& source_root) {
    Lane lane;
    lane.slug = "coverage";
    lane.title = "Coverage";
    lane.formula = "50% runtime line coverage + 30% runtime function coverage + 20% runtime branch/region coverage";

    const CoverageReport coverage = parse_coverage_report(raw_dir / "coverage.json", source_root, true);
    assign_lane_score(lane, 0.50 * coverage.totals.line + 0.30 * coverage.totals.functions + 0.20 * coverage.totals.regions);
    lane.status = coverage.totals.available ? "passed" : "degraded";
    lane.summary = coverage.totals.available
                       ? ("Runtime coverage: line " + format_double(coverage.totals.line) + "%, function " +
                          format_double(coverage.totals.functions) + "%, region/branch " +
                          format_double(coverage.totals.regions) + "%.")
                       : "Coverage evidence was unavailable.";
    lane.would_fail_gate = !coverage.critical_findings.empty() || lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"line_coverage", json_number(coverage.totals.line)},
                    {"function_coverage", json_number(coverage.totals.functions)},
                    {"branch_or_region_coverage", json_number(coverage.totals.regions)},
                    {"critical_file_count", json_int(static_cast<int>(kCriticalCoverageThresholds.size()))},
                    {"critical_files_below_threshold", json_int(static_cast<int>(coverage.critical_findings.size()))},
                    {"scored_source_scope", std::string("[\"src/**\",\"include/**\"]")},
                    {"per_file", coverage_per_file_json(coverage)}};
    lane.artifacts = {{"coverage profraw", "raw/coverage.profraw"},
                      {"coverage profdata", "raw/coverage.profdata"},
                      {"coverage json", "raw/coverage.json"},
                      {"coverage xml", "raw/coverage.xml"}};
    if (!coverage.totals.available) {
        lane.notes.push_back("Coverage requires a Clang build with llvm-profdata and llvm-cov.");
    }
    lane.findings = coverage.critical_findings;
    return lane;
}

Lane build_complexity_lane(const std::map<std::string, std::string>& metadata, const SourceAnalysis& analysis) {
    Lane lane;
    lane.slug = "complexity";
    lane.title = "Complexity";
    lane.formula =
        "50% average worst-function grade + 30% average per-file function grade + 20% files without severe hotspots";

    const bool oclint_available = metadata.contains("oclint_available") && metadata.at("oclint_available") == "1";
    const int oclint_exit = metadata.contains("oclint_exit") ? std::stoi(metadata.at("oclint_exit")) : 1;

    assign_lane_score(
        lane,
        0.50 * analysis.worst_function_grade_average + 0.30 * analysis.per_file_grade_average +
            0.20 * analysis.files_without_severe_hotspots_pct
    );
    lane.status = analysis.function_count > 0 ? "passed" : "degraded";
    if (analysis.complexity_evidence_engine == "oclint") {
        lane.summary = "Tracked " + std::to_string(analysis.function_count) +
                       " production functions using OCLint complexity evidence.";
    } else if (analysis.complexity_evidence_engine == "oclint+heuristic") {
        lane.summary = "Tracked " + std::to_string(analysis.function_count) +
                       " production functions using OCLint evidence with heuristic completion for " +
                       std::to_string(analysis.heuristic_completion_count) + " unmatched functions.";
    } else {
        lane.summary = "Tracked " + std::to_string(analysis.function_count) +
                       " production functions using the heuristic complexity fallback.";
    }
    lane.would_fail_gate = lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"average_worst_function_grade", json_number(analysis.worst_function_grade_average)},
                    {"average_per_file_function_grade", json_number(analysis.per_file_grade_average)},
                    {"files_without_severe_hotspots_pct", json_number(analysis.files_without_severe_hotspots_pct)},
                    {"function_count", json_int(analysis.function_count)},
                    {"evidence_engine", quote(analysis.complexity_evidence_engine)},
                    {"oclint_function_count", json_int(analysis.oclint_function_count)},
                    {"heuristic_completion_count", json_int(analysis.heuristic_completion_count)},
                    {"hotspots", hotspots_json(analysis.hotspots)},
                    {"scored_source_scope", std::string("[\"src/**\",\"include/**\"]")}};
    lane.artifacts = {{"quality report", "quality-report.json"},
                      {"oclint stdout", "raw/oclint-stdout.txt"},
                      {"oclint stderr", "raw/oclint-stderr.txt"},
                      {"oclint complexity xml", "raw/oclint-complexity.xml"}};
    for (const auto& hotspot : analysis.hotspots) {
        if (hotspot.severe) {
            lane.findings.push_back("Hotspot: " + hotspot.file + ":" + std::to_string(hotspot.start_line) +
                                    " " + hotspot.name + " complexity=" + std::to_string(hotspot.complexity));
        }
    }
    if (analysis.function_count == 0) {
        lane.notes.push_back("No production functions were detected by the fallback complexity heuristic.");
    } else if (analysis.complexity_evidence_engine == "oclint") {
        lane.notes.push_back("OCLint PMD output is the primary complexity evidence for this run.");
    } else if (analysis.complexity_evidence_engine == "oclint+heuristic") {
        lane.notes.push_back("OCLint evidence covered most production functions; unmatched functions retained heuristic metrics.");
    } else if (oclint_available) {
        lane.notes.push_back("OCLint was detected but did not yield usable complexity metrics; the heuristic fallback remained active.");
        lane.notes.push_back("Inspect raw/oclint-stderr.txt for command failures and rule-loading issues.");
    } else {
        lane.notes.push_back("OCLint was not available on PATH; the heuristic fallback remained active.");
    }
    if (oclint_available && analysis.complexity_evidence_engine != "oclint" &&
        analysis.complexity_evidence_engine != "oclint+heuristic" && oclint_exit != 0) {
        lane.notes.push_back("OCLint exited with code " + std::to_string(oclint_exit) + ".");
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
    assign_lane_score(lane, 0.80 * structural_score + 0.20 * lane_score_or_zero(static_lane));
    lane.status = "passed";
    lane.summary = "Scored source scope stayed within src/ and include/ production files.";
    lane.would_fail_gate = lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"structural_cleanliness", json_number(structural_score)},
                    {"static_issue_score", json_number(lane_score_or_zero(static_lane))},
                    {"file_inventory", std::string("{\"runtime_files\":") + json_int(analysis.runtime_files) +
                                           ",\"public_headers\":" + json_int(analysis.public_headers) +
                                           ",\"scored_files\":" + json_int(analysis.scored_files) + "}"},
                    {"line_count", json_int(analysis.line_count)},
                    {"meaningful_line_count", json_int(analysis.meaningful_line_count)},
                    {"oversized_runtime_file_count", json_int(analysis.oversized_runtime_files)},
                    {"oversized_public_header_count", json_int(analysis.oversized_headers)},
                    {"runtime_test_mixing_count", json_int(analysis.runtime_test_mixing_count)},
                    {"scored_source_scope", std::string("[\"src/**\",\"include/**\"]")}};
    lane.artifacts = {{"quality report", "quality-report.json"}};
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

    assign_lane_score(lane, 0.60 * dependency_score + 0.40 * code_score);
    lane.status = (!osv_available || !security_tidy_available) ? "degraded" : "passed";
    lane.summary = "OSV findings: " + std::to_string(osv_findings) +
                   "; clang-tidy security findings: " + std::to_string(security_findings) + ".";
    lane.would_fail_gate = lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"dependency_advisory_score", json_number(dependency_score)},
                    {"dependency_finding_count", json_int(osv_findings)},
                    {"code_security_score", json_number(code_score)},
                    {"code_security_finding_count", json_int(security_findings)},
                    {"scored_source_scope", std::string("[\"src/**\"]")}};
    lane.artifacts = {{"osv json", "raw/osv-scanner.json"},
                      {"osv stdout", "raw/osv-scanner-stdout.txt"},
                      {"osv stderr", "raw/osv-scanner-stderr.txt"},
                      {"clang-tidy security stdout", "raw/clang-tidy-security-stdout.txt"},
                      {"clang-tidy security stderr", "raw/clang-tidy-security-stderr.txt"}};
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

    assign_lane_score(lane, 0.85 * required_doc_score + 0.15 * api_doc_score);
    lane.status = (!doxygen_available || !api_docs_present) ? "degraded" : "passed";
    lane.summary = "Required docs present: " + std::to_string(present) + "/" +
                   std::to_string(required_docs.size()) + ".";
    lane.would_fail_gate = lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"required_doc_publication_coverage", json_number(required_doc_score)},
                    {"api_documentation_coverage", json_number(api_doc_score)}};
    lane.artifacts = {{"doxygen stdout", "raw/doxygen-stdout.txt"},
                      {"doxygen stderr", "raw/doxygen-stderr.txt"},
                      {"doxygen html index", "raw/doxygen/html/index.html"}};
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

    const DiagnosticsSummary diagnostics = parse_diagnostics_summary(args.report_root / "runtime/diagnostics.json");
    int structured_log_lines = 0;
    bool level_and_message_present = false;
    const bool structured_logs =
        validate_structured_logs(args.report_root / "runtime/application.log", structured_log_lines, level_and_message_present);
    const bool diagnostics_bundle =
        diagnostics.bundle_present && diagnostics.valid_json && !diagnostics.service_name.empty() &&
        !diagnostics.generated_at.empty();
    const bool subsystem_timings = diagnostics.timings_present;
    const bool stable_paths = fs::exists(args.report_root / "raw") && fs::exists(args.report_root / "runtime");
    const fs::path telemetry_plot = args.report_root / "runtime/telemetry.png";
    const bool telemetry_generated =
        diagnostics_bundle && subsystem_timings ? write_telemetry_png(telemetry_plot, diagnostics) : false;

    const double diagnostics_score = diagnostics_bundle ? 100.0 : 0.0;
    const double logs_score = structured_logs && level_and_message_present ? 100.0 : 0.0;
    const double machine_score = 100.0;
    const double timings_score = subsystem_timings ? 100.0 : 0.0;
    const double paths_score = stable_paths ? 100.0 : 0.0;

    assign_lane_score(lane,
                      0.30 * diagnostics_score + 0.25 * logs_score + 0.20 * machine_score +
                          0.15 * timings_score + 0.10 * paths_score);
    lane.status = diagnostics_bundle && structured_logs && level_and_message_present
                      ? (subsystem_timings ? "passed" : "degraded")
                      : "failed";
    lane.summary = "Diagnostics bundle " + std::string(diagnostics_bundle ? "present" : "missing") +
                   "; structured log " +
                   std::string((structured_logs && level_and_message_present) ? "valid" : "missing") + ".";
    lane.would_fail_gate = lane.status == "failed" || lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"diagnostics_bundle", json_number(diagnostics_score)},
                    {"diagnostics_bundle_valid", json_bool(diagnostics.valid_json)},
                    {"structured_logs", json_number(logs_score)},
                    {"structured_log_line_count", json_int(structured_log_lines)},
                    {"structured_logs_have_level_and_message", json_bool(level_and_message_present)},
                    {"machine_readable_report", json_number(machine_score)},
                    {"subsystem_timings", json_number(timings_score)},
                    {"stable_paths", json_number(paths_score)},
                    {"service_name", quote(diagnostics.service_name)},
                    {"findings_present", json_bool(diagnostics.findings_present)},
                    {"scored_source_scope", std::string("[\"src/**\"]")}};
    lane.artifacts = {{"diagnostics bundle", "runtime/diagnostics.json"},
                      {"application log", "runtime/application.log"}};
    if (telemetry_generated) {
        lane.artifacts.push_back({"telemetry plot", "runtime/telemetry.png"});
    }
    if (!diagnostics_bundle) {
        lane.findings.push_back("Smoke run did not emit a diagnostics bundle.");
    }
    if (!structured_logs) {
        lane.findings.push_back("Smoke run did not emit structured JSON logs.");
    } else if (!level_and_message_present) {
        lane.findings.push_back("Structured logs were present but did not expose level/message fields.");
    }
    if (!subsystem_timings) {
        lane.findings.push_back("Diagnostics bundle did not include the expected subsystem timing fields.");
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

    assign_lane_score(lane, 0.30 * average_score + 0.25 * p95_score + 0.20 * hot_path_score + 0.25 * memory_score);
    lane.status = (benchmark.available && budgets.available) ? "passed" : "degraded";
    lane.summary = benchmark.available ? ("average=" + format_double(benchmark.average_latency_ms) +
                                          "ms, p95=" + format_double(benchmark.p95_latency_ms) + "ms.")
                                       : "Performance benchmark evidence was unavailable.";
    lane.would_fail_gate = lane_score_or_zero(lane) < kAdvisoryGateScore;
    lane.metrics = {{"average_latency_budget_score", json_number(average_score)},
                    {"p95_latency_budget_score", json_number(p95_score)},
                    {"hot_path_latency_budget_score", json_number(hot_path_score)},
                    {"peak_memory_budget_score", json_number(memory_score)},
                    {"average_latency_ms", json_number(benchmark.average_latency_ms)},
                    {"p95_latency_ms", json_number(benchmark.p95_latency_ms)},
                    {"hot_path_name", quote(benchmark.hot_path_name)},
                    {"hot_path_latency_ms", json_number(benchmark.hot_path_latency_ms)},
                    {"peak_memory_bytes", json_number(benchmark.peak_memory_bytes)},
                    {"budget_reference_file", quote("config/performance-budgets.json")},
                    {"scored_source_scope", std::string("[\"src/**\"]")}};
    lane.artifacts = {{"performance benchmark", "raw/performance-benchmark.json"}};
    if (!benchmark.available) {
        lane.notes.push_back("Benchmark JSON was not produced.");
    }
    if (!budgets.available) {
        lane.notes.push_back("Performance budgets were not readable.");
    }
    return lane;
}

Lane build_mutation_lane(const CliArgs& args) {
    Lane lane;
    lane.slug = "mutation-testing";
    lane.title = "Mutation Testing";
    lane.formula = "Deep check: killed mutants / total classified mutants when a mutation run artifact exists";

    const MutationSummary summary = parse_mutation_summary(args.report_root.parent_path() / "mutation/summary.json");
    if (!summary.artifact_present) {
        lane.status = "degraded";
        lane.summary = "No mutation-testing artifact is present yet.";
        lane.would_fail_gate = false;
        lane.metrics = {{"artifact_present", json_bool(false)},
                        {"supported_platforms", std::string("[\"linux\",\"wsl\"]")},
                        {"scored_source_scope", std::string("[\"src/**\"]")}};
        lane.notes = {"Run scripts/mutation.sh on Linux or WSL to populate this lane.",
                      "Mutation testing remains a deep check and does not block commits in this base template."};
        return lane;
    }

    const int total = summary.killed + summary.survived + summary.suspicious + summary.timed_out;
    lane.score = summary.score ? std::optional<double>(clamp_score(*summary.score))
                               : (total > 0 ? std::optional<double>(clamp_score(percentage(summary.killed, total)))
                                            : std::nullopt);
    if (lane.score) {
        lane.grade = grade_for_score(*lane.score);
    }
    lane.status = summary.completed ? "passed" : "degraded";
    lane.summary = summary.summary.empty()
                       ? ("Killed: " + std::to_string(summary.killed) + " | survived: " +
                          std::to_string(summary.survived) + " | suspicious: " +
                          std::to_string(summary.suspicious) + " | timeouts: " +
                          std::to_string(summary.timed_out))
                       : summary.summary;
    lane.would_fail_gate = summary.survived > 0;
    lane.metrics = {{"artifact_present", json_bool(true)},
                    {"completed", json_bool(summary.completed)},
                    {"killed_mutants", json_int(summary.killed)},
                    {"survived_mutants", json_int(summary.survived)},
                    {"suspicious_mutants", json_int(summary.suspicious)},
                    {"timeout_mutants", json_int(summary.timed_out)},
                    {"total_classified_mutants", json_int(total)},
                    {"scored_source_scope", std::string("[\"src/**\"]")}};
    lane.artifacts = summary.artifacts;
    lane.notes = summary.notes;
    if (summary.survived > 0) {
        lane.findings.push_back(std::to_string(summary.survived) +
                                " mutants survived, which means some tests are not semantically specific enough.");
    }
    if (summary.suspicious > 0) {
        lane.findings.push_back(std::to_string(summary.suspicious) +
                                " mutants produced suspicious outcomes and should be reviewed.");
    }
    if (summary.timed_out > 0) {
        lane.findings.push_back(std::to_string(summary.timed_out) + " mutants timed out during execution.");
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
           "\"score_chart\":\"score-summary.png\",\"operator_summary_markdown\":\"operator-summary.md\","
           "\"raw_dir\":\"raw\",\"runtime_dir\":\"runtime\"}";
}

std::string quality_vector_json(const std::vector<Lane>& lanes) {
    std::map<std::string, std::optional<double>> scores;
    for (const auto& lane : lanes) {
        scores[lane.slug] = lane.score;
    }
    std::ostringstream output;
    output << "{"
           << "\"buildability\":" << json_optional_number(scores["buildability"]) << ","
           << "\"static_correctness\":" << json_optional_number(scores["static-correctness"]) << ","
           << "\"dynamic_correctness\":" << json_optional_number(scores["dynamic-correctness"]) << ","
           << "\"adversarial_robustness\":" << json_optional_number(scores["adversarial-robustness"]) << ","
           << "\"performance\":" << json_optional_number(scores["performance"]) << ","
           << "\"resource_efficiency\":" << json_optional_number(scores["performance"]) << ","
           << "\"maintainability\":" << json_optional_number(scores["complexity"]) << ","
           << "\"security_and_supply_chain\":" << json_optional_number(scores["security"]) << ","
           << "\"documentation_and_explainability\":" << json_optional_number(scores["documentation"]) << ","
           << "\"operational_diagnosability\":" << json_optional_number(scores["diagnosability"]) << "}";
    return output.str();
}

std::vector<const Lane*> weakest_scored_lanes(const std::vector<Lane>& lanes, const std::size_t count) {
    std::vector<const Lane*> scored;
    for (const auto& lane : lanes) {
        if (lane.score) {
            scored.push_back(&lane);
        }
    }
    std::sort(scored.begin(), scored.end(), [](const Lane* lhs, const Lane* rhs) {
        if (lane_score_or_zero(*lhs) != lane_score_or_zero(*rhs)) {
            return lane_score_or_zero(*lhs) < lane_score_or_zero(*rhs);
        }
        return lhs->title < rhs->title;
    });
    if (scored.size() > count) {
        scored.resize(count);
    }
    return scored;
}

std::string weakest_lanes_json(const std::vector<Lane>& lanes, const std::size_t count) {
    const auto weakest = weakest_scored_lanes(lanes, count);
    std::ostringstream output;
    output << "[";
    for (std::size_t index = 0; index < weakest.size(); ++index) {
        if (index != 0) {
            output << ",";
        }
        output << "{"
               << "\"slug\":" << quote(weakest[index]->slug) << ","
               << "\"title\":" << quote(weakest[index]->title) << ","
               << "\"status\":" << quote(weakest[index]->status) << ","
               << "\"score\":" << json_optional_number(weakest[index]->score) << ","
               << "\"grade\":" << json_optional_string(weakest[index]->grade) << ","
               << "\"summary\":" << quote(weakest[index]->summary) << "}";
    }
    output << "]";
    return output.str();
}

std::string top_hotspots_json(const SourceAnalysis& analysis, const std::size_t count) {
    std::ostringstream output;
    output << "[";
    const std::size_t limit = std::min(count, analysis.hotspots.size());
    for (std::size_t index = 0; index < limit; ++index) {
        if (index != 0) {
            output << ",";
        }
        const auto& hotspot = analysis.hotspots[index];
        output << "{"
               << "\"file\":" << quote(hotspot.file) << ","
               << "\"function\":" << quote(hotspot.name) << ","
               << "\"line\":" << json_int(hotspot.start_line) << ","
               << "\"complexity\":" << json_int(hotspot.complexity) << ","
               << "\"grade\":" << json_number(hotspot.grade) << "}";
    }
    output << "]";
    return output.str();
}

std::string degraded_lanes_json(const std::vector<Lane>& lanes) {
    std::ostringstream output;
    output << "[";
    bool first = true;
    for (const auto& lane : lanes) {
        if (lane.status == "passed") {
            continue;
        }
        if (!first) {
            output << ",";
        }
        first = false;
        output << "{"
               << "\"slug\":" << quote(lane.slug) << ","
               << "\"title\":" << quote(lane.title) << ","
               << "\"status\":" << quote(lane.status) << ","
               << "\"score\":" << json_optional_number(lane.score) << ","
               << "\"summary\":" << quote(lane.summary) << "}";
    }
    output << "]";
    return output.str();
}

std::string operator_summary_json(const double overall_score,
                                  const std::string& overall_grade,
                                  const std::string& overall_status,
                                  const bool overall_would_fail,
                                  const std::vector<Lane>& lanes,
                                  const SourceAnalysis& analysis,
                                  const JUnitMetrics& dynamic_junit,
                                  const FuzzReport& fuzz_report,
                                  const CoverageReport& fuzz_coverage,
                                  const std::string& known_gaps,
                                  const std::string& planned_deep_checks,
                                  const std::vector<ToolAvailability>& tools) {
    int corpus_file_count = 0;
    int replay_case_count = 0;
    int replay_case_pass_count = 0;
    int generated_case_count = 0;
    int executed_case_count = 0;
    for (const auto& target : fuzz_report.targets) {
        corpus_file_count += target.corpus_file_count;
        replay_case_count += target.replay_case_count;
        replay_case_pass_count += target.replay_case_pass_count;
        generated_case_count += target.generated_case_count;
        executed_case_count += target.executed_case_count;
    }

    std::ostringstream output;
    output << "{"
           << "\"overall_score\":" << json_number(overall_score) << ","
           << "\"overall_grade\":" << quote(overall_grade) << ","
           << "\"overall_status\":" << quote(overall_status) << ","
           << "\"would_fail_gate\":" << json_bool(overall_would_fail) << ","
           << "\"weakest_lanes\":" << weakest_lanes_json(lanes, 3) << ","
           << "\"top_hotspots\":" << top_hotspots_json(analysis, 3) << ","
           << "\"test_counts\":{"
           << "\"tests\":" << json_int(dynamic_junit.tests) << ","
           << "\"failures\":" << json_int(dynamic_junit.failures) << ","
           << "\"skipped\":" << json_int(dynamic_junit.skipped) << "},"
           << "\"adversarial_evidence\":{"
           << "\"target_count\":" << json_int(static_cast<int>(fuzz_report.targets.size())) << ","
           << "\"corpus_file_count\":" << json_int(corpus_file_count) << ","
           << "\"replay_case_count\":" << json_int(replay_case_count) << ","
           << "\"replay_case_pass_count\":" << json_int(replay_case_pass_count) << ","
           << "\"generated_case_count\":" << json_int(generated_case_count) << ","
           << "\"executed_case_count\":" << json_int(executed_case_count) << ","
           << "\"reached_source_file_count\":" << json_int(static_cast<int>(fuzz_coverage.reached_files.size()))
           << ","
           << "\"reached_source_files\":" << json_string_array(fuzz_coverage.reached_files) << "},"
           << "\"degraded_lanes\":" << degraded_lanes_json(lanes) << ","
           << "\"known_gaps\":" << known_gaps << ","
           << "\"planned_deep_checks\":" << planned_deep_checks << ","
           << "\"tool_availability\":" << tool_availability_json(tools) << "}";
    return output.str();
}

std::string tool_availability_html(const std::vector<ToolAvailability>& tools) {
    if (tools.empty()) {
        return "<p>None.</p>";
    }
    std::ostringstream html;
    html << "<table class=\"metrics\">";
    for (const auto& tool : tools) {
        html << "<tr><th>" << html_escape(tool.title) << "</th><td><strong>"
             << (tool.available ? "available" : "missing") << "</strong> <code>"
             << html_escape(tool.expected_in) << "</code>";
        if (!tool.impacted_lanes.empty()) {
            html << "<br>Impacts: " << html_escape(join_values(tool.impacted_lanes, ", "));
        }
        if (!tool.note.empty()) {
            html << "<br>" << html_escape(tool.note);
        }
        html << "</td></tr>";
    }
    html << "</table>";
    return html.str();
}

std::string summary_list_html(const std::string& json_text,
                              const std::string& primary_key,
                              const std::string& secondary_key) {
    const auto parsed = parse_json_text(json_text);
    if (!parsed || !parsed->is_array() || parsed->array_value.empty()) {
        return "<p>None.</p>";
    }

    std::ostringstream html;
    html << "<ul>";
    for (const auto& item : parsed->array_value) {
        const std::string primary = json_string_or(item.get(primary_key));
        const std::string secondary = json_string_or(item.get(secondary_key));
        html << "<li><strong>" << html_escape(primary) << "</strong>";
        if (!secondary.empty()) {
            html << ": " << html_escape(secondary);
        }
        html << "</li>";
    }
    html << "</ul>";
    return html.str();
}

std::string operator_summary_markdown(const double overall_score,
                                      const std::string& overall_grade,
                                      const std::string& overall_status,
                                      const bool overall_would_fail,
                                      const std::vector<Lane>& lanes,
                                      const SourceAnalysis& analysis,
                                      const JUnitMetrics& dynamic_junit,
                                      const FuzzReport& fuzz_report,
                                      const CoverageReport& fuzz_coverage,
                                      const std::vector<ToolAvailability>& tools) {
    int corpus_file_count = 0;
    int replay_case_count = 0;
    int replay_case_pass_count = 0;
    int generated_case_count = 0;
    int executed_case_count = 0;
    for (const auto& target : fuzz_report.targets) {
        corpus_file_count += target.corpus_file_count;
        replay_case_count += target.replay_case_count;
        replay_case_pass_count += target.replay_case_pass_count;
        generated_case_count += target.generated_case_count;
        executed_case_count += target.executed_case_count;
    }

    std::ostringstream markdown;
    markdown << "# SaferCpp Quality Summary\n\n";
    markdown << "- Overall: " << format_double(overall_score) << " " << overall_grade << " (`" << overall_status
             << "`, would_fail_gate=" << (overall_would_fail ? "true" : "false") << ")\n";

    const auto weakest = weakest_scored_lanes(lanes, 3);
    if (!weakest.empty()) {
        markdown << "- Weakest lanes: ";
        for (std::size_t index = 0; index < weakest.size(); ++index) {
            if (index != 0) {
                markdown << "; ";
            }
            markdown << weakest[index]->title << " "
                     << (weakest[index]->score ? format_double(*weakest[index]->score) + "/100"
                                               : std::string("Informational"))
                     << " " << weakest[index]->grade.value_or({});
        }
        markdown << '\n';
    }

    if (!analysis.hotspots.empty()) {
        const auto& hotspot = analysis.hotspots.front();
        markdown << "- Worst hotspot: " << hotspot.file << ":" << hotspot.start_line << " " << hotspot.name
                 << " complexity=" << hotspot.complexity << " grade=" << format_double(hotspot.grade) << '\n';
    }

    markdown << "- Tests: " << dynamic_junit.tests << " executed, " << dynamic_junit.failures << " failed, "
             << dynamic_junit.skipped << " skipped\n";
    markdown << "- Adversarial evidence: targets=" << fuzz_report.targets.size()
             << ", corpus=" << corpus_file_count << ", generated=" << generated_case_count
             << ", executed=" << executed_case_count << ", replay=" << replay_case_pass_count << "/"
             << replay_case_count << ", reached_files=" << fuzz_coverage.reached_files.size() << '\n';

    std::vector<std::string> degraded_lanes;
    for (const auto& lane : lanes) {
        if (lane.status != "passed") {
            degraded_lanes.push_back(lane.title + " (" + lane.status + ")");
        }
    }
    markdown << "- Degraded lanes: "
             << (degraded_lanes.empty() ? std::string("none") : join_values(degraded_lanes, "; ")) << '\n';

    std::vector<std::string> missing_routine_tools;
    for (const auto& tool : tools) {
        if (!tool.available && tool.expected_in == "routine") {
            missing_routine_tools.push_back(tool.title);
        }
    }

    std::vector<std::string> gap_titles;
    for (const auto& lane : lanes) {
        if (!lane.notes.empty()) {
            gap_titles.push_back(lane.title);
        }
    }
    const auto mutation_lane = std::find_if(lanes.begin(), lanes.end(), [](const Lane& lane) {
        return lane.slug == "mutation-testing";
    });

    markdown << "- Missing routine tools: "
             << (missing_routine_tools.empty() ? std::string("none")
                                              : join_values(missing_routine_tools, ", "))
             << '\n';
    markdown << "- Known gaps: "
             << (gap_titles.empty() ? std::string("none") : join_values(gap_titles, ", ")) << '\n';
    markdown << "- Deep checks: mutation="
             << (mutation_lane == lanes.end() ? std::string("lane unavailable") : mutation_lane->summary)
             << "; ASan/UBSan, TSan, and extended fuzzing stay in deep workflows\n";
    return markdown.str();
}

std::string adversarial_evidence_json(const Lane& lane,
                                      const FuzzReport& fuzz_report,
                                      const CoverageReport& fuzz_coverage) {
    int corpus_file_count = 0;
    int replay_case_count = 0;
    int replay_case_pass_count = 0;
    int generated_case_count = 0;
    int executed_case_count = 0;
    for (const auto& target : fuzz_report.targets) {
        corpus_file_count += target.corpus_file_count;
        replay_case_count += target.replay_case_count;
        replay_case_pass_count += target.replay_case_pass_count;
        generated_case_count += target.generated_case_count;
        executed_case_count += target.executed_case_count;
    }

    std::string replay_usefulness = "null";
    for (const auto& metric : lane.metrics) {
        if (metric.name == "replay_regression_usefulness") {
            replay_usefulness = metric.json_value;
            break;
        }
    }

    std::ostringstream output;
    output << "{"
           << "\"status\":" << quote(lane.status) << ","
           << "\"score\":" << json_optional_number(lane.score) << ","
           << "\"grade\":" << json_optional_string(lane.grade) << ","
           << "\"summary\":" << quote(lane.summary) << ","
           << "\"would_fail_gate\":" << json_bool(lane.would_fail_gate) << ","
           << "\"replay_regression_usefulness\":" << replay_usefulness << ","
           << "\"target_count\":" << json_int(static_cast<int>(fuzz_report.targets.size())) << ","
           << "\"corpus_file_count\":" << json_int(corpus_file_count) << ","
           << "\"replay_case_count\":" << json_int(replay_case_count) << ","
           << "\"replay_case_pass_count\":" << json_int(replay_case_pass_count) << ","
           << "\"generated_case_count\":" << json_int(generated_case_count) << ","
           << "\"executed_case_count\":" << json_int(executed_case_count) << ","
           << "\"reached_source_file_count\":" << json_int(static_cast<int>(fuzz_coverage.reached_files.size()))
           << ","
           << "\"reached_source_files\":" << json_string_array(fuzz_coverage.reached_files) << ","
           << "\"targets\":" << fuzz_targets_json(fuzz_report) << "}\n";
    return output.str();
}

std::string lane_metric_table_html(const std::vector<Metric>& metrics) {
    if (metrics.empty()) {
        return "<p>None.</p>";
    }
    std::ostringstream html;
    html << "<table class=\"metrics\">";
    for (const auto& metric : metrics) {
        const auto rendered = metrics_pretty_json(metric.json_value);
        const auto trimmed = trim(metric.json_value);
        html << "<tr><th>" << html_escape(metric.name) << "</th><td>";
        if (!trimmed.empty() && (trimmed.front() == '{' || trimmed.front() == '[')) {
            html << "<pre>" << html_escape(rendered) << "</pre>";
        } else {
            html << html_escape(rendered);
        }
        html << "</td></tr>";
    }
    html << "</table>";
    return html.str();
}

std::string lane_artifacts_html(const std::vector<Artifact>& artifacts) {
    if (artifacts.empty()) {
        return "<p>None.</p>";
    }
    std::ostringstream html;
    html << "<ul>";
    for (const auto& artifact : artifacts) {
        html << "<li><a href=\"" << html_escape(artifact.path) << "\">" << html_escape(artifact.label) << "</a></li>";
    }
    html << "</ul>";
    return html.str();
}

std::string string_list_html(const std::vector<std::string>& items) {
    if (items.empty()) {
        return "<p>None.</p>";
    }
    std::ostringstream html;
    html << "<ul>";
    for (const auto& item : items) {
        html << "<li>" << html_escape(item) << "</li>";
    }
    html << "</ul>";
    return html.str();
}

std::string footer_items_html(const std::string& json_text, const std::string& detail_key) {
    const auto parsed = parse_json_text(json_text);
    if (!parsed || !parsed->is_array() || parsed->array_value.empty()) {
        return "<p>None.</p>";
    }
    std::ostringstream html;
    html << "<ul>";
    for (const auto& item : parsed->array_value) {
        const std::string title = json_string_or(item.get("title"));
        const std::string status = json_string_or(item.get("status"));
        const std::string detail = json_string_or(item.get(detail_key));
        html << "<li><strong>" << html_escape(title) << "</strong>";
        if (!status.empty()) {
            html << " <code>" << html_escape(status) << "</code>";
        }
        if (!detail.empty()) {
            html << ": " << html_escape(detail);
        }
        html << "</li>";
    }
    html << "</ul>";
    return html.str();
}

std::string score_text(const Lane& lane) {
    return lane.score ? format_double(*lane.score) + "/100" : "Informational";
}

std::string grade_text(const Lane& lane) {
    return lane.grade.value_or({});
}

std::string html_for_report(const std::string& overall_score,
                            const std::string& overall_grade,
                            const std::string& overall_status,
                            const std::string& overall_summary,
                            const bool overall_would_fail,
                            const std::vector<Lane>& lanes,
                            const SourceAnalysis& analysis,
                            const JUnitMetrics& dynamic_junit,
                            const FuzzReport& fuzz_report,
                            const CoverageReport& fuzz_coverage,
                            const std::vector<ToolAvailability>& tools,
                            const std::string& history_label,
                            const std::string& known_gaps,
                            const std::string& planned_deep_checks) {
    int corpus_file_count = 0;
    int replay_case_count = 0;
    int replay_case_pass_count = 0;
    int generated_case_count = 0;
    int executed_case_count = 0;
    for (const auto& target : fuzz_report.targets) {
        corpus_file_count += target.corpus_file_count;
        replay_case_count += target.replay_case_count;
        replay_case_pass_count += target.replay_case_pass_count;
        generated_case_count += target.generated_case_count;
        executed_case_count += target.executed_case_count;
    }

    std::ostringstream html;
    html << "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\">"
         << "<title>SaferCpp Quality Report</title>"
         << "<style>"
         << "body{font-family:Georgia,\"Times New Roman\",serif;background:radial-gradient(circle at top left,rgba(16,94,115,.12),transparent 32%),linear-gradient(180deg,#f7f4ed 0%,#efe7da 100%);color:#182028;margin:0;padding:2rem;}"
         << ".hero,.card,.footer{background:rgba(255,255,255,.9);border:1px solid #d7d0c4;border-radius:18px;box-shadow:0 10px 28px rgba(16,33,43,.06);}"
         << ".hero{padding:1.5rem;}.grid,.footers{display:grid;gap:1rem;margin-top:1.5rem;}.grid{grid-template-columns:repeat(auto-fit,minmax(320px,1fr));}.footers{grid-template-columns:repeat(auto-fit,minmax(280px,1fr));}"
         << ".card,.footer{padding:1rem 1.1rem;}.lane-header{display:flex;justify-content:space-between;gap:.75rem;align-items:center;}"
         << ".status{font-weight:700;text-transform:uppercase;font-size:.78rem;letter-spacing:.06em;border-radius:999px;padding:.25rem .6rem;background:#eef2f4;}"
         << ".passed{color:#1f6f43;}.degraded{color:#8a6100;}.failed{color:#a83f39;}"
         << "code{background:#eef2f4;padding:.1rem .3rem;border-radius:6px;}ul{padding-left:1.2rem;}li{margin:.25rem 0;}table.metrics{border-collapse:collapse;width:100%;}table.metrics th,table.metrics td{border-top:1px solid #d7d0c4;padding:.45rem .35rem;text-align:left;vertical-align:top;}table.metrics th{width:38%;}pre{white-space:pre-wrap;word-break:break-word;margin:0;}"
         << "</style></head><body>";
    html << "<section class=\"hero\"><h1>SaferCpp Quality Report</h1>"
         << "<p>Overall advisory score: <strong>" << overall_score << "</strong> (<strong>" << overall_grade
         << "</strong>)</p><p><strong>Status:</strong> " << html_escape(overall_status)
         << "</p><p>" << html_escape(overall_summary) << "</p><p><strong>Would fail a gate:</strong> "
         << (overall_would_fail ? "yes" : "no") << "</p><p>History label: <code>" << html_escape(history_label)
         << "</code></p><p><a href=\"score-summary.png\">Score Chart</a></p></section>";
    html << "<section class=\"grid\">"
         << "<article class=\"card\"><h2>Operator Summary</h2><p><strong>Tests:</strong> " << dynamic_junit.tests
         << " executed, " << dynamic_junit.failures << " failed, " << dynamic_junit.skipped
         << " skipped.</p><p><strong>Adversarial evidence:</strong> corpus " << corpus_file_count << ", generated "
         << generated_case_count << ", executed " << executed_case_count << ", replay " << replay_case_pass_count
         << "/" << replay_case_count << ", reached files " << fuzz_coverage.reached_files.size() << ".</p>"
         << "<h3>Weakest Lanes</h3>" << summary_list_html(weakest_lanes_json(lanes, 3), "title", "summary")
         << "<h3>Top Hotspots</h3>" << summary_list_html(top_hotspots_json(analysis, 3), "function", "file")
         << "</article>"
         << "<article class=\"card\"><h2>Tool Availability</h2>" << tool_availability_html(tools)
         << "</article>";
    if (!fuzz_coverage.reached_files.empty()) {
        html << "<article class=\"card\"><h2>Reached Production Files</h2>"
             << string_list_html(fuzz_coverage.reached_files) << "</article>";
    }
    html << "</section>";
    html << "<section class=\"grid\">";
    for (const auto& lane : lanes) {
        html << "<article class=\"card\"><div class=\"lane-header\"><h2>" << html_escape(lane.title)
             << "</h2><span class=\"status " << lane.status << "\">" << html_escape(lane.status)
             << "</span></div><p><strong>Score:</strong> " << html_escape(score_text(lane));
        if (!grade_text(lane).empty()) {
            html << " " << html_escape(grade_text(lane));
        }
        html << "</p><p><strong>Formula:</strong> " << html_escape(lane.formula)
             << "</p><p>" << html_escape(lane.summary) << "</p><p><strong>Would fail a gate:</strong> "
             << (lane.would_fail_gate ? "yes" : "no") << "</p><h3>Metrics</h3>"
             << lane_metric_table_html(lane.metrics) << "<h3>Findings</h3>" << string_list_html(lane.findings)
             << "<h3>Notes</h3>" << string_list_html(lane.notes) << "<h3>Artifacts</h3>"
             << lane_artifacts_html(lane.artifacts);
        html << "</article>";
    }
    html << "</section><section class=\"footers\"><article class=\"footer\"><h2>Known Gaps</h2>"
         << footer_items_html(known_gaps, "detail")
         << "</article><article class=\"footer\"><h2>Planned Deep Checks</h2>"
         << footer_items_html(planned_deep_checks, "notes")
         << "</article></section></body></html>";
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

bool write_telemetry_png(const fs::path& path, const DiagnosticsSummary& summary) {
    if (!summary.timings_present) {
        return false;
    }

    constexpr int width = 640;
    constexpr int height = 240;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width * height * 4), 255U);
    fill_rect(pixels, width, height, 0, 0, width, height, {248, 244, 237, 255});
    fill_rect(pixels, width, height, 36, 24, 568, 180, {255, 255, 255, 255});
    fill_rect(pixels, width, height, 36, 204, 568, 2, {186, 192, 198, 255});

    const std::array<double, 4> values{summary.average_latency_ms,
                                       summary.p95_latency_ms,
                                       summary.hot_path_latency_ms,
                                       summary.total_duration_ms};
    const std::array<Color, 4> colors{{{47, 125, 50, 255},
                                       {165, 102, 0, 255},
                                       {16, 94, 115, 255},
                                       {157, 28, 28, 255}}};
    const double ceiling = std::max(1.0, *std::max_element(values.begin(), values.end()));
    for (std::size_t index = 0; index < values.size(); ++index) {
        const int bar_x = 72 + static_cast<int>(index) * 132;
        const int bar_height = static_cast<int>((values[index] / ceiling) * 156.0);
        fill_rect(pixels, width, height, bar_x, 204 - bar_height, 64, bar_height, colors[index]);
        fill_rect(pixels, width, height, bar_x, 212, 64, 8, {214, 218, 223, 255});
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

    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        return false;
    }
    output.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return static_cast<bool>(output);
}

Color score_color(const Lane& lane) {
    if (lane.status == "failed") {
        return {187, 72, 62, 255};
    }
    if (lane.status == "degraded") {
        return {210, 154, 54, 255};
    }
    const double score = lane_score_or_zero(lane);
    if (score >= 85.0) {
        return {52, 132, 82, 255};
    }
    if (score >= 70.0) {
        return {92, 146, 64, 255};
    }
    return {182, 118, 44, 255};
}

bool write_png_summary(const fs::path& path, const std::vector<Lane>& lanes, const double overall_score) {
    std::vector<const Lane*> scored_lanes;
    for (const auto& lane : lanes) {
        if (lane.score) {
            scored_lanes.push_back(&lane);
        }
    }
    constexpr int width = 960;
    const int height = 80 + static_cast<int>(scored_lanes.size()) * 46;
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width * height * 4), 255U);

    fill_rect(pixels, width, height, 0, 0, width, height, {244, 241, 234, 255});
    fill_rect(pixels, width, height, 32, 24, 896, 24, {215, 221, 227, 255});
    fill_rect(pixels, width, height, 32, 24, static_cast<int>(overall_score / 100.0 * 896.0), 24,
              {28, 101, 158, 255});

    for (std::size_t index = 0; index < scored_lanes.size(); ++index) {
        const int y = 64 + static_cast<int>(index) * 46;
        fill_rect(pixels, width, height, 48, y, 864, 18, {223, 227, 231, 255});
        fill_rect(pixels,
                  width,
                  height,
                  48,
                  y,
                  static_cast<int>(lane_score_or_zero(*scored_lanes[index]) / 100.0 * 864.0),
                  18,
                  score_color(*scored_lanes[index]));
        if (scored_lanes[index]->would_fail_gate) {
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
    SourceAnalysis source_analysis = analyze_source(args.source_root);
    if (!merge_oclint_complexity(raw_dir / "oclint-complexity.xml", args.source_root, source_analysis)) {
        source_analysis.complexity_evidence_engine = "heuristic";
        source_analysis.oclint_function_count = 0;
        source_analysis.heuristic_completion_count = source_analysis.function_count;
    }

    Lane buildability = build_buildability_lane(args, metadata, build_info);
    Lane static_correctness = build_static_lane(raw_dir, metadata);
    Lane dynamic_correctness = build_dynamic_lane(raw_dir, args.source_root, metadata);
    Lane adversarial = build_adversarial_lane(raw_dir, args.source_root, metadata);
    Lane coverage = build_coverage_lane(raw_dir, args.source_root);
    Lane complexity = build_complexity_lane(metadata, source_analysis);
    Lane clean_code = build_clean_code_lane(source_analysis, static_correctness);
    Lane performance = build_performance_lane(args);
    Lane security = build_security_lane(raw_dir, metadata);
    Lane mutation = build_mutation_lane(args);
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
                            mutation,
                            documentation,
                            diagnosability};

    int degraded_count = 0;
    int failed_count = 0;
    double overall_score = 0.0;
    for (const auto& [weight, lane] : weighted) {
        overall_score += weight * lane_score_or_zero(*lane);
        degraded_count += lane->status == "degraded" ? 1 : 0;
        failed_count += lane->status == "failed" ? 1 : 0;
    }
    overall_score = clamp_score(overall_score);
    const std::string overall_grade = grade_for_score(overall_score);
    const std::string overall_status = failed_count > 0 ? "failed" : degraded_count > 0 ? "degraded" : "passed";
    const bool overall_would_fail = overall_status == "failed" || overall_score < kAdvisoryGateScore;
    const std::string overall_summary = "Advisory quality score with " + std::to_string(degraded_count) +
                                        " degraded routine lanes and " + std::to_string(failed_count) +
                                        " failed routine lanes.";
    const std::string overall_formula =
        "12% buildability + 14% static correctness + 14% dynamic correctness + 10% adversarial robustness + "
        "14% coverage + 12% complexity + 12% clean code + 10% performance + 10% security + 5% documentation + "
        "5% operational diagnosability";

    const CoverageReport runtime_coverage = parse_coverage_report(raw_dir / "coverage.json", args.source_root, true);
    if (runtime_coverage.totals.available) {
        write_text(raw_dir / "coverage.xml", coverage_xml(runtime_coverage.totals));
    }
    const CoverageReport fuzz_coverage = parse_coverage_report(raw_dir / "fuzz-coverage.json", args.source_root, false);
    if (fuzz_coverage.totals.available) {
        write_text(raw_dir / "fuzz-coverage.xml", coverage_xml(fuzz_coverage.totals));
    }
    const JUnitMetrics dynamic_junit = parse_junit(raw_dir / "ctest-junit.xml");
    const FuzzReport fuzz_report = parse_fuzz_report(raw_dir / "fuzz-targets.json");
    const std::vector<ToolAvailability> tools = build_tool_availability(metadata);
    const std::string known_gaps = known_gaps_json(lanes);
    const std::string planned_deep_checks = planned_deep_checks_json(args.source_root);
    const std::string operator_summary = operator_summary_json(overall_score,
                                                               overall_grade,
                                                               overall_status,
                                                               overall_would_fail,
                                                               lanes,
                                                               source_analysis,
                                                               dynamic_junit,
                                                               fuzz_report,
                                                               fuzz_coverage,
                                                               known_gaps,
                                                               planned_deep_checks,
                                                               tools);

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
           << "\"formula\":" << quote(overall_formula) << ","
           << "\"summary\":"
           << quote(overall_summary) << ","
           << "\"would_fail_gate\":" << json_bool(overall_would_fail) << "},";
    report << "\"quality_vector\":" << quality_vector_json(lanes) << ",";
    report << "\"lanes\":[";
    for (std::size_t index = 0; index < lanes.size(); ++index) {
        if (index != 0) {
            report << ",";
        }
        report << lane_json(lanes[index]);
    }
    report << "],";
    report << "\"operator_summary\":" << operator_summary << ",";
    report << "\"tool_availability\":" << tool_availability_json(tools) << ",";
    report << "\"known_gaps\":" << known_gaps << ",";
    report << "\"planned_deep_checks\":" << planned_deep_checks << ",";
    report << "\"artifacts\":" << artifacts_json();
    report << "}\n";

    if (!write_text(args.report_root / "quality-report.json", report.str())) {
        std::cerr << "Unable to write quality-report.json\n";
        return 1;
    }

    if (!write_text(args.report_root / "operator-summary.md",
                    operator_summary_markdown(overall_score,
                                              overall_grade,
                                              overall_status,
                                              overall_would_fail,
                                              lanes,
                                              source_analysis,
                                              dynamic_junit,
                                              fuzz_report,
                                              fuzz_coverage,
                                              tools))) {
        std::cerr << "Unable to write operator-summary.md\n";
        return 1;
    }

    if (!write_text(raw_dir / "adversarial-evidence.json",
                    adversarial_evidence_json(adversarial, fuzz_report, fuzz_coverage))) {
        std::cerr << "Unable to write adversarial-evidence.json\n";
        return 1;
    }

    if (!write_text(args.report_root / "index.html",
                    html_for_report(format_double(overall_score),
                                    overall_grade,
                                    overall_status,
                                    overall_summary,
                                    overall_would_fail,
                                    lanes,
                                    source_analysis,
                                    dynamic_junit,
                                    fuzz_report,
                                    fuzz_coverage,
                                    tools,
                                    args.history_label,
                                    known_gaps,
                                    planned_deep_checks))) {
        std::cerr << "Unable to write index.html\n";
        return 1;
    }

    if (!write_png_summary(args.report_root / "score-summary.png", lanes, overall_score)) {
        std::cerr << "Unable to write score-summary.png\n";
        return 1;
    }

    return 0;
}
