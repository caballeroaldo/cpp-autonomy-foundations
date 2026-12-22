#include <iostream>
#include <set>
#include <string>

#include "../tracking/evaluation.hpp"
#include "../tracking/hungarian.hpp"
#include "../tracking/identity_evaluator.hpp"
#include "test_support.hpp"

void testHungarianGeometry() {
    const std::vector<Point> tracks{{15, 13}, {23, 22}, {26, 28}};
    const std::vector<Point> detections{{9, 18}, {11, 0}, {7, 7}};
    const auto matrix = buildCostMatrix(tracks, detections);
    const auto assignments = hungarianAssignment(matrix);
    require(assignments.size() == 3, "Expected three assignments");
    std::set<int> usedTracks;
    std::set<int> usedDetections;
    double cost = 0.0;
    for (const auto& assignment : assignments) {
        require(assignment.trackIndex >= 0 && assignment.trackIndex < 3 &&
                assignment.detectionIndex >= 0 && assignment.detectionIndex < 3,
                "Assignment index out of bounds");
        require(usedTracks.insert(assignment.trackIndex).second &&
                usedDetections.insert(assignment.detectionIndex).second,
                "Assignments must be one-to-one");
        cost += matrix.costs[assignment.trackIndex][assignment.detectionIndex];
    }
    // Minimum over all six permutations: (1, 2, 0).
    requireNear(cost, 1055.0, "Geometric assignment optimum");
}

void testHungarianEmpty() {
    require(hungarianAssignment(CostMatrix{}).empty(),
            "Default empty matrix must produce no assignments");
    require(hungarianAssignment(buildCostMatrix({}, {})).empty(),
            "Empty inputs must produce no assignments");
    require(hungarianAssignment(buildCostMatrix({}, {{1, 2}, {3, 4}})).empty(),
            "Detections without tracks must produce no assignments");
    require(hungarianAssignment(buildCostMatrix({{1, 2}, {3, 4}}, {})).empty(),
            "Tracks without detections must produce no assignments");
}

void testIdentityUniqueness() {
    GroundTruthObject first{0, {{1, {0, 0}}}};
    GroundTruthObject second{1, {{1, {2, 0}}}};
    Track track{};
    track.id = 7;
    track.history.push_back({1, {1, 0}, {1, 0}});
    const auto assignments = buildTemporalIdentityAssignments({first, second}, {track});
    require(assignments.size() == 2, "Expected two ground-truth assignment records");
    int matched = 0;
    for (const auto& assignment : assignments) {
        require(assignment.trackId == -1 || assignment.trackId == 7, "Unexpected track ID");
        matched += assignment.trackId != -1;
    }
    // Either object may win this tie, but both cannot claim the same track.
    require(matched == 1, "One track must match exactly one of two nearby objects");
}

void testEvaluationUniqueness() {
    GroundTruthObject first{0, {{1, {0, 0}}}};
    GroundTruthObject second{1, {{1, {2, 0}}}};
    Track track{};
    track.id = 7;
    track.history.push_back({1, {1, 0}, {1, 0}});
    const auto report = evaluateTracking({first, second}, {track});
    require(report.identityPreservationRate >= 0.0 && report.identityPreservationRate <= 0.5,
            "One track for two objects must not receive more than 50% preservation");
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected one regression case name");
        const std::string name = argv[1];
        if (name == "hungarian_geometry") testHungarianGeometry();
        else if (name == "hungarian_empty") testHungarianEmpty();
        else if (name == "identity_uniqueness") testIdentityUniqueness();
        else if (name == "evaluation_uniqueness") testEvaluationUniqueness();
        else throw std::runtime_error("Unknown regression: " + name);
        std::cout << "PASSED: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
