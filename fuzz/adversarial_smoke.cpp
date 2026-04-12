#include "saferc/ingest.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace {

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

bool write_report(const std::filesystem::path& path,
                  const std::vector<std::string>& corpus_files,
                  const std::size_t generated_case_count,
                  const std::size_t executed_case_count) {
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
           << "      \"generated_case_count\": " << generated_case_count << ",\n"
           << "      \"executed_case_count\": " << executed_case_count << ",\n"
           << "      \"corpus_files\": [";
    for (std::size_t index = 0; index < corpus_files.size(); ++index) {
        if (index != 0) {
            output << ", ";
        }
        output << "\"" << json_escape(corpus_files[index]) << "\"";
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
    std::size_t executed = 0;
    std::vector<std::string> corpus_files;

    for (const auto& entry : std::filesystem::directory_iterator(corpus_dir)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        corpus_files.push_back(entry.path().filename().generic_string());
        const auto payload = read_file(entry.path());
        (void)saferc::ingest_message(payload, 256);
        ++executed;
    }

    const auto generated_inputs = saferc::generated_adversarial_inputs(256);
    for (const auto& generated : generated_inputs) {
        (void)saferc::ingest_message(generated, 256);
        ++executed;
    }

    if (executed == 0) {
        std::cerr << "No adversarial inputs executed.\n";
        return 1;
    }

    std::sort(corpus_files.begin(), corpus_files.end());

    if (report_path && !write_report(*report_path, corpus_files, generated_inputs.size(), executed)) {
        std::cerr << "Failed to write adversarial metadata report.\n";
        return 1;
    }

    std::cout << "Executed " << executed << " adversarial cases.\n";
    return 0;
}
