#pragma once

#include "test_support.hpp"
#include "../tracking/ground_truth_reader.hpp"

inline std::vector<GroundTruthObject> loadCleanFixture(int argc, char** argv) {
    const std::filesystem::path path = argc > 1 ? argv[1] :
        std::filesystem::path(TEST_FIXTURE_DIRECTORY) / "ground_truth_tracks.csv";
    auto objects = loadGroundTruth(path.string());
    require(objects.size() == 4, "Clean fixture must contain four objects");
    for (std::size_t i = 0; i < objects.size(); ++i) {
        require(objects[i].objectId == static_cast<int>(i), "Unexpected fixture object ID");
        require(objects[i].history.size() == 10, "Each fixture object must have ten observations");
        for (std::size_t frame = 0; frame < 10; ++frame) {
            require(objects[i].history[frame].frameNumber == static_cast<int>(frame + 1),
                    "Fixture observations must cover frames 1 through 10");
        }
    }
    return objects;
}

inline std::vector<Track> makeFixtureTracks(
    const std::vector<GroundTruthObject>& groundTruth, bool withGap = false) {
    std::vector<Track> tracks;
    for (const auto& object : groundTruth) {
        Track track{};
        track.id = object.objectId;
        for (const auto& observation : object.history) {
            if (withGap && object.objectId == 0 &&
                observation.frameNumber >= 6 && observation.frameNumber <= 7) {
                continue;
            }
            Point position{observation.position.x - 1, observation.position.y - 1};
            track.history.push_back({observation.frameNumber, position, position});
        }
        tracks.push_back(track);
    }
    return tracks;
}
