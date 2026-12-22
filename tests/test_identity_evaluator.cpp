#include <iostream>
#include <unordered_map>

#include "../tracking/identity_evaluator.hpp"
#include "tracking_fixture.hpp"

int main(int argc, char** argv) {
    try {
        const auto groundTruth = loadCleanFixture(argc, argv);
        const auto assignments = buildTemporalIdentityAssignments(
            groundTruth, makeFixtureTracks(groundTruth, true));
        require(assignments.size() == 40, "Expected one assignment per ground-truth observation");
        std::unordered_map<int, int> identityMap;
        for (const auto& object : groundTruth) {
            identityMap[object.objectId] = object.objectId;
        }
        for (const auto& assignment : assignments) {
            const bool gap = assignment.objectId == 0 &&
                assignment.frameNumber >= 6 && assignment.frameNumber <= 7;
            require(assignment.trackId == (gap ? -1 : assignment.objectId),
                    "Unexpected identity at frame " + std::to_string(assignment.frameNumber));
        }
        require(countIdentitySwitches(assignments) == 0, "Reacquiring the same ID must not create a switch");
        require(countFragmentations(assignments) == 1, "Expected one fragmentation");
        requireNear(averageTrackContinuity(assignments), 8.75, "Average continuity");
        requireNear(identityPreservationRate(assignments, identityMap), 0.95, "Identity preservation");

        const std::vector<IdentityAssignment> switched{{0, 7, 1}, {0, 8, 2}};
        require(countIdentitySwitches(switched) == 1, "Adjacent identity change must count as a switch");
        std::cout << "Identity evaluator checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
