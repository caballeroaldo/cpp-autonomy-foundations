#ifndef FRAME_RESULT_HPP
#define FRAME_RESULT_HPP

#include <cstddef>
#include <vector>

#include "types.hpp"

enum class FrameState { Created, Matched, Predicted };

struct FrameRecord{
    int frameNumber;

    int trackId;

    Point predictedPosition;
    Point position;
    Point velocity;

    // Zero is a placeholder unless state == Matched.
    double predictionError;
    FrameState state = FrameState::Matched;
    // Captured at this frame; never retrospectively promoted. Default supports
    // legacy manually constructed records, whose tracks were immediately active.
    TrackStatus trackStatus = TrackStatus::Confirmed;
};

// Stable track identity paired with the caller's detection index for diagnostics.
struct MatchedDetection {
    int trackId;
    std::size_t detectionIndex;
};

struct TrackingFrameResult {
    std::vector<FrameRecord> records;
    std::vector<MatchedDetection> matches;
    std::vector<int> deletedTrackIds;
    bool associationExecuted = false;
    double associationRuntimeMs = 0.0;
};

#endif
