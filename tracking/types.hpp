#ifndef TYPES_HPP
#define TYPES_HPP
#include <optional>
#include <vector>


struct Point {
    double x;
    double y;
};

struct Observation {
    int frameNumber;
    Point position;
    Point predictedPosition;
    double predictionError = 0.0;
    
};

enum class TrackStatus { Tentative, Confirmed };

struct Track {
    int id;
    Point position;
    Point predictedPosition;
    Point velocity;
    int missedFrames;
    std::vector<Observation> history;
    TrackStatus status = TrackStatus::Tentative;
    std::optional<int> confirmedAtFrame;
};

#endif
