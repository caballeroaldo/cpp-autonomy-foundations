#ifndef DETECTION_SOURCE_HPP
#define DETECTION_SOURCE_HPP

#include <optional>
#include <vector>

#include "../tracking/types.hpp"

// One owned frame of tracker-ready points in a consistent 2D coordinate system.
// Detection order is meaningful: tracker match indices refer to this vector.
struct DetectionFrame {
    int frameNumber;
    std::vector<Point> detections;
};

class DetectionSource {
public:
    virtual ~DetectionSource() = default;

    // Return an owned frame, including frames with zero detections. Frame numbers
    // must be nonnegative and consecutive after the first frame; coordinates must
    // be finite. Each frame advances the current tracker by one time unit.
    // Return nullopt only at end of sequence, and on every subsequent call.
    // Invalid/unreadable input throws a std::exception-derived error; never return
    // an empty frame, partial frame, or nullopt to conceal an error. Reconstruct
    // the source after a read failure. Implementations must validate before
    // publishing a frame; this interface does not perform validation itself.
    virtual std::optional<DetectionFrame> next() = 0;
};

#endif
