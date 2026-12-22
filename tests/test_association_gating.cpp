#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "association.hpp"
#include "hungarian.hpp"
#include "multi_object_tracker.hpp"
#include "test_support.hpp"

namespace {
    using AssignmentFunction = std::vector<Association> (*)(const std::vector<Point>&,
                                                           const std::vector<Point>&, double);

    double requireValid(const std::vector<Association>& matches, const std::vector<Point>& tracks,
                        const std::vector<Point>& detections, double gate) {
        std::vector<bool> usedTracks(tracks.size(), false), usedDetections(detections.size(), false);
        double cost = 0.0;
        for (const auto& match : matches) {
            require(match.trackIndex >= 0 && static_cast<std::size_t>(match.trackIndex) < tracks.size() &&
                    match.detectionIndex >= 0 && static_cast<std::size_t>(match.detectionIndex) < detections.size(),
                    "Assignment indices must refer to original inputs");
            require(!usedTracks[match.trackIndex] && !usedDetections[match.detectionIndex], "Matches must be one-to-one");
            usedTracks[match.trackIndex] = usedDetections[match.detectionIndex] = true;
            const auto& a = tracks[match.trackIndex];
            const auto& b = detections[match.detectionIndex];
            const double distance = (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
            require(std::isfinite(distance) && distance <= gate, "Returned pair must satisfy inclusive gate");
            // Relative comparison also supports large finite original distances.
            require(std::isfinite(match.squaredDistance) &&
                    std::abs(match.squaredDistance - distance) <= 1e-12 * std::max(1.0, distance),
                    "Returned squared distance must be in original units");
            cost += distance;
        }
        return cost;
    }

    void testBoundaries() {
        for (AssignmentFunction assign : {greedyAssignment, gatedHungarianAssignment}) {
            const std::vector<Point> tracks{{0, 0}};
            const std::vector<Point> boundary{{3, 4}};
            const auto matched = assign(tracks, boundary, 25.0);
            require(matched.size() == 1, "Distance exactly on gate must match");
            requireNear(requireValid(matched, tracks, boundary, 25.0), 25.0, "Boundary distance");
            require(assign(tracks, boundary, std::nextafter(25.0, 0.0)).empty(), "Outside by one gate ULP must not match");
            require(assign(tracks, {{0, 0}}, 0.0).size() == 1, "Zero gate permits exact coincidence");
            require(assign(tracks, {{0, 0.001}}, 0.0).empty(), "Zero gate rejects nonzero distances");
            const auto tied = assign({{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}, 0.0);
            require(tied.size() == 2, "Zero-cost ties must retain maximum possible matches");
            requireValid(tied, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}, 0.0);
        }
    }

    void testEmptyAndRectangular() {
        for (AssignmentFunction assign : {greedyAssignment, gatedHungarianAssignment}) {
            require(assign({}, {}, 0.0).empty() && assign({}, {{0, 0}}, 1.0).empty() &&
                    assign({{0, 0}}, {}, 1.0).empty(), "Either empty side has no matches");
            for (bool moreTracks : {false, true}) {
                const std::vector<Point> small{{0, 0}, {10, 0}};
                const std::vector<Point> large{{10, 0}, {100, 0}, {0, 0}};
                const auto& tracks = moreTracks ? large : small;
                const auto& detections = moreTracks ? small : large;
                const auto matches = assign(tracks, detections, 0.0);
                require(matches.size() == 2, "Rectangular inputs retain both exact matches");
                requireValid(matches, tracks, detections, 0.0);
            }
        }
    }

    void testUnmatched() {
        for (AssignmentFunction assign : {greedyAssignment, gatedHungarianAssignment}) {
            require(assign({{0, 0}, {10, 0}}, {{100, 0}, {200, 0}}, 25.0).empty(),
                    "Square inputs must permit every point to remain unmatched");
            const std::vector<Point> tracks{{0, 0}, {100, 0}};
            const std::vector<Point> detections{{0, 0}, {200, 0}};
            const auto matches = assign(tracks, detections, 25.0);
            require(matches.size() == 1 && matches[0].trackIndex == 0 && matches[0].detectionIndex == 0,
                    "Square partial assignment must not force the distant pair");
            requireValid(matches, tracks, detections, 25.0);
        }
    }

    void testCardinality() {
        // Costs [[0, 10], [9, 13]]. Unrestricted minimum costs 13, then
        // post-filtering loses one match. The gated optimum has two and costs 19.
        const std::vector<Point> tracks{{0, 0}, {3, 0}};
        const std::vector<Point> detections{{0, 0}, {1, 3}};
        int validAfterFiltering = 0;
        for (const auto& match : hungarianAssignment(buildCostMatrix(tracks, detections))) {
            const auto& a = tracks[match.trackIndex];
            const auto& b = detections[match.detectionIndex];
            if ((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) <= 10.0) ++validAfterFiltering;
        }
        require(validAfterFiltering == 1, "Regression fixture must expose post-filtering failure");
        const auto matches = gatedHungarianAssignment(tracks, detections, 10.0);
        require(matches.size() == 2, "Cardinality must take priority over cheaper partial matching");
        requireNear(requireValid(matches, tracks, detections, 10.0), 19.0, "Gated full-match cost");
    }

    void testNumericLimits() {
        const double maximum = std::numeric_limits<double>::max();
        require(isWithinAssociationGate(maximum, maximum), "Largest finite boundary is permitted");
        require(!isWithinAssociationGate(std::numeric_limits<double>::infinity(), maximum), "Overflow cannot pass gate");
        require(!isWithinAssociationGate(-1.0, maximum), "Negative squared distance is invalid");
        for (AssignmentFunction assign : {greedyAssignment, gatedHungarianAssignment}) {
            require(assign({{maximum, 0}}, {{-maximum, 0}}, maximum).empty(), "Overflowing separation is forbidden");
            const std::vector<Point> far{{std::sqrt(maximum), 0}};
            const auto matched = assign({{0, 0}}, far, maximum);
            require(matched.size() == 1, "Large finite distances must remain matchable");
            requireValid(matched, {{0, 0}}, far, maximum);
        }
        // Scaling by a loose gate would collapse every real cost below epsilon.
        const std::vector<Point> tracks{{0, 0}, {2, 0}};
        const std::vector<Point> detections{{2, 0}, {0, 0}};
        const auto matches = gatedHungarianAssignment(tracks, detections, maximum);
        require(matches.size() == 2, "Loose finite gate must preserve cardinality");
        requireNear(requireValid(matches, tracks, detections, maximum), 0.0, "Loose gate retains distance optimum");
    }

    template <typename Function>
    void requireInvalid(Function action) {
        try { action(); }
        catch (const std::invalid_argument&) { return; }
        throw std::runtime_error("Invalid association input must throw invalid_argument");
    }

    void testInvalidInputs() {
        for (AssignmentFunction assign : {greedyAssignment, gatedHungarianAssignment}) {
            for (double gate : {-1.0, std::numeric_limits<double>::quiet_NaN(),
                                std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()}) {
                requireInvalid([&] { assign({}, {}, gate); });
                requireInvalid([&] { assign({{0, 0}}, {{0, 0}}, gate); });
            }
            for (double value : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                                 -std::numeric_limits<double>::infinity()}) {
                for (const Point bad : {Point{value, 0}, Point{0, value}}) {
                    requireInvalid([&] { assign({bad}, {{0, 0}}, 1.0); });
                    requireInvalid([&] { assign({{0, 0}}, {bad}, 1.0); });
                    requireInvalid([&] { assign({}, {bad}, 1.0); });
                }
            }
        }
    }

    void testTrackerIntegration() {
        for (auto method : {AssociationMethod::Greedy, AssociationMethod::Hungarian}) {
            TrackerConfig config;
            config.minConsecutiveHits = 1; // Isolate gated recovery of an established track.
            config.associationMethod = method;
            config.maxAssociationDistanceSquared = 25.0;
            MultiObjectTracker tracker(config);
            tracker.processFrame(0, {{0, 0}});
            const auto distant = tracker.processFrame(1, {{100, 0}});
            require(distant.associationExecuted && distant.matches.empty(), "Tracker must apply gate before correction");
            require(distant.records.size() == 2 && tracker.activeTrackCount() == 2, "Unmatched detection births a new track");
            const auto tracks = tracker.activeTrackSnapshot();
            require(tracks[0].id == 0 && tracks[0].history.size() == 1 && tracks[0].missedFrames == 1 &&
                    tracks[1].id == 1 && tracks[1].history.size() == 1, "Old track ages without false observation");
            require(tracker.metrics().successfulAssociations == 0 && tracker.metrics().missedAssociations == 1 &&
                    tracker.metrics().predictionSamples == 0, "Forbidden pair contributes no matched metrics");
            const auto reacquired = tracker.processFrame(2, {{0, 0}});
            require(reacquired.matches.size() == 1 && reacquired.matches[0].trackId == 0, "Gated miss preserves old ID for recovery");
        }
    }

    struct Optimum { int count = 0; double cost = 0.0; };

    Optimum exhaustive(const std::vector<Point>& tracks, const std::vector<Point>& detections, double gate) {
        Optimum best;
        std::vector<bool> used(detections.size(), false);
        std::function<void(std::size_t, int, double)> visit = [&](std::size_t row, int count, double cost) {
            if (row == tracks.size()) {
                if (count > best.count || (count == best.count && cost < best.cost)) best = {count, cost};
                return;
            }
            visit(row + 1, count, cost); // Independently enumerate leaving each track unmatched.
            for (std::size_t col = 0; col < detections.size(); ++col) {
                const double dx = tracks[row].x - detections[col].x;
                const double dy = tracks[row].y - detections[col].y;
                const double distance = dx * dx + dy * dy;
                if (used[col] || distance > gate) continue;
                used[col] = true;
                visit(row + 1, count + 1, cost + distance);
                used[col] = false;
            }
        };
        visit(0, 0, 0.0);
        return best;
    }

    void testExhaustive() {
        std::mt19937 random(731);
        int cases = 0;
        for (int n = 0; n <= 4; ++n) for (int m = 0; m <= 4; ++m) {
            for (int repeat = 0; repeat < 8; ++repeat) {
                std::vector<Point> tracks(n), detections(m);
                for (auto* points : {&tracks, &detections}) for (auto& point : *points) {
                    point = {static_cast<double>(static_cast<int>(random() % 9) - 4),
                             static_cast<double>(static_cast<int>(random() % 9) - 4)};
                }
                for (double gate : {0.0, 1.0, 4.0, 10.0, 25.0, 100.0}) {
                    const auto expected = exhaustive(tracks, detections, gate);
                    const auto matches = gatedHungarianAssignment(tracks, detections, gate);
                    require(matches.size() == static_cast<std::size_t>(expected.count),
                            "Exhaustive cardinality mismatch in case " + std::to_string(cases));
                    requireNear(requireValid(matches, tracks, detections, gate), expected.cost,
                                "Exhaustive cost in case " + std::to_string(cases));
                    ++cases;
                }
            }
        }
        require(cases == 1200, "Expected all seeded exhaustive cases");
        std::cout << "Checked " << cases << " gated assignments against exhaustive partial matchings\n";
    }
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected one gating regression name");
        const std::string name = argv[1];
        if (name == "boundaries") testBoundaries();
        else if (name == "empty_rectangular") testEmptyAndRectangular();
        else if (name == "unmatched") testUnmatched();
        else if (name == "cardinality") testCardinality();
        else if (name == "numeric_limits") testNumericLimits();
        else if (name == "invalid_inputs") testInvalidInputs();
        else if (name == "tracker_integration") testTrackerIntegration();
        else if (name == "exhaustive") testExhaustive();
        else throw std::runtime_error("Unknown gating regression: " + name);
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
