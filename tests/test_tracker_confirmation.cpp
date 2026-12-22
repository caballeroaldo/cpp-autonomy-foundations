#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>

#include "multi_object_tracker.hpp"
#include "test_support.hpp"

namespace {
    Track findTrack(const MultiObjectTracker& tracker, int id, bool includeCompleted = false) {
        for (const auto& track : includeCompleted ? tracker.allTracks() : tracker.activeTrackSnapshot()) {
            if (track.id == id) return track;
        }
        throw std::runtime_error("Missing track " + std::to_string(id));
    }

    void requireStatus(const Track& track, TrackStatus status, std::optional<int> confirmedAt) {
        require(track.status == status && track.confirmedAtFrame == confirmedAt,
                "Incorrect lifecycle status/confirmation frame for track " + std::to_string(track.id));
    }

    void requireMatch(const TrackingFrameResult& result, int id, std::size_t detection) {
        int count = 0;
        std::set<int> trackIds, recordIds;
        std::set<std::size_t> detectionIndices;
        for (const auto& match : result.matches) {
            require(trackIds.insert(match.trackId).second && detectionIndices.insert(match.detectionIndex).second,
                    "Two passes must not reuse a track or detection");
            if (match.trackId == id) {
                require(match.detectionIndex == detection, "Match must retain caller's detection index");
                ++count;
            }
        }
        for (const auto& record : result.records) {
            require(recordIds.insert(record.trackId).second, "Track must emit at most one frame record");
        }
        require(count == 1, "Expected exactly one match for track " + std::to_string(id));
    }

    void requireNoAssociation(const TrackingFrameResult& result) {
        require(!result.associationExecuted && result.matches.empty(), "Empty-side calls must skip association");
        requireNear(result.associationRuntimeMs, 0.0, "Skipped timing");
    }

    void testConfirmation(TrackerConfig config) {
        require(config.minConsecutiveHits == 3 && config.tentativeMaxMissedFrames == 0 &&
                config.maxMissedFrames == 3, "Agreed lifecycle defaults");
        MultiObjectTracker tracker(config);
        requireNoAssociation(tracker.processFrame(10, {{4, 5}}));
        requireStatus(findTrack(tracker, 0), TrackStatus::Tentative, std::nullopt);
        const auto second = tracker.processFrame(11, {{4, 5}});
        requireMatch(second, 0, 0);
        requireStatus(findTrack(tracker, 0), TrackStatus::Tentative, std::nullopt);
        const auto third = tracker.processFrame(12, {{4, 5}});
        requireMatch(third, 0, 0);
        const auto confirmed = findTrack(tracker, 0);
        requireStatus(confirmed, TrackStatus::Confirmed, 12);
        require(confirmed.history.size() == 3 && confirmed.history.front().frameNumber == 10,
                "Confirmation retains candidate observations for diagnostics");
        tracker.processFrame(13, {{4, 5}});
        requireStatus(findTrack(tracker, 0), TrackStatus::Confirmed, 12);
        require(tracker.metrics().tracksCreated == 1 && tracker.metrics().successfulAssociations == 3,
                "Promotion must not allocate a new ID or duplicate a match");
        config.minConsecutiveHits = 1;
        config.maxMissedFrames = 0;
        MultiObjectTracker immediate(config);
        immediate.processFrame(0, {{0, 0}});
        requireStatus(findTrack(immediate, 0), TrackStatus::Confirmed, 0);
        require(immediate.processFrame(1, {}).deletedTrackIds == std::vector<int>{0},
                "Immediately confirmed track respects zero confirmed grace");
    }

    void testTentativeLifecycle(TrackerConfig config) {
        MultiObjectTracker tracker(config);
        tracker.processFrame(0, {{0, 0}});
        const auto expiry = tracker.processFrame(1, {});
        requireNoAssociation(expiry);
        require(expiry.deletedTrackIds == std::vector<int>{0} && tracker.activeTrackCount() == 0,
                "Default tentative candidate expires on first miss");
        require(expiry.records.size() == 1 && expiry.records[0].state == FrameState::Predicted,
                "Expiry frame still emits a diagnostic prediction");
        const auto rejected = findTrack(tracker, 0, true);
        requireStatus(rejected, TrackStatus::Tentative, std::nullopt);
        require(rejected.history.size() == 1 && rejected.missedFrames == 1,
                "Tentative expiry must retain real observations without credit for prediction");
        tracker.processFrame(2, {{0, 0}});
        requireStatus(findTrack(tracker, 1), TrackStatus::Tentative, std::nullopt);

        config.tentativeMaxMissedFrames = 1;
        MultiObjectTracker grace(config);
        grace.processFrame(0, {{0, 0}});
        grace.processFrame(1, {{0, 0}}); // Two hits, then a miss must break the streak.
        require(grace.processFrame(2, {}).deletedTrackIds.empty(), "Tentative candidate survives configured one-miss grace");
        for (int frame : {3, 4}) {
            requireMatch(grace.processFrame(frame, {{0, 0}}), 0, 0);
            requireStatus(findTrack(grace, 0), TrackStatus::Tentative, std::nullopt);
        }
        grace.processFrame(5, {{0, 0}});
        requireStatus(findTrack(grace, 0), TrackStatus::Confirmed, 5);
        require(findTrack(grace, 0).history.size() == 5, "Miss resets hit streak without erasing observation history");

        MultiObjectTracker boundary(config);
        boundary.processFrame(0, {{0, 0}});
        require(boundary.processFrame(1, {}).deletedTrackIds.empty(), "Tentative grace is inclusive");
        require(boundary.processFrame(2, {}).deletedTrackIds == std::vector<int>{0},
                "Tentative expiry occurs only after exceeding tentative grace");
    }

    void testConfirmedLifecycle(TrackerConfig config) {
        MultiObjectTracker tracker(config);
        for (int frame = 0; frame < 3; ++frame) tracker.processFrame(frame, {{0, 0}});
        for (int frame = 3; frame <= 5; ++frame) {
            const auto result = tracker.processFrame(frame, {});
            requireNoAssociation(result);
            require(result.deletedTrackIds.empty(), "Confirmed track survives three consecutive misses");
            const auto track = findTrack(tracker, 0);
            requireStatus(track, TrackStatus::Confirmed, 2);
            require(track.missedFrames == frame - 2 && track.history.size() == 3, "Coasting changes misses, not observations");
        }
        requireMatch(tracker.processFrame(6, {{0, 0}}), 0, 0);
        require(findTrack(tracker, 0).missedFrames == 0, "Reacquisition resets consecutive misses");
        for (int frame = 7; frame <= 9; ++frame) {
            require(tracker.processFrame(frame, {}).deletedTrackIds.empty(), "Reacquisition restarts confirmed grace");
        }
        const auto expiry = tracker.processFrame(10, {});
        require(expiry.deletedTrackIds == std::vector<int>{0} && tracker.activeTrackCount() == 0,
                "Fourth confirmed miss expires the track");
        const auto completed = findTrack(tracker, 0, true);
        requireStatus(completed, TrackStatus::Confirmed, 2);
        require(completed.history.size() == 4 && completed.missedFrames == 4, "Completed confirmed history survives deletion");
        require(tracker.metrics().tracksCreated == 1 && tracker.metrics().tracksDeleted == 1 &&
                tracker.metrics().successfulAssociations == 3 && tracker.metrics().missedAssociations == 7 &&
                tracker.metrics().predictionSamples == 3, "Lifecycle totals count every match/miss exactly once");
        tracker.processFrame(11, {{0, 0}});
        requireStatus(findTrack(tracker, 1), TrackStatus::Tentative, std::nullopt);
    }

    void testPriority(TrackerConfig config) {
        config.maxAssociationDistanceSquared = 100.0;
        MultiObjectTracker tracker(config);
        for (int frame = 0; frame < 3; ++frame) tracker.processFrame(frame, {{0, 0}});
        tracker.processFrame(3, {{0, 0}, {10, 0}});
        requireStatus(findTrack(tracker, 1), TrackStatus::Tentative, std::nullopt);
        const auto competed = tracker.processFrame(4, {{10, 0}});
        requireMatch(competed, 0, 0);
        require(competed.matches.size() == 1 && competed.deletedTrackIds == std::vector<int>{1},
                "Confirmed track has priority over a closer tentative candidate");
        require(findTrack(tracker, 0).history.size() == 5 && findTrack(tracker, 1, true).history.size() == 1,
                "Shared detection must correct only the confirmed track");
    }

    void testSubsetMapping(TrackerConfig config) {
        config.minConsecutiveHits = 2;
        config.tentativeMaxMissedFrames = 2;
        MultiObjectTracker tracker(config);
        tracker.processFrame(0, {{100, 0}, {0, 0}});
        tracker.processFrame(1, {{0, 0}}); // Global index 1 confirms; global index 0 remains tentative.
        requireStatus(findTrack(tracker, 1), TrackStatus::Confirmed, 1);
        const auto result = tracker.processFrame(2, {{100, 0}, {0, 0}, {300, 0}});
        require(result.associationExecuted && result.associationRuntimeMs >= 0.0, "Two-stage association is timed once per frame result");
        requireMatch(result, 1, 1);
        requireMatch(result, 0, 0);
        require(result.matches.size() == 2 && result.records.size() == 3 && tracker.activeTrackCount() == 3,
                "Unconsumed detection births exactly one candidate after both passes");
        requireStatus(findTrack(tracker, 0), TrackStatus::Tentative, std::nullopt);
        requireStatus(findTrack(tracker, 2), TrackStatus::Tentative, std::nullopt);
        require(tracker.metrics().successfulAssociations == 3, "Both stage matches count once");
        const auto promoted = tracker.processFrame(3, {{100, 0}, {0, 0}});
        requireMatch(promoted, 0, 0);
        requireMatch(promoted, 1, 1);
        requireStatus(findTrack(tracker, 0), TrackStatus::Confirmed, 3);
        require(findTrack(tracker, 0).history.size() == 3 && tracker.metrics().successfulAssociations == 5,
                "Promotion cannot cause a second correction in the same frame");
    }

    void testPredictionOnce(TrackerConfig config) {
        MultiObjectTracker tracker(config);
        for (int frame = 0; frame < 3; ++frame) tracker.processFrame(frame, {{10.0 * frame, 0}});
        tracker.processFrame(3, {{30, 0}, {1000, 0}});
        const auto before = findTrack(tracker, 0);
        require(before.velocity.x > 0.0, "Prediction fixture must be moving");
        const auto result = tracker.processFrame(4, {{1000, 0}});
        requireMatch(result, 1, 0); // First pass rejects; second pass succeeds.
        require(result.matches.size() == 1, "Only tentative candidate should match here");
        const auto after = findTrack(tracker, 0);
        requireNear(after.position.x, before.position.x + before.velocity.x, "Predict once across both passes");
        requireNear(after.velocity.x, before.velocity.x, "Unmatched velocity");
        require(after.history.size() == before.history.size() && after.missedFrames == 1,
                "Two passes must not duplicate history or age twice");
        require(findTrack(tracker, 1).history.size() == 2 && tracker.metrics().successfulAssociations == 4,
                "Tentative correction occurs once after failed confirmed assignment");
    }

    void testResetValidation(TrackerConfig config) {
        config.tentativeMaxMissedFrames = 1;
        MultiObjectTracker tracker(config);
        config.minConsecutiveHits = 1;
        config.tentativeMaxMissedFrames = 0;
        tracker.processFrame(10, {{0, 0}});
        tracker.processFrame(11, {{0, 0}});
        bool rejected = false;
        try { tracker.processFrame(12, {{std::numeric_limits<double>::quiet_NaN(), 0}}); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "Reject invalid input between hits");
        requireStatus(findTrack(tracker, 0), TrackStatus::Tentative, std::nullopt);
        tracker.processFrame(12, {});
        require(tracker.activeTrackCount() == 1, "Copied tentative grace must survive caller mutation");
        tracker.processFrame(13, {{0, 0}});
        tracker.reset();
        require(tracker.allTracks().empty() && tracker.activeTrackCount() == 0 &&
                tracker.metrics().tracksCreated == 0 && tracker.metrics().missedAssociations == 0 &&
                tracker.metrics().successfulAssociations == 0, "Reset clears sequence histories and totals");
        tracker.processFrame(0, {{0, 0}});
        tracker.processFrame(1, {{0, 0}});
        requireStatus(findTrack(tracker, 0), TrackStatus::Tentative, std::nullopt);
        tracker.processFrame(2, {{0, 0}});
        requireStatus(findTrack(tracker, 0), TrackStatus::Confirmed, 2);
        tracker.reset();
        tracker.processFrame(0, {{0, 0}});
        const auto restarted = findTrack(tracker, 0);
        requireStatus(restarted, TrackStatus::Tentative, std::nullopt);
        require(restarted.history.size() == 1, "Reset clears prior confirmation frame and hit streak");
    }
}

int main(int argc, char** argv) {
    try {
        require(argc == 3, "Expected confirmation case and association method");
        const std::string name = argv[1], method = argv[2];
        require(method == "greedy" || method == "hungarian", "Unknown association method");
        TrackerConfig config;
        config.associationMethod = method == "greedy" ? AssociationMethod::Greedy : AssociationMethod::Hungarian;
        if (name == "confirmation") testConfirmation(config);
        else if (name == "tentative_lifecycle") testTentativeLifecycle(config);
        else if (name == "confirmed_lifecycle") testConfirmedLifecycle(config);
        else if (name == "priority") testPriority(config);
        else if (name == "subset_mapping") testSubsetMapping(config);
        else if (name == "prediction_once") testPredictionOnce(config);
        else if (name == "reset_validation") testResetValidation(config);
        else throw std::runtime_error("Unknown confirmation case: " + name);
        std::cout << "PASSED: " << name << ' ' << method << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
