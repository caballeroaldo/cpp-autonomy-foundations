#include "text_directory_detection_source.hpp"

#include <algorithm>
#include <filesystem>
#include <limits>
#include <regex>
#include <stdexcept>
#include <utility>

#include "frame_loader.hpp"

namespace fs = std::filesystem;

TextDirectoryDetectionSource::TextDirectoryDetectionSource(const std::string& folderPath) {
    const auto directory = fs::absolute(folderPath);
    if (!fs::is_directory(directory)) {
        throw std::runtime_error("Frames folder not found: " + folderPath);
    }
    const std::regex pattern("frame_([0-9]+)\\.txt");
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (!entry.is_regular_file()) continue;
        const auto name = entry.path().filename().string();
        std::smatch match;
        if (std::regex_match(name, match, pattern)) {
            long long number;
            try {
                number = std::stoll(match[1].str());
            } catch (const std::out_of_range&) {
                throw std::runtime_error("Frame number is too large: " + name);
            }
            if (number > std::numeric_limits<int>::max()) {
                throw std::runtime_error("Frame number is too large: " + name);
            }
            files_.push_back({static_cast<int>(number), entry.path().string()});
        } else if (name.rfind("frame_", 0) == 0 && entry.path().extension() == ".txt") {
            throw std::runtime_error("Invalid frame filename: " + name);
        }
    }
    std::sort(files_.begin(), files_.end(), [](const auto& first, const auto& second) {
        return first.number < second.number;
    });
    if (files_.empty()) throw std::runtime_error("No frame files found in " + folderPath);
    for (std::size_t i = 1; i < files_.size(); ++i) {
        if (static_cast<long long>(files_[i].number) - files_[i - 1].number != 1) {
            throw std::runtime_error("Duplicate or missing numbered frame before " + files_[i].path +
                                     "; represent missed detections with an empty frame file");
        }
    }
}

std::optional<DetectionFrame> TextDirectoryDetectionSource::next() {
    if (failed_) throw std::logic_error("Detection source failed; reconstruct before reuse");
    if (nextIndex_ == files_.size()) return std::nullopt;
    try {
        const auto& file = files_[nextIndex_];
        DetectionFrame frame{file.number, loadFrame(file.path)};
        std::optional<DetectionFrame> result{std::move(frame)};
        ++nextIndex_;
        return result;
    } catch (...) {
        failed_ = true;
        throw;
    }
}
