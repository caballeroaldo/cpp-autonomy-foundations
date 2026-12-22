#include <iostream>

#include "tracking_fixture.hpp"

int main(int argc, char** argv) {
    try {
        auto objects = loadCleanFixture(argc, argv);
        requireNear(objects.front().history.front().position.x, 40.0, "First x coordinate");
        requireNear(objects.front().history.front().position.y, 150.0, "First y coordinate");
        requireNear(objects.front().history.back().position.x, 202.0, "Last x coordinate");

        TemporaryDirectory temporary;
        bool rejected = false;
        try {
            loadGroundTruth((temporary.path() / "missing.csv").string());
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "Missing ground truth must throw an error");
        std::cout << "Ground-truth reader checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
}
