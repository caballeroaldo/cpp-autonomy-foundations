#include <iostream>

#include "../tracking/evaluation.hpp"
#include "tracking_fixture.hpp"

int main(int argc, char** argv) {
    try {
        const auto groundTruth = loadCleanFixture(argc, argv);
        const auto complete = evaluateTracking(groundTruth, makeFixtureTracks(groundTruth));
        require(complete.identitySwitches == 0, "Complete tracks: identity switches");
        require(complete.fragmentations == 0, "Complete tracks: fragmentations");
        requireNear(complete.averageTrackContinuity, 10.0, "Complete tracks: continuity");
        requireNear(complete.identityPreservationRate, 1.0, "Complete tracks: preservation");

        const auto gap = evaluateTracking(groundTruth, makeFixtureTracks(groundTruth, true));
        require(gap.identitySwitches == 0, "Gap: identity switches");
        require(gap.fragmentations == 1, "Gap: expected one fragmentation");
        requireNear(gap.averageTrackContinuity, 8.75, "Gap: continuity");
        requireNear(gap.identityPreservationRate, 0.95, "Gap: preservation");

        const auto empty = evaluateTracking(groundTruth, {});
        require(empty.identitySwitches == 0 && empty.fragmentations == 0,
                "No tracks: switches and fragmentations");
        requireNear(empty.averageTrackContinuity, 0.0, "No tracks: continuity");
        requireNear(empty.identityPreservationRate, 0.0, "No tracks: preservation");
        std::cout << "Evaluation checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
