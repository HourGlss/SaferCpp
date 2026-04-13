#pragma once

#include "saferc/ingest.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace saferc::test_support {

struct ReplayCase {
    std::string file_name;
    bool accepted{false};
    std::string category;
    std::vector<std::string> warning_substrings;
    std::string note;
};

inline std::string trim(std::string value) {
    const auto is_space = [](const unsigned char ch) { return std::isspace(ch) != 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](const unsigned char ch) {
        return !is_space(ch);
    }));
    value.erase(std::find_if(value.rbegin(), value.rend(), [&](const unsigned char ch) {
        return !is_space(ch);
    }).base(), value.end());
    return value;
}

inline std::vector<std::string> split(std::string_view input, const char delimiter) {
    std::vector<std::string> parts;
    std::string current;
    for (const char ch : input) {
        if (ch == delimiter) {
            parts.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(ch);
    }
    parts.push_back(current);
    return parts;
}

inline int require(const bool condition, const std::string& label) {
    if (!condition) {
        std::cerr << "FAILED: " << label << '\n';
        return 1;
    }
    return 0;
}

inline bool warning_contains(const MessageResult& result, std::string_view expected_substring) {
    return std::any_of(result.warnings.begin(), result.warnings.end(), [&](const std::string& warning) {
        return warning.find(expected_substring) != std::string::npos;
    });
}

inline std::string read_binary_file(const std::filesystem::path& path, std::string& error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "Unable to open file: " + path.string();
        return {};
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

inline bool write_text_file(const std::filesystem::path& path,
                            const std::string& content,
                            std::string& error) {
    std::error_code fs_error;
    std::filesystem::create_directories(path.parent_path(), fs_error);
    if (fs_error) {
        error = fs_error.message();
        return false;
    }

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        error = "Unable to open file for write: " + path.string();
        return false;
    }

    output << content;
    return static_cast<bool>(output);
}

inline std::filesystem::path replay_manifest_path() {
    return std::filesystem::path(SAFERC_SOURCE_DIR) / "fuzz/corpus/replay_manifest.txt";
}

inline std::filesystem::path replay_corpus_root() {
    return std::filesystem::path(SAFERC_SOURCE_DIR) / "fuzz/corpus";
}

inline std::vector<ReplayCase> load_replay_cases(const std::filesystem::path& manifest_path,
                                                 std::string& error) {
    std::vector<ReplayCase> replay_cases;
    std::ifstream input(manifest_path);
    if (!input) {
        error = "Unable to open replay manifest: " + manifest_path.string();
        return replay_cases;
    }

    int line_number = 0;
    for (std::string line; std::getline(input, line);) {
        ++line_number;
        const std::string stripped = trim(line);
        if (stripped.empty() || stripped.starts_with('#')) {
            continue;
        }

        const std::vector<std::string> fields = split(stripped, '|');
        if (fields.size() < 3) {
            error = "Replay manifest line " + std::to_string(line_number) + " is malformed.";
            replay_cases.clear();
            return replay_cases;
        }

        ReplayCase replay_case;
        replay_case.file_name = trim(fields[0]);

        const std::string acceptance = trim(fields[1]);
        if (acceptance == "accepted") {
            replay_case.accepted = true;
        } else if (acceptance == "rejected") {
            replay_case.accepted = false;
        } else {
            error = "Replay manifest line " + std::to_string(line_number) +
                    " must use accepted or rejected.";
            replay_cases.clear();
            return replay_cases;
        }

        replay_case.category = trim(fields[2]);
        if (fields.size() > 3) {
            for (const auto& warning : split(fields[3], ';')) {
                const std::string trimmed_warning = trim(warning);
                if (!trimmed_warning.empty()) {
                    replay_case.warning_substrings.push_back(trimmed_warning);
                }
            }
        }
        if (fields.size() > 4) {
            replay_case.note = trim(fields[4]);
        }
        replay_cases.push_back(replay_case);
    }

    return replay_cases;
}

inline const ReplayCase* find_replay_case(const std::vector<ReplayCase>& replay_cases,
                                          std::string_view file_name) {
    const auto found = std::find_if(replay_cases.begin(), replay_cases.end(), [&](const ReplayCase& replay_case) {
        return replay_case.file_name == file_name;
    });
    return found == replay_cases.end() ? nullptr : &(*found);
}

inline int expect_replay_case(const ReplayCase& replay_case,
                              const MessageResult& result,
                              const std::string& label_prefix) {
    int failures = 0;
    failures += require(result.accepted == replay_case.accepted,
                        label_prefix + " accepted should match replay expectation");
    failures += require(result.category == replay_case.category,
                        label_prefix + " category should match replay expectation");
    for (const auto& warning : replay_case.warning_substrings) {
        failures += require(warning_contains(result, warning),
                            label_prefix + " should retain warning substring: " + warning);
    }
    return failures;
}

}  // namespace saferc::test_support
