#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <random>
#include <set>

#include "../tracking/evaluation.hpp"
#include "test_support.hpp"

Track makeTrack(int id, std::initializer_list<std::pair<int, Point>> observations) {
    Track track{};
    track.id = id;
    for (const auto& [frame, point] : observations) track.history.push_back({frame, point, point});
    return track;
}

template <typename Function>
void requireInvalid(Function function, const std::string& message) {
    bool rejected = false;
    try { function(); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, message);
}

void matchingCases() {
    // A nearest-first choice claims track 10 for object 0 and strands object 1.
    const std::vector<GroundTruthObject> objects{{0, {{1, {0, 0}}}}, {1, {{1, {4, 0}}}}};
    const std::vector<Track> tracks{makeTrack(10, {{1, {1, 0}}}), makeTrack(11, {{1, {-2, 0}}})};
    const auto matches = buildTemporalIdentityAssignments(objects, tracks, {3.0});
    require(matches.size() == 2 && matches[0].trackId == 11 && matches[1].trackId == 10,
            "Matching must maximize in-gate cardinality before distance");

    const auto nearest = buildTemporalIdentityAssignments(
        {{0, {{1, {0, 0}}}}, {1, {{1, {10, 0}}}}},
        {makeTrack(10, {{1, {9, 0}}}), makeTrack(11, {{1, {1, 0}}})});
    require(nearest[0].trackId == 11 && nearest[1].trackId == 10,
            "Matching must minimize total squared distance at fixed cardinality");

    for (double distance : {25.0, 25.0001}) {
        const auto boundary = buildTemporalIdentityAssignments(
            {{0, {{0, {0, 0}}}}}, {makeTrack(7, {{0, {distance, 0}}})});
        require(boundary.size() == 1 && boundary[0].trackId == (distance == 25.0 ? 7 : -1),
                "The default distance gate must be inclusive at 25 units");
    }
    const auto exact = buildTemporalIdentityAssignments(
        {{0, {{1, {0, 0}}, {2, {0, 0}}}}},
        {makeTrack(7, {{1, {0, 0}}, {2, {0.0001, 0}}})}, {0.0});
    require(exact[0].trackId == 7 && exact[1].trackId == -1,
            "Zero gate must accept only coincident positions");

    const auto missing = buildTemporalIdentityAssignments(objects, {});
    require(missing.size() == 2 && missing[0].trackId == -1 && missing[1].trackId == -1,
            "No tracks must leave every annotated object explicitly unmatched");
    require(buildTemporalIdentityAssignments({}, tracks).empty(), "No annotations means no assignment records");

    auto reversedObjects = objects;
    auto reversedTracks = tracks;
    std::reverse(reversedObjects.begin(), reversedObjects.end());
    std::reverse(reversedTracks.begin(), reversedTracks.end());
    const auto reversed = buildTemporalIdentityAssignments(reversedObjects, reversedTracks, {3.0});
    for (std::size_t i = 0; i < matches.size(); ++i) {
        require(matches[i].objectId == reversed[i].objectId && matches[i].trackId == reversed[i].trackId,
                "Input container order must not change matching");
    }
    // Tie policy is deterministic after sorting IDs; no preference for past IDs.
    const auto tied = buildTemporalIdentityAssignments(
        {{1, {{1, {0, 0}}}}, {0, {{1, {0, 0}}}}},
        {makeTrack(11, {{1, {0, 0}}}), makeTrack(10, {{1, {0, 0}}})});
    const auto tiedReversed = buildTemporalIdentityAssignments(
        {{0, {{1, {0, 0}}}}, {1, {{1, {0, 0}}}}},
        {makeTrack(10, {{1, {0, 0}}}), makeTrack(11, {{1, {0, 0}}})});
    require(tied[0].trackId == tiedReversed[0].trackId && tied[1].trackId == tiedReversed[1].trackId &&
            tied[0].trackId != tied[1].trackId, "Ties must be reproducible and one-to-one");

    const std::vector<GroundTruthObject> unordered{{0, {{1000000, {4, 0}}, {0, {0, 0}}}}, {1, {}}};
    const auto sparse = buildTemporalIdentityAssignments(unordered,
        {makeTrack(7, {{1000001, {4, 0}}, {1000000, {4, 0}}, {0, {0, 0}}})});
    require(sparse.size() == 2 && sparse[0].frameNumber == 0 && sparse[1].frameNumber == 1000000,
            "Sparse, zero-based, unsorted histories must be matched by actual annotated frames");
    const auto latest = buildIdentityAssignments(unordered, {makeTrack(7, {{1000001, {4, 0}}})});
    require(latest.size() == 1 && latest[0].frameNumber == 1000000 && latest[0].trackId == -1,
            "Latest-result helper must not compare different observation frames");
}

void metricCases() {
    std::vector<IdentityAssignment> history{
        {0, -1, 1}, {0, 7, 2}, {0, 7, 3}, {0, -1, 4}, {0, 8, 5}, {0, 8, 6}, {0, -1, 7}};
    std::reverse(history.begin(), history.end());
    require(countIdentitySwitches(history) == 1, "Identity change after a gap must count as a switch");
    require(countFragmentations(history) == 1, "Only a reacquired interior unmatched interval fragments");
    requireNear(averageTrackContinuity(history), 2.0, "Same-ID consecutive continuity");
    requireNear(identityPreservationRate(history), 2.0 / 7.0, "Preservation includes all missed observations");

    const std::vector<IdentityAssignment> same{{0, 7, 1}, {0, -1, 2}, {0, 7, 3}};
    require(countIdentitySwitches(same) == 0 && countFragmentations(same) == 1,
            "Reacquiring the same ID fragments without switching");
    const std::vector<IdentityAssignment> changed{{0, 7, 1}, {0, 8, 2}, {0, 8, 3}};
    requireNear(averageTrackContinuity(changed), 2.0, "Identity switches must split continuous runs");
    require(countFragmentations(changed) == 0, "An immediate switch is not a fragmentation");

    const std::vector<IdentityAssignment> sparse{{0, 7, 0}, {0, 8, 1000000}, {1, -1, 0}};
    require(countIdentitySwitches(sparse) == 1 && countFragmentations(sparse) == 0,
            "Unannotated gaps are not missing detections, but changed IDs remain switches");
    requireNear(averageTrackContinuity(sparse), 0.5, "Unannotated gaps break continuity; unmatched objects contribute zero");

    const std::vector<IdentityAssignment> initialError{
        {0, 7, 1}, {0, 8, 2}, {0, 8, 3}, {0, 8, 4}, {0, 8, 5}};
    requireNear(identityPreservationRate(initialError), 0.8, "Best sequence ID must replace first-match anchoring");
    requireNear(identityPreservationRate(initialError, {{0, 7}}), 0.2, "Explicit identity map must be honored");
    // Both objects prefer track 7 independently; only one may own it for the sequence.
    const std::vector<IdentityAssignment> competing{
        {0, 7, 0}, {0, 7, 1}, {0, 7, 2}, {0, 8, 3}, {0, 8, 4},
        {1, 7, 5}, {1, 7, 6}, {1, 7, 7}, {1, 7, 8}};
    requireNear(identityPreservationRate(competing), 6.0 / 9.0, "Sequence identity mapping must maximize one-to-one overlap");
    requireNear(identityPreservationRate({{0, -1, 0}, {1, -1, 0}}), 0.0, "All unmatched preservation");
    requireNear(identityPreservationRate({}), 0.0, "Empty preservation");
    requireNear(averageTrackContinuity({}), 0.0, "Empty continuity");
    require(countIdentitySwitches({}) == 0 && countFragmentations({}) == 0, "Empty counts");

    const auto report = evaluateTracking({{0, {{0, {0, 0}}, {1, {0, 0}}, {2, {0, 0}}}}},
        {makeTrack(7, {{0, {0, 0}}}), makeTrack(8, {{2, {0, 0}}})});
    require(report.identitySwitches == 1 && report.fragmentations == 1,
            "End-to-end report must use gap-aware switch and fragmentation semantics");
    requireNear(report.averageTrackContinuity, 1.0, "End-to-end continuity");
    requireNear(report.identityPreservationRate, 1.0 / 3.0, "End-to-end sequence preservation");
}

void invalidCases() {
    const std::vector<GroundTruthObject> objects{{0, {{1, {0, 0}}}}};
    const auto track = makeTrack(7, {{1, {0, 0}}});
    for (double gate : {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        requireInvalid([&] { buildTemporalIdentityAssignments(objects, {track}, {gate}); }, "Invalid gate must throw");
    }
    requireInvalid([&] { buildTemporalIdentityAssignments({objects[0], objects[0]}, {track}); }, "Duplicate object ID");
    requireInvalid([&] { buildTemporalIdentityAssignments(objects, {track, track}); }, "Duplicate track ID");
    requireInvalid([&] { buildTemporalIdentityAssignments({{0, {{1, {0, 0}}, {1, {1, 0}}}}}, {track}); }, "Duplicate GT frame");
    requireInvalid([&] { buildTemporalIdentityAssignments(objects, {makeTrack(7, {{1, {0, 0}}, {1, {1, 0}}})}); }, "Duplicate track frame");
    requireInvalid([&] { buildTemporalIdentityAssignments({{-1, {{1, {0, 0}}}}}, {track}); }, "Negative object ID");
    requireInvalid([&] { buildTemporalIdentityAssignments(objects, {makeTrack(-1, {{1, {0, 0}}})}); }, "Sentinel track ID");
    requireInvalid([&] { buildTemporalIdentityAssignments({{0, {{-1, {0, 0}}}}}, {track}); }, "Negative frame");
    requireInvalid([&] { buildTemporalIdentityAssignments({{0, {{1, {std::numeric_limits<double>::quiet_NaN(), 0}}}}}, {track}); }, "Nonfinite position");
    requireInvalid([&] { countIdentitySwitches({{0, 7, 1}, {0, 8, 1}}); }, "Duplicate object/frame assignment");
    requireInvalid([&] { countFragmentations({{0, 7, 1}, {1, 7, 1}}); }, "Nonunique per-frame track assignment");
    requireInvalid([&] { averageTrackContinuity({{0, -2, 1}}); }, "Invalid unmatched sentinel");
    requireInvalid([&] { identityPreservationRate({{0, -1, 1}}, {{0, -1}}); }, "Unmatched sentinel is not a preserved ID");
    requireInvalid([&] { identityPreservationRate({{0, 7, 1}, {1, 8, 1}}, {{0, 7}, {1, 7}}); }, "Nonunique explicit sequence map");
}

void generatedMatchingCases() {
    std::mt19937 random(73);
    int cases = 0;
    for (int objectCount = 0; objectCount <= 3; ++objectCount) {
        for (int trackCount = 0; trackCount <= 3; ++trackCount) {
            for (int trial = 0; trial < 6; ++trial) {
                const double gate = trial % 3 == 0 ? 0.0 : trial % 3 == 1 ? 2.5 : 8.0;
                std::vector<GroundTruthObject> objects;
                std::vector<Track> tracks;
                for (int i = 0; i < objectCount; ++i) {
                    objects.push_back({i, {{0, {(random() % 40) / 4.0, (random() % 40) / 4.0}}}});
                }
                for (int i = 0; i < trackCount; ++i) {
                    tracks.push_back(makeTrack(i, {{0, {(random() % 40) / 4.0, (random() % 40) / 4.0}}}));
                }
                int bestCount = -1;
                double bestCost = std::numeric_limits<double>::infinity();
                std::set<int> used;
                std::function<void(int, int, double)> visit = [&](int row, int count, double cost) {
                    if (row == objectCount) {
                        if (count > bestCount || (count == bestCount && cost < bestCost)) {
                            bestCount = count;
                            bestCost = cost;
                        }
                        return;
                    }
                    visit(row + 1, count, cost);
                    for (int col = 0; col < trackCount; ++col) {
                        const auto a = objects[row].history[0].position;
                        const auto b = tracks[col].history[0].position;
                        const double squared = (a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y);
                        if (used.count(col) || squared > gate * gate) continue;
                        used.insert(col);
                        visit(row + 1, count + 1, cost + squared);
                        used.erase(col);
                    }
                };
                visit(0, 0, 0.0);
                const auto assignments = buildTemporalIdentityAssignments(objects, tracks, {gate});
                require(assignments.size() == objects.size(), "Generated assignment count");
                used.clear();
                int actualCount = 0;
                double actualCost = 0.0;
                for (const auto& assignment : assignments) {
                    if (assignment.trackId == -1) continue;
                    require(assignment.trackId >= 0 && assignment.trackId < trackCount &&
                            used.insert(assignment.trackId).second, "Generated track match must be unique and valid");
                    const auto a = objects[assignment.objectId].history[0].position;
                    const auto b = tracks[assignment.trackId].history[0].position;
                    const double squared = (a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y);
                    require(squared <= gate * gate, "Generated match must satisfy gate");
                    actualCost += squared;
                    ++actualCount;
                }
                require(actualCount == bestCount, "Generated matching must have maximum cardinality");
                requireNear(actualCost, bestCost, "Generated matching must have minimum squared cost");
                ++cases;
            }
        }
    }
    std::cout << "Passed " << cases << " gated matching cases against exhaustive search.\n";
}

void generatedPreservationCases() {
    std::mt19937 random(91);
    for (int trial = 0; trial < 100; ++trial) {
        std::vector<IdentityAssignment> assignments;
        int overlaps[3][3]{};
        for (int frame = 0; frame < 6; ++frame) {
            std::vector<int> ids{0, 1, 2};
            std::shuffle(ids.begin(), ids.end(), random);
            for (int object = 0; object < 3; ++object) {
                const int track = random() % 3 == 0 ? -1 : ids[object];
                assignments.push_back({object, track, frame});
                if (track != -1) ++overlaps[object][track];
            }
        }
        std::vector<int> permutation{0, 1, 2};
        int best = 0;
        do {
            int count = 0;
            for (int object = 0; object < 3; ++object) count += overlaps[object][permutation[object]];
            best = std::max(best, count);
        } while (std::next_permutation(permutation.begin(), permutation.end()));
        requireNear(identityPreservationRate(assignments), best / 18.0, "Generated global identity overlap optimum");
    }
    std::cout << "Passed 100 sequence identity cases against exhaustive search.\n";
}

int main() {
    try {
        matchingCases();
        metricCases();
        invalidCases();
        generatedMatchingCases();
        generatedPreservationCases();
        std::cout << "Evaluation semantic checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
