#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <random>
#include <iostream>
#include <string>
#include <vector>

#include "../tracking/hungarian.hpp"
#include "../tracking/association.hpp"

struct HungarianTestCase
{
    std::string name;
    CostMatrix matrix;
    std::vector<Association> expected;
};

bool runTest(const HungarianTestCase& test, bool verbose = true)
{
    if (verbose) {
        std::cout << "\n========================================\n";
        std::cout << test.name << "\n";
        std::cout << "========================================\n";

    }

    std::vector<Association> result;
    try {
        result = hungarianAssignment(test.matrix);
    } catch (const std::exception& e) {
        std::cout << "\nException:\n";
        std::cout << e.what() << "\n";
        return false;
    }

    // Check validity and global cost even when no exact mapping is prescribed.
    bool passed = result.size() == std::min(test.matrix.originalTrackCount,
                                           test.matrix.originalDetectionCount);
    std::vector<bool> usedTracks(test.matrix.originalTrackCount, false);
    std::vector<bool> usedDetections(test.matrix.originalDetectionCount, false);
    double actualCost = 0.0;
    for (const auto& assignment : result) {
        if (assignment.trackIndex < 0 || assignment.detectionIndex < 0 ||
            static_cast<std::size_t>(assignment.trackIndex) >= usedTracks.size() ||
            static_cast<std::size_t>(assignment.detectionIndex) >= usedDetections.size()) {
            passed = false;
            continue;
        }
        if (usedTracks[assignment.trackIndex] || usedDetections[assignment.detectionIndex]) {
            passed = false;
        }
        usedTracks[assignment.trackIndex] = true;
        usedDetections[assignment.detectionIndex] = true;
        actualCost += test.matrix.costs[assignment.trackIndex][assignment.detectionIndex];
    }

    // Independent exhaustive oracle; these fixtures contain at most seven rows.
    std::vector<int> columns(test.matrix.costs.size());
    std::iota(columns.begin(), columns.end(), 0);
    double optimalCost = std::numeric_limits<double>::max();
    do {
        double cost = 0.0;
        for (std::size_t row = 0; row < test.matrix.originalTrackCount; ++row) {
            if (static_cast<std::size_t>(columns[row]) < test.matrix.originalDetectionCount) {
                cost += test.matrix.costs[row][columns[row]];
            }
        }
        optimalCost = std::min(optimalCost, cost);
    } while (std::next_permutation(columns.begin(), columns.end()));
    passed = passed && std::abs(actualCost - optimalCost) < 1e-6;
    if (verbose || !passed) {
        std::cout << "Assignment cost: " << actualCost << ", optimum: " << optimalCost << "\n";
    }

    if (!test.expected.empty()) {
        auto byTrack = [](const Association& first, const Association& second) {
            return first.trackIndex < second.trackIndex;
        };
        auto expected = test.expected;
        std::sort(result.begin(), result.end(), byTrack);
        std::sort(expected.begin(), expected.end(), byTrack);
        if (result.size() != expected.size()) {
            passed = false;
        } else {
            for (std::size_t i = 0; i < result.size(); ++i) {
                if (result[i].trackIndex != expected[i].trackIndex ||
                    result[i].detectionIndex != expected[i].detectionIndex) {
                    passed = false;
                }
            }
        }
    }

    if (verbose || !passed) {
        std::cout << "\nExpected:\n";

        for (const auto& assignment : test.expected)
        {
            std::cout
                << "Track "
                << assignment.trackIndex
                << " -> Detection "
                << assignment.detectionIndex
                << "\n";
        }

        std::cout << "\nResult:\n";

        for (const auto& assignment : result)
        {
            std::cout
                << "Track "
                << assignment.trackIndex
                << " -> Detection "
                << assignment.detectionIndex
                << "\n";
        }

        std::cout << "\n";

        if (passed)
            std::cout << "PASSED\n";
        else
            std::cout << "FAILED\n";

    }

    return passed;
}

HungarianTestCase makeBasic3x3Test()
{
    HungarianTestCase test;

    test.name = "Basic 3x3";

    test.matrix.costs =
    {
        {4,1,3},
        {2,0,5},
        {3,2,2}
    };
    test.matrix.originalTrackCount = test.matrix.costs.size();

    test.matrix.originalDetectionCount = test.matrix.costs[0].size();

    test.expected =
    {
        {0,1},
        {1,0},
        {2,2}
    };

    return test;
}

HungarianTestCase makeIdentityTest()
{
    HungarianTestCase test;

    test.name = "Identity Matrix";

    test.matrix.costs =
    {
        {0,5,5},
        {5,0,5},
        {5,5,0}
    };

    test.matrix.originalTrackCount = test.matrix.costs.size();

    test.matrix.originalDetectionCount = test.matrix.costs[0].size();    

    test.expected =
    {
        {0,0},
        {1,1},
        {2,2}
    };

    return test;
}

HungarianTestCase makeDiagonalTest()
{
    HungarianTestCase test;

    test.name = "Diagonal Minimum";

    test.matrix.costs =
    {
        {1,2,3},
        {2,1,3},
        {3,2,1}
    };

    test.matrix.originalTrackCount = test.matrix.costs.size();

    test.matrix.originalDetectionCount = test.matrix.costs[0].size();

    test.expected =
    {
        {0,0},
        {1,1},
        {2,2}
    };

    return test;
}

HungarianTestCase makeBenchmark4x4Test()
{
    HungarianTestCase test;

    test.name = "Classic 4x4";

    test.matrix.costs =
    {
        {9,2,7,8},
        {6,4,3,7},
        {5,8,1,8},
        {7,6,9,4}
    };

    test.matrix.originalTrackCount = test.matrix.costs.size();

    test.matrix.originalDetectionCount = test.matrix.costs[0].size();

    test.expected =
    {
        {0,1},
        {1,0},
        {2,2},
        {3,3}
    };

    return test;
}

HungarianTestCase makeFalseDetectionRegressionTest() {
    HungarianTestCase test;

    test.name = "False Detection Regression";

    test.matrix.costs = {
        {12909.8, 18628.3, 12.7564, 13143.0, 6366.1, 26271.2, 44202.4},
        {37601.8, 22181.2, 7047.61, 26482.3, 10.5363, 22104.5, 22605.3},
        {41797.1, 80699.5, 24631.9, 12464.4, 21481.4, 6.24639, 11673.3},
        {85175.9, 88762.3, 43827.2, 44751.5, 23378.3, 11865.5, 0.409285},
        {10187.7, 62048.8, 12081.2, 13.8817, 24997.4, 11948.8, 42957.8},
        {167957.0, 122900.0, 96130.0, 116450.0, 54557.0, 60125.0, 18824.0},
        {1e12, 1e12, 1e12, 1e12, 1e12, 1e12, 1e12}
    };

    test.matrix.originalTrackCount = 6;
    test.matrix.originalDetectionCount = 7;

    return test;
}

HungarianTestCase makeRectangularTest(bool moreTracks) {
    HungarianTestCase test;
    test.name = moreTracks ? "Three tracks / two detections" : "Two tracks / three detections";
    const std::vector<Point> fewer{{0, 0}, {10, 0}};
    const std::vector<Point> more{{1, 0}, {11, 0}, {30, 0}};
    test.matrix = moreTracks ? buildCostMatrix(more, fewer) : buildCostMatrix(fewer, more);
    return test;
}

bool runGeneratedTests() {
    std::mt19937 random(42);
    int total = 0;
    for (int trackCount = 0; trackCount <= 6; ++trackCount) {
        for (int detectionCount = 0; detectionCount <= 6; ++detectionCount) {
            for (int trial = 0; trial < 12; ++trial) {
                std::vector<Point> tracks(trackCount);
                std::vector<Point> detections(detectionCount);
                for (auto& point : tracks) {
                    point = {(random() % 120) / 4.0, (random() % 120) / 4.0};
                }
                for (auto& point : detections) {
                    point = {(random() % 120) / 4.0, (random() % 120) / 4.0};
                }
                HungarianTestCase test;
                test.name = "Generated " + std::to_string(trackCount) + "x" +
                    std::to_string(detectionCount) + " trial " + std::to_string(trial);
                test.matrix = buildCostMatrix(tracks, detections);
                if (trial % 2 == 0) {
                    for (int row = 0; row < trackCount; ++row) {
                        for (int col = 0; col < detectionCount; ++col) {
                            test.matrix.costs[row][col] = random() % 30;
                        }
                    }
                }
                if (!runTest(test, false)) {
                    std::cerr << "FAILED: " << test.name << " (seed 42)\n";
                    for (const auto& row : test.matrix.costs) {
                        for (double cost : row) std::cerr << cost << ' ';
                        std::cerr << '\n';
                    }
                    return false;
                }
                ++total;
            }
        }
    }
    std::cout << "Passed " << total << " generated cost/geometry cases against exhaustive optima.\n";
    return true;
}

int main()
{
    int passed = 0;
    int total = 0;
    
    ++total;
    passed += runTest(makeBasic3x3Test());

    ++total;
    passed += runTest(makeIdentityTest());

    ++total;
    passed += runTest(makeDiagonalTest());

    ++total;
    passed += runTest(makeBenchmark4x4Test());
    

    ++total;
    passed += runTest(makeFalseDetectionRegressionTest());

    ++total;
    passed += runTest(makeRectangularTest(false));
    ++total;
    passed += runTest(makeRectangularTest(true));

    HungarianTestCase tied;
    tied.name = "Tied rectangular assignment";
    tied.matrix = buildCostMatrix({{0, 0}, {0, 0}}, {{0, 0}, {0, 0}, {0, 0}});
    ++total;
    passed += runTest(tied);

    ++total;
    passed += runGeneratedTests();

    std::cout
        << "\n========================================\n"
        << "Hungarian Assignment Test Summary\n"
        << "========================================\n";

    std::cout
        << "Passed "
        << passed
        << " / "
        << total
        << " tests.\n";

    return (passed == total) ? 0 : 1;
}