#ifndef OPENCV_VIDEO_SOURCE_HPP
#define OPENCV_VIDEO_SOURCE_HPP

#include <cstdint>
#include <optional>
#include <string>

#include <opencv2/videoio.hpp>

#include "video_frame_source.hpp"

enum class VideoSourceState { Reading, DecoderStopped, Failed };

struct VideoSourceMetadata {
    std::string backendName;
    // Backend hints only: zero, nonfinite, or unsupported values are unavailable.
    std::optional<double> framesPerSecond;
    std::optional<double> reportedFrameCount;
};

class OpenCvVideoSource : public VideoFrameSource {
public:
    // Local regular files only. Backend selection is optional; image-sequence
    // capture is excluded. Open/format support depends on the OpenCV build.
    explicit OpenCvVideoSource(const std::string& filename, int apiPreference = cv::CAP_ANY);
    ~OpenCvVideoSource() override = default;
    OpenCvVideoSource(const OpenCvVideoSource&) = delete;
    OpenCvVideoSource& operator=(const OpenCvVideoSource&) = delete;
    OpenCvVideoSource(OpenCvVideoSource&&) = delete;
    OpenCvVideoSource& operator=(OpenCvVideoSource&&) = delete;

    // A false capture read after successful frames produces persistent
    // DecoderStopped, not verified clean EOF. Zero decoded frames, explicit
    // decoder exceptions, or invalid images fail and require reconstruction.
    std::optional<VideoFrame> next() override;

    const VideoSourceMetadata& metadata() const noexcept { return metadata_; }
    std::uint64_t decodedFrameCount() const noexcept { return nextFrameNumber_; }
    VideoSourceState state() const noexcept { return state_; }

private:
    std::optional<double> positiveProperty(int property) const;
    void markFailed() noexcept;

    std::string path_;
    cv::VideoCapture capture_;
    VideoSourceMetadata metadata_;
    std::optional<double> lastTimestampSeconds_;
    std::uint64_t nextFrameNumber_ = 0;
    VideoSourceState state_ = VideoSourceState::Reading;
};

#endif
