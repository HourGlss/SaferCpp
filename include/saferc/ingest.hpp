#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace saferc {

struct MessageResult {
    bool accepted{false};
    std::string category{"empty"};
    std::size_t accepted_bytes{0};
    std::size_t token_count{0};
    std::vector<std::string> warnings{};
};

MessageResult ingest_message(std::string_view input, std::size_t max_bytes);
std::string canonical_smoke_payload();
std::vector<std::string> generated_adversarial_inputs(std::size_t max_bytes);

}  // namespace saferc

