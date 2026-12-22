#pragma once

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace artifact_io {
    // Each writer owns a unique directory beside its destination. Only closed,
    // successfully written files are renamed into place; failures clean up staging.
    class StagingDirectory {
    public:
        explicit StagingDirectory(const std::filesystem::path& parent) {
            static std::atomic<unsigned long> serial{0};
            std::filesystem::create_directories(parent);
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            for (int attempt = 0; attempt < 100; ++attempt) {
                auto candidate = parent / (".artifact-" + std::to_string(stamp) + "-" +
                                           std::to_string(serial++));
                if (std::filesystem::create_directory(candidate)) {
                    path_ = candidate;
                    return;
                }
            }
            throw std::runtime_error("Unable to create artifact staging directory");
        }
        ~StagingDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path_, error);
        }
        StagingDirectory(const StagingDirectory&) = delete;
        StagingDirectory& operator=(const StagingDirectory&) = delete;
        const std::filesystem::path& path() const { return path_; }
    private:
        std::filesystem::path path_;
    };

    template <typename Writer>
    void writeFile(const std::filesystem::path& destination, Writer writer) {
        try {
            const auto parent = destination.has_parent_path() ? destination.parent_path() : ".";
            StagingDirectory staging(parent);
            const auto temporary = staging.path() / "data";
            std::ofstream output(temporary);
            output.exceptions(std::ios::failbit | std::ios::badbit);
            writer(output);
            output.close();
            std::filesystem::rename(temporary, destination);
        } catch (const std::exception& error) {
            throw std::runtime_error("Could not publish " + destination.string() + ": " + error.what());
        }
    }
}
