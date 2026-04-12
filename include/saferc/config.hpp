#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

namespace saferc {

struct AppConfig {
    std::string service_name{"safercpp-smoke"};
    int iterations{25};
    std::size_t max_message_bytes{256};
    bool emit_metrics{true};
};

std::optional<AppConfig> load_config_file(const std::filesystem::path& path, std::string& error);

}  // namespace saferc

