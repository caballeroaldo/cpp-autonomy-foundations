#ifndef VIDEO_TIMESTAMP_HPP
#define VIDEO_TIMESTAMP_HPP

#include <cmath>
#include <optional>

namespace video_input_detail {
    // Keep only finite, nonnegative, strictly advancing backend samples. Missing
    // samples do not reset the last accepted time or trigger an FPS fallback.
    inline std::optional<double> acceptVideoTimestamp(
        double milliseconds, std::optional<double>& lastAcceptedSeconds) {
        if (!std::isfinite(milliseconds) || milliseconds < 0.0) return std::nullopt;
        const double seconds = milliseconds / 1000.0;
        if (lastAcceptedSeconds && seconds <= *lastAcceptedSeconds) return std::nullopt;
        lastAcceptedSeconds = seconds;
        return seconds;
    }
}

#endif
