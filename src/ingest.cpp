#include "saferc/ingest.hpp"

#include <algorithm>
#include <cctype>

namespace saferc {
namespace {

bool has_binary_content(std::string_view input) {
    return std::any_of(input.begin(), input.end(), [](unsigned char ch) {
        return ch == 0 || (!std::isprint(ch) && ch != '\n' && ch != '\r' && ch != '\t');
    });
}

std::size_t count_tokens(std::string_view input) {
    std::size_t count = 0;
    bool in_token = false;
    for (const unsigned char ch : input) {
        const bool is_token = std::isalnum(ch) != 0;
        if (is_token && !in_token) {
            ++count;
        }
        in_token = is_token;
    }
    return count;
}

}  // namespace

MessageResult ingest_message(std::string_view input, const std::size_t max_bytes) {
    MessageResult result;

    if (input.empty()) {
        result.warnings.emplace_back("empty message");
        return result;
    }

    if (input.size() > max_bytes) {
        result.category = "oversized";
        result.warnings.emplace_back("message exceeds configured maximum");
        return result;
    }

    if (has_binary_content(input)) {
        result.category = "binary";
        result.warnings.emplace_back("binary or control bytes detected");
        return result;
    }

    result.accepted = true;
    result.accepted_bytes = input.size();
    result.token_count = count_tokens(input);
    result.category = input.find('{') != std::string_view::npos ? "structured" : "plain-text";

    const auto delimiter_count = static_cast<double>(
        std::count_if(input.begin(), input.end(), [](const char ch) { return ch == ',' || ch == ':'; })
    );
    const auto delimiter_ratio = delimiter_count / static_cast<double>(input.size());
    if (delimiter_ratio > 0.20) {
        result.warnings.emplace_back("high delimiter density");
    }

    return result;
}

std::string canonical_smoke_payload() {
    return R"({"type":"telemetry","id":"demo-001","value":42,"tags":"alpha,beta"})";
}

std::vector<std::string> generated_adversarial_inputs(const std::size_t max_bytes) {
    std::vector<std::string> cases;
    cases.emplace_back("");
    cases.emplace_back("{}");
    cases.emplace_back(std::string(max_bytes > 1 ? max_bytes - 1 : max_bytes, 'C'));
    cases.emplace_back(std::string(max_bytes, 'A'));
    cases.emplace_back(std::string(max_bytes + 8, 'B'));
    cases.emplace_back(std::string("cmd=alpha\x00omega", 15));
    cases.emplace_back("type=telemetry,id=burst-001,value=7");
    cases.emplace_back(",,,,::::,,,,::::");
    cases.emplace_back("cmd=../../../../tmp/report");
    cases.emplace_back(R"({"type":"telemetry","payload":[1,2,3,4,5]})");
    return cases;
}

}  // namespace saferc
