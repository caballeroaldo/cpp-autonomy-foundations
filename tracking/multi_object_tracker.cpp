#include "multi_object_tracker.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "association.hpp"
#include "hungarian.hpp"
#include "tracker.hpp"

namespace {
    void recordFrame(std::vector<FrameRecord>& records, const Track& track,
                     int frame, FrameState state, double predictionError = 0.0) {
        records.push_back({frame, track.id, track.predictedPosition, track.position,
                           track.velocity, predictionError, state, track.status});
    }
}

MultiObjectTracker::MultiObjectTracker(TrackerConfig config) : config_(config) {
    if (config_.minConsecutiveHits < 1 || config_.tentativeMaxMissedFrames < 0 ||
        config_.maxMissedFrames < 0 || !std::isfinite(config_.maxAssociationDistanceSquared) ||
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

        std::vector<bool> trackUsed(activeTracks_.size(), false);
        std::vector<bool> detectionUsed(detections.size(), false);
        struct IndexedMatch {
            std::size_t trackIndex;
            std::size_t detectionIndex;
        };
        std::vector<IndexedMatch> associations;
        // Freeze association decisions before updating any status. A track that
        // confirms in the tentative pass must not receive a second update.
        const auto associateStatus = [&](TrackStatus status) {
            std::vector<Point> stagePredictions, stageDetections;
            std::vector<std::size_t> trackIndices, detectionIndices;
            for (std::size_t i = 0; i < activeTracks_.size(); ++i) {
                if (activeTracks_[i].track.status != status) continue;
                trackIndices.push_back(i);
                stagePredictions.push_back(predictions[i]);
            }
            for (std::size_t i = 0; i < detections.size(); ++i) {
                if (detectionUsed[i]) continue;
                detectionIndices.push_back(i);
                stageDetections.push_back(detections[i]);
            }
            if (stagePredictions.empty() || stageDetections.empty()) return;
            const auto start = std::chrono::steady_clock::now();
            std::vector<Association> stageMatches;
            if (config_.associationMethod == AssociationMethod::Greedy) {
                stageMatches = greedyAssignment(stagePredictions, stageDetections,
                                                 config_.maxAssociationDistanceSquared);
            } else {
                stageMatches = gatedHungarianAssignment(stagePredictions, stageDetections,
                                                        config_.maxAssociationDistanceSquared);
            }
            const auto end = std::chrono::steady_clock::now();
            result.associationRuntimeMs += std::chrono::duration<double, std::milli>(end - start).count();
            result.associationExecuted = true;
            for (const auto& match : stageMatches) {
                const auto trackIndex = trackIndices[match.trackIndex];
                const auto detectionIndex = detectionIndices[match.detectionIndex];
                associations.push_back({trackIndex, detectionIndex});
                trackUsed[trackIndex] = true;
                detectionUsed[detectionIndex] = true;
            }
        };
        associateStatus(TrackStatus::Confirmed);
        associateStatus(TrackStatus::Tentative);
        for (const auto& association : associations) {
            auto& active = activeTracks_[association.trackIndex];
            const auto& detection = detections[association.detectionIndex];
            const auto predicted = active.track.predictedPosition;
            const double error = std::sqrt(squaredDistance(predicted, detection));
            active.filter.update(detection);
            recordTrackObservation(active.track, active.filter.position(), active.filter.velocity(),
                                   predicted, error, frameNumber);
            if (active.track.status == TrackStatus::Tentative &&
                ++active.consecutiveHits >= config_.minConsecutiveHits) {
                active.track.status = TrackStatus::Confirmed;
                active.track.confirmedAtFrame = frameNumber;
                ++metrics_.tracksConfirmed;
            }
            metrics_.totalPredictionError += error;
            metrics_.maxPredictionError = std::max(metrics_.maxPredictionError, error);
            ++metrics_.predictionSamples;
            ++metrics_.successfulAssociations;
            recordFrame(result.records, active.track, frameNumber, FrameState::Matched, error);
            result.matches.push_back({active.track.id, static_cast<std::size_t>(association.detectionIndex)});
        }
        for (std::size_t i = 0; i < activeTracks_.size(); ++i) {
            if (trackUsed[i]) continue;
            auto& active = activeTracks_[i];
            active.track.position = active.filter.position();
            active.track.velocity = active.filter.velocity();
            ++active.track.missedFrames;
            active.consecutiveHits = 0;
            ++metrics_.missedAssociations;
            // A predicted state is diagnostic output, never an observation.
            recordFrame(result.records, active.track, frameNumber, FrameState::Predicted);
        }
        for (std::size_t i = 0; i < detections.size(); ++i) {
            if (detectionUsed[i]) continue;
            TrackState active;
            active.track = createTrack(nextTrackId_++, detections[i], frameNumber);
            active.filter.initialize(detections[i]);
            active.consecutiveHits = 1;
            if (config_.minConsecutiveHits == 1) {
                active.track.status = TrackStatus::Confirmed;
                active.track.confirmedAtFrame = frameNumber;
                ++metrics_.tracksConfirmed;
            }
            recordFrame(result.records, active.track, frameNumber, FrameState::Created);
            activeTracks_.push_back(active);
            ++metrics_.tracksCreated;
        }
        for (int i = static_cast<int>(activeTracks_.size()) - 1; i >= 0; --i) {
            const int missLimit = activeTracks_[i].track.status == TrackStatus::Tentative
                ? config_.tentativeMaxMissedFrames : config_.maxMissedFrames;
            if (activeTracks_[i].track.missedFrames > missLimit) {
                if (activeTracks_[i].track.status == TrackStatus::Tentative) {
                    ++metrics_.tentativeTracksDeleted;
                }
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

std::vector<Track> MultiObjectTracker::confirmedTracks() const {
    requireUsable();
    std::vector<Track> tracks;
    const auto append = [&](const Track& track) {
        if (track.status != TrackStatus::Confirmed) return;
        if (!track.confirmedAtFrame) throw std::logic_error("Confirmed track has no confirmation frame");
        Track published = track;
        published.history.erase(std::remove_if(published.history.begin(), published.history.end(),
            [&](const Observation& observation) { return observation.frameNumber < *track.confirmedAtFrame; }),
            published.history.end());
        tracks.push_back(std::move(published));
    };
    for (const auto& track : completedTracks_) append(track);
    for (const auto& active : activeTracks_) append(active.track);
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
