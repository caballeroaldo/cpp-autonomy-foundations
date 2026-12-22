#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "multi_object_tracker.hpp"
#include "test_support.hpp"

namespace {
    template <typename Function>
    void requireInvalid(Function action, const std::string& message) {
        try {
            action();
        } catch (const std::invalid_argument&) {
            return;
        }
        throw std::runtime_error(message);
    }

    void requirePoint(const Point& actual, const Point& expected, const std::string& message) {
        requireNear(actual.x, expected.x, message + " x");
        requireNear(actual.y, expected.y, message + " y");
    }

    void requireMetrics(const TrackerMetrics& actual, const TrackerMetrics& expected) {
        require(actual.tracksCreated == expected.tracksCreated &&
                actual.tracksDeleted == expected.tracksDeleted &&
                actual.tracksConfirmed == expected.tracksConfirmed &&
                actual.tentativeTracksDeleted == expected.tentativeTracksDeleted &&
                actual.successfulAssociations == expected.successfulAssociations &&
                actual.missedAssociations == expected.missedAssociations &&
                actual.predictionSamples == expected.predictionSamples, "Tracker counters differ");
        requireNear(actual.totalPredictionError, expected.totalPredictionError, "Total prediction error");
        requireNear(actual.maxPredictionError, expected.maxPredictionError, "Maximum prediction error");
        requireNear(actual.averagePredictionError(), expected.averagePredictionError(), "Average prediction error");
    }

    void requireTracks(const std::vector<Track>& actual, const std::vector<Track>& expected) {
        require(actual.size() == expected.size(), "Track counts differ");
        for (std::size_t i = 0; i < actual.size(); ++i) {
            const auto& a = actual[i];
            const auto& e = expected[i];
            require(a.id == e.id && a.status == e.status && a.confirmedAtFrame == e.confirmedAtFrame &&
                    a.missedFrames == e.missedFrames &&
                    a.history.size() == e.history.size(), "Track identity, misses, or history length differs");
            requirePoint(a.position, e.position, "Track position");
            requirePoint(a.predictedPosition, e.predictedPosition, "Track prediction");
            requirePoint(a.velocity, e.velocity, "Track velocity");
            for (std::size_t j = 0; j < a.history.size(); ++j) {
                require(a.history[j].frameNumber == e.history[j].frameNumber, "Observation frame differs");
                requirePoint(a.history[j].position, e.history[j].position, "Observation position");
                requirePoint(a.history[j].predictedPosition, e.history[j].predictedPosition, "Observation prediction");
                requireNear(a.history[j].predictionError, e.history[j].predictionError, "Observation error");
            }
        }
    }

    void requireState(const MultiObjectTracker& actual, const MultiObjectTracker& expected) {
        require(actual.activeTrackCount() == expected.activeTrackCount(), "Active count differs");
        requireTracks(actual.activeTrackSnapshot(), expected.activeTrackSnapshot());
        requireTracks(actual.allTracks(), expected.allTracks());
        requireMetrics(actual.metrics(), expected.metrics());
    }

    void requireNoAssociation(const TrackingFrameResult& result) {
        require(!result.associationExecuted && result.matches.empty(), "Association must be skipped");
        requireNear(result.associationRuntimeMs, 0.0, "Skipped association runtime");
    }

    const FrameRecord& recordFor(const TrackingFrameResult& result, int id, FrameState state, int frame) {
        const FrameRecord* found = nullptr;
        for (const auto& record : result.records) {
            if (record.trackId != id) continue;
            require(found == nullptr, "Duplicate frame record for track");
            found = &record;
        }
        require(found != nullptr, "Missing frame record for track " + std::to_string(id));
        require(found->state == state && found->frameNumber == frame, "Wrong record state or frame");
        return *found;
    }

    void testLifecycle(TrackerConfig config) {
        config.maxMissedFrames = 1;
        MultiObjectTracker tracker(config);
        const auto birth = tracker.processFrame(4, {{0, 0}});
        requireNoAssociation(birth);
        require(birth.records.size() == 1 && birth.deletedTrackIds.empty(), "Birth result");
        requirePoint(recordFor(birth, 0, FrameState::Created, 4).position, {0, 0}, "Birth position");
        require(tracker.activeTrackSnapshot()[0].history.size() == 1, "Birth is an observation");

        const auto firstMiss = tracker.processFrame(5, {});
        requireNoAssociation(firstMiss);
        recordFor(firstMiss, 0, FrameState::Predicted, 5);
        require(firstMiss.deletedTrackIds.empty() && tracker.activeTrackCount() == 1,
                "Track must survive exactly maxMissedFrames misses");
        require(tracker.activeTrackSnapshot()[0].missedFrames == 1, "First miss ages track");

        const auto match = tracker.processFrame(6, {{3, 4}});
        require(match.associationExecuted && match.matches.size() == 1 &&
                match.matches[0].trackId == 0 && match.matches[0].detectionIndex == 0, "Reacquired identity");
        require(match.associationRuntimeMs >= 0.0, "Association runtime must be nonnegative");
        const auto& matched = recordFor(match, 0, FrameState::Matched, 6);
        requireNear(matched.predictionError, 5.0, "Prediction error is measured before correction");
        const auto reacquired = tracker.activeTrackSnapshot()[0];
        require(reacquired.missedFrames == 0 && reacquired.history.size() == 2,
                "Match resets consecutive misses and appends observation");
        require(reacquired.history[1].frameNumber == 6, "Miss must leave a history gap");
        requirePoint(reacquired.history[1].position, matched.position, "History stores corrected state");
        require(tracker.processFrame(7, {}).deletedTrackIds.empty(), "Reacquisition restarts grace period");
        const auto expiry = tracker.processFrame(8, {});
        recordFor(expiry, 0, FrameState::Predicted, 8);
        require(expiry.deletedTrackIds == std::vector<int>{0} && tracker.activeTrackCount() == 0,
                "Track expires only after exceeding miss limit");
        const auto completed = tracker.allTracks();
        require(completed.size() == 1 && completed[0].history.size() == 2 &&
                completed[0].missedFrames == 2, "Expiry retains observations without predicted history");
        TrackerMetrics expected;
        expected.tracksCreated = 1;
        expected.tracksConfirmed = 1;
        expected.tracksDeleted = 1;
        expected.successfulAssociations = 1;
        expected.missedAssociations = 3;
        expected.predictionSamples = 1;
        expected.totalPredictionError = 5.0;
        expected.maxPredictionError = 5.0;
        requireMetrics(tracker.metrics(), expected);
    }

    void testEmptyFrames(TrackerConfig config) {
        config.maxMissedFrames = 2;
        MultiObjectTracker tracker(config);
        for (int frame : {0, 1}) {
            const auto empty = tracker.processFrame(frame, {});
            requireNoAssociation(empty);
            require(empty.records.empty() && empty.deletedTrackIds.empty(), "Empty tracker emits no states");
        }
        requireMetrics(tracker.metrics(), TrackerMetrics{});
        tracker.processFrame(2, {{0, 0}, {100, 100}});
        tracker.processFrame(3, {{2, 1}, {102, 101}});
        const auto moving = tracker.activeTrackSnapshot();
        require(moving[0].velocity.x > 0.0 && moving[0].velocity.y > 0.0, "Fixture must be moving");
        for (int frame : {4, 5, 6}) {
            const auto predicted = tracker.processFrame(frame, {});
            requireNoAssociation(predicted);
            require(predicted.records.size() == 2, "Every existing track emits an empty-frame prediction");
            for (const auto& track : moving) {
                const auto& record = recordFor(predicted, track.id, FrameState::Predicted, frame);
                const double ticks = frame - 3;
                requirePoint(record.position, {track.position.x + ticks * track.velocity.x,
                                              track.position.y + ticks * track.velocity.y}, "Empty-frame motion");
                requirePoint(record.predictedPosition, record.position, "Uncorrected prediction");
                requirePoint(record.velocity, track.velocity, "Constant empty-frame velocity");
            }
            require(tracker.activeTrackCount() == (frame == 6 ? 0u : 2u), "Empty-frame expiry boundary");
        }
        const auto completed = tracker.allTracks();
        require(completed.size() == 2 && completed[0].history.size() == 2 &&
                completed[1].history.size() == 2, "Predictions must not become observations");
        require(tracker.metrics().missedAssociations == 6 && tracker.metrics().predictionSamples == 2 &&
                tracker.metrics().tracksDeleted == 2, "Empty frames count misses per existing track");
        const auto metrics = tracker.metrics();
        const auto after = tracker.processFrame(7, {});
        requireNoAssociation(after);
        require(after.records.empty() && after.deletedTrackIds.empty(), "No phantom states after expiry");
        requireMetrics(tracker.metrics(), metrics);
        const auto reborn = tracker.processFrame(8, {{8, 9}});
        recordFor(reborn, 2, FrameState::Created, 8);
    }

    void testStableIds(TrackerConfig config) {
        config.maxMissedFrames = 0;
        MultiObjectTracker tracker(config);
        tracker.processFrame(10, {{0, 0}, {100, 0}, {200, 0}});
        const auto deletion = tracker.processFrame(11, {{200, 0}});
        require(deletion.matches.size() == 1 && deletion.matches[0].trackId == 2 &&
                deletion.matches[0].detectionIndex == 0, "Match exposes stable identity before compaction");
        require(deletion.deletedTrackIds == std::vector<int>({1, 0}), "Reverse deletion order");
        require(deletion.records.size() == 3, "Matches and deleted predictions all have records");
        recordFor(deletion, 2, FrameState::Matched, 11);
        recordFor(deletion, 1, FrameState::Predicted, 11);
        recordFor(deletion, 0, FrameState::Predicted, 11);
        const auto birth = tracker.processFrame(12, {{200, 0}, {400, 0}});
        require(birth.matches.size() == 1 && birth.matches[0].trackId == 2 &&
                birth.matches[0].detectionIndex == 0, "Compaction must not renumber surviving tracks");
        recordFor(birth, 3, FrameState::Created, 12);
        const auto reordered = tracker.processFrame(13, {{400, 0}, {200, 0}});
        require(reordered.matches.size() == 2, "Both reordered detections must match");
        bool matchedTwo = false;
        bool matchedThree = false;
        for (const auto& match : reordered.matches) {
            require((match.trackId == 2 && match.detectionIndex == 1) ||
                    (match.trackId == 3 && match.detectionIndex == 0), "Detection index must refer to caller input");
            matchedTwo = matchedTwo || match.trackId == 2;
            matchedThree = matchedThree || match.trackId == 3;
        }
        require(matchedTwo && matchedThree, "Each surviving identity must match exactly once");
        const auto histories = tracker.allTracks();
        require(histories.size() == 4 && histories[0].id == 1 && histories[1].id == 0 &&
                histories[2].id == 2 && histories[3].id == 3, "Completed histories precede active histories");
        auto snapshot = tracker.activeTrackSnapshot();
        auto all = tracker.allTracks();
        snapshot[0].history.clear();
        snapshot[0].position = {-1, -1};
        all[0].history.clear();
        requireTracks(tracker.allTracks(), histories);
        require(tracker.activeTrackSnapshot()[0].history.size() == 4, "Snapshots must not alias owned history");
    }

    void testReset(TrackerConfig config) {
        config.maxMissedFrames = 0;
        MultiObjectTracker tracker(config);
        MultiObjectTracker fresh(config);
        config.maxMissedFrames = 100; // Caller changes cannot reconfigure either instance.
        tracker.reset();
        tracker.reset();
        requireState(tracker, fresh);
        tracker.processFrame(20, {{0, 0}, {100, 0}});
        tracker.processFrame(21, {{3, 4}});
        require(tracker.metrics().tracksCreated == 2 && tracker.metrics().tracksDeleted == 1 &&
                tracker.metrics().successfulAssociations == 1 && tracker.metrics().missedAssociations == 1 &&
                tracker.metrics().totalPredictionError > 0.0, "Reset fixture must contain nonzero state");
        requireState(fresh, MultiObjectTracker(config));
        tracker.reset();
        requireState(tracker, fresh);
        const auto restarted = tracker.processFrame(0, {{10, 20}});
        recordFor(restarted, 0, FrameState::Created, 0);
        fresh.processFrame(0, {{10, 20}});
        tracker.processFrame(1, {{12, 21}});
        fresh.processFrame(1, {{12, 21}});
        requireState(tracker, fresh); // Includes filter initialization and history reset.
        const auto expired = tracker.processFrame(2, {});
        fresh.processFrame(2, {});
        require(expired.deletedTrackIds == std::vector<int>{0}, "Reset retains copied miss-limit configuration");
        requireState(tracker, fresh);
    }

    void testInputValidation(TrackerConfig config) {
        MultiObjectTracker tracker(config);
        MultiObjectTracker control(config);
        requireInvalid([&] { tracker.processFrame(-1, {{1, 2}}); }, "Negative first frame must fail");
        requireState(tracker, control);
        tracker.processFrame(10, {{0, 0}, {100, 100}});
        control.processFrame(10, {{0, 0}, {100, 100}});
        tracker.processFrame(11, {{2, 1}, {102, 101}});
        control.processFrame(11, {{2, 1}, {102, 101}});
        for (int frame : {-1, 0, 10, 11, 13, std::numeric_limits<int>::max()}) {
            requireInvalid([&] { tracker.processFrame(frame, {}); }, "Invalid frame order must fail");
            requireState(tracker, control);
        }
        for (double invalid : {std::numeric_limits<double>::quiet_NaN(),
                               std::numeric_limits<double>::infinity(),
                               -std::numeric_limits<double>::infinity()}) {
            for (const Point point : {Point{invalid, 0}, Point{0, invalid}}) {
                // A valid prefix must not be processed before a later invalid detection.
                requireInvalid([&] { tracker.processFrame(12, {{4, 2}, point}); }, "Nonfinite coordinate must fail");
                requireState(tracker, control);
            }
        }
        tracker.processFrame(12, {{4, 2}, {104, 102}});
        control.processFrame(12, {{4, 2}, {104, 102}});
        tracker.processFrame(13, {});
        control.processFrame(13, {});
        requireState(tracker, control); // Detects hidden filter/frame-order changes on rejection.

        MultiObjectTracker boundary(config);
        const int last = std::numeric_limits<int>::max();
        boundary.processFrame(last, {{-1, -2}});
        requireInvalid([&] { boundary.processFrame(last, {}); }, "Duplicate maximum frame must fail");
        requireInvalid([&] { boundary.processFrame(0, {}); }, "Maximum frame must not wrap to zero");
        require(boundary.activeTrackCount() == 1, "Boundary validation leaves tracker usable");
        boundary.reset();
        recordFor(boundary.processFrame(0, {{-1, -2}}), 0, FrameState::Created, 0);
    }

    void testConfiguration() {
        TrackerConfig config;
        for (int hits : {0, -1}) {
            config.minConsecutiveHits = hits;
            requireInvalid([&] { MultiObjectTracker tracker(config); }, "Confirmation threshold must be positive");
        }
        config = {};
        config.tentativeMaxMissedFrames = -1;
        requireInvalid([&] { MultiObjectTracker tracker(config); }, "Tentative miss limit must be nonnegative");
        config = {};
        config.maxMissedFrames = -1;
        requireInvalid([&] { MultiObjectTracker tracker(config); }, "Negative miss limit must fail");
        config = {};
        for (double invalid : {-1.0, std::numeric_limits<double>::quiet_NaN(),
                               std::numeric_limits<double>::infinity(),
                               -std::numeric_limits<double>::infinity()}) {
            config.maxAssociationDistanceSquared = invalid;
            requireInvalid([&] { MultiObjectTracker tracker(config); }, "Invalid distance gate must fail");
        }
        config = {};
        config.associationMethod = static_cast<AssociationMethod>(99);
        requireInvalid([&] { MultiObjectTracker tracker(config); }, "Unknown association method must fail");
        for (auto method : {AssociationMethod::Greedy, AssociationMethod::Hungarian}) {
            config = {};
            config.associationMethod = method;
            config.maxMissedFrames = 0;
            config.maxAssociationDistanceSquared = 0.0;
            MultiObjectTracker tracker(config);
            tracker.processFrame(0, {{0, 0}});
            const auto matched = tracker.processFrame(1, {{0, 0}});
            require(matched.matches.size() == 1 && matched.matches[0].trackId == 0,
                    "Shared zero gate permits coincident detections");
            require(matched.deletedTrackIds.empty(), "A matched track must not expire");
            require(tracker.processFrame(2, {}).deletedTrackIds == std::vector<int>{0},
                    "Zero miss limit is valid");
        }
    }
}

int main(int argc, char** argv) {
    try {
        require(argc >= 2, "Expected a tracker case name");
        const std::string name = argv[1];
        if (name == "configuration") {
            require(argc == 2, "Configuration case takes no method argument");
            testConfiguration();
        } else {
            require(argc == 3, "Expected association method: greedy or hungarian");
            const std::string method = argv[2];
            require(method == "greedy" || method == "hungarian", "Unknown association method");
            TrackerConfig config;
            // These established-track/API regressions isolate confirmation from
            // the behavior under test. Default confirmation has dedicated cases.
            config.minConsecutiveHits = 1;
            config.associationMethod = method == "greedy" ? AssociationMethod::Greedy : AssociationMethod::Hungarian;
            if (name == "lifecycle") testLifecycle(config);
            else if (name == "empty_frames") testEmptyFrames(config);
            else if (name == "stable_ids") testStableIds(config);
            else if (name == "reset") testReset(config);
            else if (name == "input_validation") testInputValidation(config);
            else throw std::runtime_error("Unknown tracker case: " + name);
        }
        std::cout << "PASSED: " << name << (argc == 3 ? std::string(" ") + argv[2] : "") << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
