#ifndef VIDEO_FRAME_SOURCE_HPP
#define VIDEO_FRAME_SOURCE_HPP

#include <optional>

#include <opencv2/core/mat.hpp>

struct VideoFrame {
    // Successful reads are numbered consecutively from zero, independently of
    // backend position properties. This is not a tracker time-step conversion.
    int frameNumber;

    // Nonempty BGR8 (CV_8UC3), at the decoded resolution. Sources must return
    // storage independent of their reusable decode buffers. Mat copies share
    // pixels; use image.clone() for an independently mutable image copy.
    cv::Mat image;

    // Best-effort source time in seconds, not inferred from nominal FPS.
    // Unavailable/invalid/non-progressing metadata is represented by nullopt.
    std::optional<double> timestampSeconds;
};

class VideoFrameSource {
public:
    virtual ~VideoFrameSource() = default;

    // Return a complete frame whose pixels remain valid after subsequent reads
    // and source destruction. Producers validate frame numbers and image format
    // before returning; this interface does not perform validation itself.
    // nullopt means the source has terminated and persists on subsequent calls.
    // Concrete adapters document how termination is detected: it does not by
    // itself certify clean file EOF or file integrity. Read errors throw an
    // std::exception-derived error; reconstruct the source after failure.
    // No empty image/partial frame may conceal an error or become detections.
    virtual std::optional<VideoFrame> next() = 0;
};

#endif
