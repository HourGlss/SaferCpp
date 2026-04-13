#include "saferc/ingest.hpp"

#include "test_support.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct FuzzExecutionSummary {
    std::size_t rejected_case_count{0};
    std::size_t warning_case_count{0};
    std::set<std::string> observed_categories;
};

std::filesystem::path corpus_path_from_args(int argc, char** argv) {
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--corpus") {
            return argv[index + 1];
        }
    }
    return std::filesystem::path(SAFERC_SOURCE_DIR) / "fuzz/corpus";
}

std::optional<std::filesystem::path> report_path_from_args(int argc, char** argv) {
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--report") {
            return std::filesystem::path(argv[index + 1]);
        }
    }
    return std::nullopt;
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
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
                escaped << static_cast<char>(ch);
                break;
        }
    }
    return escaped.str();
}

void record_result(const saferc::MessageResult& result, FuzzExecutionSummary& summary) {
    summary.observed_categories.insert(result.category);
    summary.rejected_case_count += result.accepted ? 0U : 1U;
    summary.warning_case_count += result.warnings.empty() ? 0U : 1U;
}

bool replay_case_passed(const saferc::test_support::ReplayCase& replay_case,
                        const saferc::MessageResult& result) {
    if (result.accepted != replay_case.accepted || result.category != replay_case.category) {
        return false;
    }
    for (const auto& warning : replay_case.warning_substrings) {
        if (!saferc::test_support::warning_contains(result, warning)) {
            return false;
        }
    }
    return true;
}

bool write_report(const std::filesystem::path& path,
                  const std::vector<std::string>& corpus_files,
                  const std::vector<saferc::test_support::ReplayCase>& replay_cases,
                  const std::size_t replay_case_pass_count,
                  const std::size_t generated_case_count,
                  const std::size_t executed_case_count,
                  const FuzzExecutionSummary& summary) {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    std::ofstream output(path);
    if (!output) {
        return false;
    }

    output << "{\n"
           << "  \"targets\": [\n"
           << "    {\n"
           << "      \"name\": \"saferc.adversarial\",\n"
           << "      \"ingress\": \"saferc::ingest_message\",\n"
           << "      \"corpus_file_count\": " << corpus_files.size() << ",\n"
           << "      \"replay_case_count\": " << replay_cases.size() << ",\n"
           << "      \"replay_case_pass_count\": " << replay_case_pass_count << ",\n"
           << "      \"generated_case_count\": " << generated_case_count << ",\n"
           << "      \"executed_case_count\": " << executed_case_count << ",\n"
           << "      \"rejected_case_count\": " << summary.rejected_case_count << ",\n"
           << "      \"warning_case_count\": " << summary.warning_case_count << ",\n"
           << "      \"interesting_case_count\": "
           << (summary.rejected_case_count + summary.warning_case_count) << ",\n"
           << "      \"observed_categories\": [";
    std::size_t observed_index = 0;
    for (const auto& category : summary.observed_categories) {
        if (observed_index != 0) {
            output << ", ";
        }
        output << "\"" << json_escape(category) << "\"";
        ++observed_index;
    }
    output << "],\n"
           << "      \"corpus_files\": [";
    for (std::size_t index = 0; index < corpus_files.size(); ++index) {
        if (index != 0) {
            output << ", ";
        }
        output << "\"" << json_escape(corpus_files[index]) << "\"";
    }
    output << "],\n"
           << "      \"replay_cases\": [";
    for (std::size_t index = 0; index < replay_cases.size(); ++index) {
        if (index != 0) {
            output << ", ";
        }
        output << "{"
               << "\"file\": \"" << json_escape(replay_cases[index].file_name) << "\", "
               << "\"accepted\": " << (replay_cases[index].accepted ? "true" : "false") << ", "
               << "\"category\": \"" << json_escape(replay_cases[index].category) << "\"";
        if (!replay_cases[index].warning_substrings.empty()) {
            output << ", \"warning_substrings\": [";
            for (std::size_t warning_index = 0; warning_index < replay_cases[index].warning_substrings.size();
                 ++warning_index) {
                if (warning_index != 0) {
                    output << ", ";
                }
                output << "\"" << json_escape(replay_cases[index].warning_substrings[warning_index]) << "\"";
            }
            output << "]";
        }
        output << "}";
    }
    output << "]\n"
           << "    }\n"
           << "  ]\n"
           << "}\n";
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const std::filesystem::path corpus_dir = corpus_path_from_args(argc, argv);
    const std::optional<std::filesystem::path> report_path = report_path_from_args(argc, argv);

    std::string replay_error;
    const auto replay_cases =
        saferc::test_support::load_replay_cases(corpus_dir / "replay_manifest.txt", replay_error);
    if (!replay_error.empty()) {
        std::cerr << replay_error << '\n';
        return 1;
    }

    std::size_t executed = 0;
    std::size_t replay_case_pass_count = 0;
    std::vector<std::string> corpus_files;
    FuzzExecutionSummary summary;

    for (const auto& entry : std::filesystem::directory_iterator(corpus_dir)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        if (entry.path().filename() == "replay_manifest.txt") {
            continue;
        }

        const auto file_name = entry.path().filename().generic_string();
        corpus_files.push_back(file_name);
        const auto payload = read_file(entry.path());
        const auto result = saferc::ingest_message(payload, 256);
        record_result(result, summary);

        if (const auto* replay_case = saferc::test_support::find_replay_case(replay_cases, file_name);
            replay_case != nullptr && replay_case_passed(*replay_case, result)) {
            ++replay_case_pass_count;
        }
        ++executed;
    }

    const auto generated_inputs = saferc::generated_adversarial_inputs(256);
    for (const auto& generated : generated_inputs) {
        const auto result = saferc::ingest_message(generated, 256);
        record_result(result, summary);
        ++executed;
    }

    if (executed == 0) {
        std::cerr << "No adversarial inputs executed.\n";
        return 1;
    }

    std::sort(corpus_files.begin(), corpus_files.end());

    if (replay_case_pass_count != replay_cases.size()) {
        std::cerr << "Replay corpus expectations no longer match the checked-in corpus.\n";
        return 1;
    }

    if (report_path &&
        !write_report(*report_path,
                      corpus_files,
                      replay_cases,
                      replay_case_pass_count,
                      generated_inputs.size(),
                      executed,
                      summary)) {
        std::cerr << "Failed to write adversarial metadata report.\n";
        return 1;
    }

    std::cout << "Executed " << executed << " adversarial cases across " << corpus_files.size()
              << " corpus files and " << generated_inputs.size() << " generated inputs.\n";
    return 0;
}
