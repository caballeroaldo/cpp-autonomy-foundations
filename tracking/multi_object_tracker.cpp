#include "multi_object_tracker.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

#include "association.hpp"
#include "hungarian.hpp"
#include "tracker.hpp"

namespace {
    void recordFrame(std::vector<FrameRecord>& records, const Track& track,
                     int frame, FrameState state, double predictionError = 0.0) {
        records.push_back({frame, track.id, track.predictedPosition, track.position,
                           track.velocity, predictionError, state});
    }
}

MultiObjectTracker::MultiObjectTracker(TrackerConfig config) : config_(config) {
    if (config_.maxMissedFrames < 0 || !std::isfinite(config_.maxAssociationDistanceSquared) ||
        config_.maxAssociationDistanceSquared < 0.0 ||
        (config_.associationMethod != AssociationMethod::Greedy &&
         config_.associationMethod != AssociationMethod::Hungarian)) {
        throw std::invalid_argument("Invalid tracker configuration");
    }
}

void MultiObjectTracker::requireUsable() const {
    if (failed_) throw std::logic_error("Tracking sequence failed; reset the tracker before reuse");
}

TrackingFrameResult MultiObjectTracker::processFrame(int frameNumber, const std::vector<Point>& detections) {
    requireUsable();
    if (frameNumber < 0 || (lastFrame_ && static_cast<long long>(frameNumber) - *lastFrame_ != 1)) {
        throw std::invalid_argument("Tracker frame numbers must be nonnegative and consecutive");
    }
    for (const auto& detection : detections) {
        if (!std::isfinite(detection.x) || !std::isfinite(detection.y)) {
            throw std::invalid_argument("Tracker detections must contain finite coordinates");
        }
    }

    try {
        TrackingFrameResult result;
        std::vector<Point> predictions;
        for (auto& active : activeTracks_) {
            active.filter.predict();
            active.track.predictedPosition = active.filter.position();
            predictions.push_back(active.track.predictedPosition);
        }

        std::vector<Association> associations;
        if (!predictions.empty() && !detections.empty()) {
            const auto start = std::chrono::steady_clock::now();
            if (config_.associationMethod == AssociationMethod::Greedy) {
                associations = greedyAssignment(predictions, detections, config_.maxAssociationDistanceSquared);
            } else {
                associations = hungarianAssignment(buildCostMatrix(predictions, detections));
            }
            const auto end = std::chrono::steady_clock::now();
            result.associationRuntimeMs = std::chrono::duration<double, std::milli>(end - start).count();
            result.associationExecuted = true;
        }
        std::vector<bool> trackUsed(activeTracks_.size(), false);
        std::vector<bool> detectionUsed(detections.size(), false);
        for (const auto& association : associations) {
            auto& active = activeTracks_[association.trackIndex];
            const auto& detection = detections[association.detectionIndex];
            const auto predicted = active.track.predictedPosition;
            const double error = std::sqrt(squaredDistance(predicted, detection));
            active.filter.update(detection);
            recordTrackObservation(active.track, active.filter.position(), active.filter.velocity(),
                                   predicted, error, frameNumber);
            metrics_.totalPredictionError += error;
            metrics_.maxPredictionError = std::max(metrics_.maxPredictionError, error);
            ++metrics_.predictionSamples;
            ++metrics_.successfulAssociations;
            recordFrame(result.records, active.track, frameNumber, FrameState::Matched, error);
            result.matches.push_back({active.track.id, static_cast<std::size_t>(association.detectionIndex)});
            trackUsed[association.trackIndex] = true;
            detectionUsed[association.detectionIndex] = true;
        }
        for (std::size_t i = 0; i < activeTracks_.size(); ++i) {
            if (trackUsed[i]) continue;
            auto& active = activeTracks_[i];
            active.track.position = active.filter.position();
            active.track.velocity = active.filter.velocity();
            ++active.track.missedFrames;
            ++metrics_.missedAssociations;
            // A predicted state is diagnostic output, never an observation.
            recordFrame(result.records, active.track, frameNumber, FrameState::Predicted);
        }
        for (std::size_t i = 0; i < detections.size(); ++i) {
            if (detectionUsed[i]) continue;
            TrackState active;
            active.track = createTrack(nextTrackId_++, detections[i], frameNumber);
            active.filter.initialize(detections[i]);
            recordFrame(result.records, active.track, frameNumber, FrameState::Created);
            activeTracks_.push_back(active);
            ++metrics_.tracksCreated;
        }
        for (int i = static_cast<int>(activeTracks_.size()) - 1; i >= 0; --i) {
            if (activeTracks_[i].track.missedFrames > config_.maxMissedFrames) {
                result.deletedTrackIds.push_back(activeTracks_[i].track.id);
                completedTracks_.push_back(activeTracks_[i].track);
                activeTracks_.erase(activeTracks_.begin() + i);
                ++metrics_.tracksDeleted;
            }
        }
        lastFrame_ = frameNumber;
        return result;
    } catch (...) {
        failed_ = true;
        throw;
    }
}

const TrackerMetrics& MultiObjectTracker::metrics() const {
    requireUsable();
    return metrics_;
}

std::size_t MultiObjectTracker::activeTrackCount() const {
    requireUsable();
    return activeTracks_.size();
}

std::vector<Track> MultiObjectTracker::activeTrackSnapshot() const {
    requireUsable();
    std::vector<Track> tracks;
    tracks.reserve(activeTracks_.size());
    for (const auto& active : activeTracks_) tracks.push_back(active.track);
    return tracks;
}

std::vector<Track> MultiObjectTracker::allTracks() const {
    requireUsable();
    std::vector<Track> tracks = completedTracks_;
    for (const auto& active : activeTracks_) tracks.push_back(active.track);
    return tracks;
}

void MultiObjectTracker::reset() {
    activeTracks_.clear();
    completedTracks_.clear();
    metrics_ = {};
    nextTrackId_ = 0;
    lastFrame_.reset();
    failed_ = false;
}
