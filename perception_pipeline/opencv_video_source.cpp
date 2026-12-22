#include "opencv_video_source.hpp"

#include <cmath>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <utility>

#include "video_timestamp.hpp"

OpenCvVideoSource::OpenCvVideoSource(const std::string& filename, int apiPreference) {
    if (filename.empty()) throw std::invalid_argument("Video filename must not be empty");
    if (apiPreference == cv::CAP_IMAGES) {
        throw std::invalid_argument("Image-sequence capture is not supported by OpenCvVideoSource");
    }
    path_ = std::filesystem::absolute(filename).string();
    if (!std::filesystem::is_regular_file(path_)) {
        throw std::runtime_error("Video input is not a local regular file: " + path_);
    }
    if (std::filesystem::file_size(path_) == 0) {
        throw std::runtime_error("Video file is empty: " + path_);
    }
    try {
        if (!capture_.open(path_, apiPreference)) {
            throw std::runtime_error("Could not open video file: " + path_);
        }
        // CAP_IMAGES may expand a single numbered image into adjacent files.
        // The source must remain a reader of the requested video file only.
        if (capture_.get(cv::CAP_PROP_BACKEND) == cv::CAP_IMAGES) {
            throw std::runtime_error("Image-sequence backend is not supported: " + path_);
        }
        metadata_.backendName = capture_.getBackendName();
        metadata_.framesPerSecond = positiveProperty(cv::CAP_PROP_FPS);
        metadata_.reportedFrameCount = positiveProperty(cv::CAP_PROP_FRAME_COUNT);
    } catch (const cv::Exception& error) {
        throw std::runtime_error("Could not open video file " + path_ + ": " + error.what());
    }
}

std::optional<double> OpenCvVideoSource::positiveProperty(int property) const {
    try {
        const double value = capture_.get(property);
        if (std::isfinite(value) && value > 0.0) return value;
    } catch (const cv::Exception&) {
        // Metadata failure must not turn a valid image into a read failure.
    }
    return std::nullopt;
}

void OpenCvVideoSource::markFailed() noexcept {
    state_ = VideoSourceState::Failed;
    try { capture_.release(); }
    catch (...) { /* Preserve the original read/validation diagnostic. */ }
}

std::optional<VideoFrame> OpenCvVideoSource::next() {
    if (state_ == VideoSourceState::Failed) {
        throw std::logic_error("Video source failed; reconstruct before reuse");
    }
    if (state_ == VideoSourceState::DecoderStopped) return std::nullopt;
    try {
        cv::Mat decoded;
        if (!capture_.read(decoded)) {
            if (nextFrameNumber_ == 0) throw std::runtime_error("Video yielded no decodable frames: " + path_);
            capture_.release();
            state_ = VideoSourceState::DecoderStopped;
            return std::nullopt;
        }
        if (decoded.empty() || decoded.dims != 2 || decoded.type() != CV_8UC3) {
            throw std::runtime_error("Expected a nonempty BGR8 video frame in " + path_);
        }
        if (nextFrameNumber_ > static_cast<std::uint64_t>(std::numeric_limits<int>::max())) {
            throw std::overflow_error("Video frame number exceeds supported range: " + path_);
        }
        std::optional<double> timestamp;
        try {
            timestamp = video_input_detail::acceptVideoTimestamp(capture_.get(cv::CAP_PROP_POS_MSEC),
                                                                  lastTimestampSeconds_);
        } catch (const cv::Exception&) {
            // Timestamp properties are optional and backend-dependent.
        }
        VideoFrame frame{static_cast<int>(nextFrameNumber_), decoded.clone(), timestamp};
        std::optional<VideoFrame> result{std::move(frame)};
        ++nextFrameNumber_;
        return result;
    } catch (const cv::Exception& error) {
        markFailed();
        throw std::runtime_error("Could not decode video frame " + std::to_string(nextFrameNumber_) +
                                 " from " + path_ + ": " + error.what());
    } catch (...) {
        markFailed();
        throw;
    }
}
