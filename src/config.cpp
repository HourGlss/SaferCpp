#include "saferc/config.hpp"

#include <fstream>
#include <regex>
#include <sstream>

namespace saferc {
namespace {

std::string read_text_file(const std::filesystem::path& path, std::string& error) {
    std::ifstream input(path);
    if (!input) {
        error = "Unable to open config file: " + path.string();
        return {};
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

std::optional<std::string> match_string(const std::string& text, const std::string& key) {
    const std::regex pattern("\"" + key + "\"\\s*:\\s*\"([^\"]*)\"");
    std::smatch match;
    if (std::regex_search(text, match, pattern) && match.size() > 1) {
        return match[1].str();
    }
    return std::nullopt;
}

std::optional<int> match_int(const std::string& text, const std::string& key) {
    const std::regex pattern("\"" + key + "\"\\s*:\\s*(-?\\d+)");
    std::smatch match;
    if (std::regex_search(text, match, pattern) && match.size() > 1) {
        return std::stoi(match[1].str());
    }
    return std::nullopt;
}

std::optional<bool> match_bool(const std::string& text, const std::string& key) {
    const std::regex pattern("\"" + key + "\"\\s*:\\s*(true|false)");
    std::smatch match;
    if (std::regex_search(text, match, pattern) && match.size() > 1) {
        return match[1].str() == "true";
    }
    return std::nullopt;
}

}  // namespace

std::optional<AppConfig> load_config_file(const std::filesystem::path& path, std::string& error) {
    const std::string text = read_text_file(path, error);
    if (!error.empty()) {
        return std::nullopt;
    }

    AppConfig config;
    if (const auto service_name = match_string(text, "service_name")) {
        config.service_name = *service_name;
    }
    if (const auto iterations = match_int(text, "iterations")) {
        config.iterations = *iterations;
    }
    if (const auto max_bytes = match_int(text, "max_message_bytes")) {
        if (*max_bytes <= 0) {
            error = "Config validation failed: max_message_bytes must be positive";
            return std::nullopt;
        }
        config.max_message_bytes = static_cast<std::size_t>(*max_bytes);
    }
    if (const auto emit_metrics = match_bool(text, "emit_metrics")) {
        config.emit_metrics = *emit_metrics;
    }

    if (config.service_name.empty()) {
        error = "Config validation failed: service_name must not be empty";
        return std::nullopt;
    }

    if (config.iterations <= 0) {
        error = "Config validation failed: iterations must be positive";
        return std::nullopt;
    }

    if (config.max_message_bytes == 0) {
        error = "Config validation failed: max_message_bytes must be positive";
        return std::nullopt;
    }

    return config;
}

}  // namespace saferc
