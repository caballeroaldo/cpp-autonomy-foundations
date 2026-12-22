#ifndef TEXT_DIRECTORY_DETECTION_SOURCE_HPP
#define TEXT_DIRECTORY_DETECTION_SOURCE_HPP

#include <cstddef>
#include <string>
#include <vector>

#include "detection_source.hpp"

class TextDirectoryDetectionSource : public DetectionSource {
public:
    // Snapshot and validate frame filenames up front, resolving paths at
    // construction. Contents are read lazily; ground truth is not an input.
    explicit TextDirectoryDetectionSource(const std::string& folderPath);

    // An empty directory is invalid. After the final frame, return persistent
    // EOF. A read failure invalidates this instance; reconstruct before reuse.
    std::optional<DetectionFrame> next() override;

private:
    struct FrameFile {
        int number;
        std::string path;
    };

    std::vector<FrameFile> files_;
    std::size_t nextIndex_ = 0;
    bool failed_ = false;
};

#endif
