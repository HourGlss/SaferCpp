#include "saferc/ingest.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

std::filesystem::path corpus_path_from_args(int argc, char** argv) {
    for (int index = 1; index < argc - 1; ++index) {
        if (std::string(argv[index]) == "--corpus") {
            return argv[index + 1];
        }
    }
    return std::filesystem::path(SAFERC_SOURCE_DIR) / "fuzz/corpus";
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

}  // namespace

int main(int argc, char** argv) {
    const std::filesystem::path corpus_dir = corpus_path_from_args(argc, argv);
    std::size_t executed = 0;

    for (const auto& entry : std::filesystem::directory_iterator(corpus_dir)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        const auto payload = read_file(entry.path());
        (void)saferc::ingest_message(payload, 256);
        ++executed;
    }

    for (const auto& generated : saferc::generated_adversarial_inputs(256)) {
        (void)saferc::ingest_message(generated, 256);
        ++executed;
    }

    if (executed == 0) {
        std::cerr << "No adversarial inputs executed.\n";
        return 1;
    }

    std::cout << "Executed " << executed << " adversarial cases.\n";
    return 0;
}

