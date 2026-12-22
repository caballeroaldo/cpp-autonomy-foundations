#ifndef MULTI_OBJECT_TRACKER_HPP
#define MULTI_OBJECT_TRACKER_HPP

#include <cstddef>
#include <optional>
#include <vector>

#include "config.hpp"
#include "frame_result.hpp"
#include "metrics.hpp"
#include "track_state.hpp"
#include "types.hpp"

class MultiObjectTracker {
public:
    explicit MultiObjectTracker(TrackerConfig config = {});

    // Each frame advances one time unit. Frame numbers must be nonnegative and
    // consecutive after the first call; an empty detection vector is a valid tick.
    // Invalid inputs leave state unchanged. Processing exceptions invalidate the
    // sequence: reset or reconstruct before processing or querying state again.
    TrackingFrameResult processFrame(int frameNumber, const std::vector<Point>& detections);

    const TrackerMetrics& metrics() const;
    // Includes tentative candidates; snapshots/history queries retain both statuses.
    std::size_t activeTrackCount() const;
    std::vector<Track> activeTrackSnapshot() const;
    // Completed histories in deletion order, followed by current active histories.
    std::vector<Track> allTracks() const;

    // Completed then active confirmed tracks, with only observations at/after
    // their confirmation frame. Diagnostic histories remain intact in allTracks().
    std::vector<Track> confirmedTracks() const;

    // Retains configuration; clears tracks, histories, IDs, metrics, and frame order.
    void reset();

private:
    void requireUsable() const;

    TrackerConfig config_;
    std::vector<TrackState> activeTracks_;
    std::vector<Track> completedTracks_;
    TrackerMetrics metrics_;
    int nextTrackId_ = 0;
    std::optional<int> lastFrame_;
    bool failed_ = false;
};

#endif
