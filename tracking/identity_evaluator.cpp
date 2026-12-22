#include "identity_evaluator.hpp"
#include "hungarian.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

namespace {
    constexpr int UNASSIGNED_TRACK = -1;
    using Histories = std::map<int, std::vector<IdentityAssignment>>;
    using FramePositions = std::map<int, std::map<int, Point>>;

    void validatePosition(const Point& position, int frame) {
        if (frame < 0 || !std::isfinite(position.x) || !std::isfinite(position.y)) {
            throw std::invalid_argument("Evaluation requires nonnegative frames and finite positions");
        }
    }

    Histories orderedHistories(const std::vector<IdentityAssignment>& assignments) {
        Histories histories;
        std::set<std::pair<int, int>> objectFrames;
        std::set<std::pair<int, int>> trackFrames;
        for (const auto& assignment : assignments) {
            if (assignment.objectId < 0 || assignment.trackId < UNASSIGNED_TRACK ||
                assignment.frameNumber < 0 ||
                !objectFrames.insert({assignment.objectId, assignment.frameNumber}).second) {
                throw std::invalid_argument("Invalid or duplicate object/frame identity assignment");
            }
            if (assignment.trackId != UNASSIGNED_TRACK &&
                !trackFrames.insert({assignment.trackId, assignment.frameNumber}).second) {
                throw std::invalid_argument("A track cannot match multiple objects in one frame");
            }
            histories[assignment.objectId].push_back(assignment);
        }
        for (auto& [objectId, history] : histories) {
            std::sort(history.begin(), history.end(), [](const auto& first, const auto& second) {
                return first.frameNumber < second.frameNumber;
            });
        }
        return histories;
    }

    std::map<int, int> matchFrame(const std::map<int, Point>& objects,
                                const std::map<int, Point>& tracks,
                                double gate) {
        std::map<int, int> matches;
        if (objects.empty() || tracks.empty()) {
            return matches;
        }
        std::vector<int> objectIds;
        std::vector<int> trackIds;
        for (const auto& [id, position] : objects) objectIds.push_back(id);
        for (const auto& [id, position] : tracks) trackIds.push_back(id);

        // Dummy columns let every object remain unmatched. Dummy rows absorb
        // unused tracks. An unmatched penalty greater than all possible valid
        // edge costs makes match cardinality the primary objective.
        const std::size_t dimension = objects.size() + tracks.size();
        const double unmatchedCost = static_cast<double>(std::min(objects.size(), tracks.size())) + 1.0;
        CostMatrix matrix;
        matrix.originalTrackCount = objects.size();
        matrix.originalDetectionCount = tracks.size();
        matrix.costs.assign(dimension, std::vector<double>(dimension, 0.0));
        for (std::size_t row = 0; row < objectIds.size(); ++row) {
            std::fill(matrix.costs[row].begin(), matrix.costs[row].end(), unmatchedCost);
            for (std::size_t col = 0; col < trackIds.size(); ++col) {
                const auto& object = objects.at(objectIds[row]);
                const auto& track = tracks.at(trackIds[col]);
                const double distance = std::hypot(object.x - track.x, object.y - track.y);
                // Valid costs lie in [0,1]; forbidden edges cost more than a
                // dummy match. A zero gate permits exactly coincident positions.
                const double scaled = gate > 0.0 ? distance / gate : 0.0;
                matrix.costs[row][col] = distance <= gate ? scaled * scaled : 2.0 * unmatchedCost;
            }
        }
        for (const auto& assignment : hungarianAssignment(matrix)) {
            if (matrix.costs[assignment.trackIndex][assignment.detectionIndex] <= 1.0) {
                matches[objectIds[assignment.trackIndex]] = trackIds[assignment.detectionIndex];
            }
        }
        return matches;
    }
}

std::vector<IdentityAssignment> buildTemporalIdentityAssignments(
    const std::vector<GroundTruthObject>& groundTruth, const std::vector<Track>& tracks,
    const EvaluationConfig& config) {
    if (!std::isfinite(config.maxAssignmentDistance) || config.maxAssignmentDistance < 0.0) {
        throw std::invalid_argument("Evaluation distance gate must be finite and nonnegative");
    }
    FramePositions objectFrames;
    FramePositions trackFrames;
    std::set<int> objectIds;
    std::set<int> trackIds;
    for (const auto& object : groundTruth) {
        if (object.objectId < 0 || !objectIds.insert(object.objectId).second) {
            throw std::invalid_argument("Ground-truth object IDs must be unique and nonnegative");
        }
        for (const auto& observation : object.history) {
            validatePosition(observation.position, observation.frameNumber);
            if (!objectFrames[observation.frameNumber].emplace(object.objectId, observation.position).second) {
                throw std::invalid_argument("Duplicate ground-truth observation in one frame");
            }
        }
    }
    for (const auto& track : tracks) {
        if (track.id < 0 || !trackIds.insert(track.id).second) {
            throw std::invalid_argument("Track IDs must be unique and nonnegative");
        }
        for (const auto& observation : track.history) {
            validatePosition(observation.position, observation.frameNumber);
            if (!trackFrames[observation.frameNumber].emplace(track.id, observation.position).second) {
                throw std::invalid_argument("Duplicate track observation in one frame");
            }
        }
    }

    std::vector<IdentityAssignment> assignments;
    for (const auto& [frame, objects] : objectFrames) {
        const auto currentTracks = trackFrames.find(frame);
        const auto matches = currentTracks == trackFrames.end() ? std::map<int, int>{} :
            matchFrame(objects, currentTracks->second, config.maxAssignmentDistance);
        for (const auto& [objectId, position] : objects) {
            const auto match = matches.find(objectId);
            assignments.push_back({objectId, match == matches.end() ? UNASSIGNED_TRACK : match->second, frame});
        }
    }
    return assignments;
}

std::vector<IdentityAssignment> buildIdentityAssignments(
    const std::vector<GroundTruthObject>& groundTruth, const std::vector<Track>& tracks,
    const EvaluationConfig& config) {
    // Compatibility helper: retain each object's last annotated result from the
    // same temporal matching contract, never compare snapshots from different frames.
    std::map<int, IdentityAssignment> latest;
    for (const auto& assignment : buildTemporalIdentityAssignments(groundTruth, tracks, config)) {
        latest[assignment.objectId] = assignment;
    }
    std::vector<IdentityAssignment> assignments;
    for (const auto& [objectId, assignment] : latest) assignments.push_back(assignment);
    return assignments;
}

int countIdentitySwitches(const std::vector<IdentityAssignment>& assignments) {
    int switches = 0;
    for (const auto& [objectId, history] : orderedHistories(assignments)) {
        int previousTrack = UNASSIGNED_TRACK;
        for (const auto& assignment : history) {
            if (assignment.trackId == UNASSIGNED_TRACK) continue;
            if (previousTrack != UNASSIGNED_TRACK && previousTrack != assignment.trackId) ++switches;
            previousTrack = assignment.trackId;
        }
    }
    return switches;
}

int countFragmentations(const std::vector<IdentityAssignment>& assignments) {
    int fragmentations = 0;
    for (const auto& [objectId, history] : orderedHistories(assignments)) {
        bool wasAssigned = false;
        bool missed = false;
        for (const auto& assignment : history) {
            if (assignment.trackId != UNASSIGNED_TRACK) {
                if (wasAssigned && missed) ++fragmentations;
                wasAssigned = true;
                missed = false;
            } else if (wasAssigned) {
                missed = true;
            }
        }
    }
    return fragmentations;
}

double averageTrackContinuity(const std::vector<IdentityAssignment>& assignments) {
    const auto histories = orderedHistories(assignments);
    double total = 0.0;
    for (const auto& [objectId, history] : histories) {
        int previousTrack = UNASSIGNED_TRACK;
        int previousFrame = -1;
        int currentRun = 0;
        int longestRun = 0;
        for (const auto& assignment : history) {
            if (assignment.trackId == UNASSIGNED_TRACK) {
                currentRun = 0;
            } else {
                const bool consecutive = static_cast<long long>(assignment.frameNumber) - previousFrame == 1;
                currentRun = consecutive && assignment.trackId == previousTrack ? currentRun + 1 : 1;
                longestRun = std::max(longestRun, currentRun);
            }
            previousTrack = assignment.trackId;
            previousFrame = assignment.frameNumber;
        }
        total += longestRun;
    }
    return histories.empty() ? 0.0 : total / static_cast<double>(histories.size());
}

double identityPreservationRate(const std::vector<IdentityAssignment>& assignments,
                                const std::unordered_map<int, int>& identityMap) {
    orderedHistories(assignments); // Validate the public assignment input.
    std::set<int> usedTracks;
    for (const auto& [objectId, trackId] : identityMap) {
        if (objectId < 0 || trackId < 0 || !usedTracks.insert(trackId).second) {
            throw std::invalid_argument("Identity map must be one-to-one with nonnegative IDs");
        }
    }
    std::size_t correct = 0;
    for (const auto& assignment : assignments) {
        const auto expected = identityMap.find(assignment.objectId);
        if (assignment.trackId != UNASSIGNED_TRACK && expected != identityMap.end() &&
            assignment.trackId == expected->second) ++correct;
    }
    return assignments.empty() ? 0.0 : static_cast<double>(correct) / assignments.size();
}

double identityPreservationRate(const std::vector<IdentityAssignment>& assignments) {
    const auto histories = orderedHistories(assignments);
    std::set<int> observedTracks;
    std::map<std::pair<int, int>, std::size_t> overlaps;
    std::size_t maximumOverlap = 0;
    for (const auto& assignment : assignments) {
        if (assignment.trackId == UNASSIGNED_TRACK) continue;
        observedTracks.insert(assignment.trackId);
        maximumOverlap = std::max(maximumOverlap, ++overlaps[{assignment.objectId, assignment.trackId}]);
    }
    if (assignments.empty() || observedTracks.empty()) return 0.0;

    std::vector<int> objectIds;
    for (const auto& [objectId, history] : histories) objectIds.push_back(objectId);
    const std::vector<int> trackIds(observedTracks.begin(), observedTracks.end());
    const auto dimension = std::max(objectIds.size(), trackIds.size());
    CostMatrix matrix;
    matrix.originalTrackCount = objectIds.size();
    matrix.originalDetectionCount = trackIds.size();
    matrix.costs.assign(dimension, std::vector<double>(dimension, static_cast<double>(maximumOverlap)));
    for (std::size_t row = 0; row < objectIds.size(); ++row) {
        for (std::size_t col = 0; col < trackIds.size(); ++col) {
            matrix.costs[row][col] -= overlaps[{objectIds[row], trackIds[col]}];
        }
    }
    std::size_t preserved = 0;
    for (const auto& assignment : hungarianAssignment(matrix)) {
        preserved += overlaps[{objectIds[assignment.trackIndex], trackIds[assignment.detectionIndex]}];
    }
    return static_cast<double>(preserved) / assignments.size();
}
