#ifndef FRAME_EXPORT_HPP
#define FRAME_EXPORT_HPP

#include <string>
#include <vector>

#include "../tracking/types.hpp"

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
};

void exportFrameData(
    const std::vector<FrameRecord>& frameRecords,
    const std::string& filename
);

#endif