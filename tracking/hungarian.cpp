#include "hungarian.hpp"
#include "association.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

    struct ZeroState {
        int row = -1;
        int col = -1;
    };

    struct CoverState {
        std::vector<bool> coveredRows;
        std::vector<bool> coveredColumns;
    };

    struct HungarianState {
        CostMatrix matrix;
        std::vector<ZeroState> starredZeros;
        std::vector<ZeroState> primedZeros;
        CoverState cover;
    };

    struct PathNode {
        int row;
        int col;
    };

    struct AugmentingPath {
        std::vector<PathNode> coordinates;
    };

    //--------------------------------------------------
    // Matrix Reduction
    //--------------------------------------------------

    void reduceRows(CostMatrix& matrix) {
        for (auto& row : matrix.costs) {
            if (row.empty())
                continue;

            double minimum = *std::min_element(
                row.begin(),
                row.end());

            for (double& value : row) {
                value -= minimum;
            }
        }
    }

    void reduceColumns(CostMatrix& matrix) {
        if (matrix.costs.empty())
            return;

        std::size_t rows = matrix.costs.size();
        std::size_t cols = matrix.costs[0].size();

        for (std::size_t col = 0; col < cols; ++col) {
            double minimum = matrix.costs[0][col];

            for (std::size_t row = 1; row < rows; ++row) {
                minimum = std::min(
                    minimum,
                    matrix.costs[row][col]);
            }

            for (std::size_t row = 0; row < rows; ++row) {
                matrix.costs[row][col] -= minimum;
            }
        }
    }

    //--------------------------------------------------
    // Zero Initialization
    //--------------------------------------------------

    std::vector<ZeroState> createInitialStarredZeros(const CostMatrix& matrix) {
        constexpr double EPSILON = 1e-9;
        std::vector<ZeroState> assignments;

        if (matrix.costs.empty()) {
            return assignments;
        }

        std::vector<bool> usedRows(matrix.costs.size(), false);
        std::vector<bool> usedCols(matrix.costs[0].size(), false);

        for (std::size_t row = 0; row < matrix.costs.size(); ++row) {
            for (std::size_t col = 0; col < matrix.costs[row].size(); ++col) {
                if (usedRows[row] || usedCols[col]) {
                    continue;
                }

                if (std::abs(matrix.costs[row][col]) < EPSILON) {
                    ZeroState zero;
                    zero.row = static_cast<int>(row);
                    zero.col = static_cast<int>(col);

                    assignments.push_back(zero);

                    usedRows[row] = true;
                    usedCols[col] = true;

                    break;
                }
            }
        }
        return assignments;
    }

    //--------------------------------------------------
    // Cover Computation
    //--------------------------------------------------

    void initializeCover(HungarianState& state) {
        state.cover.coveredRows.assign(state.matrix.costs.size(), false);

        state.cover.coveredColumns.assign(state.matrix.costs[0].size(), false);

        for (const auto& zero : state.starredZeros) {
            state.cover.coveredColumns[zero.col] = true;
        }
    }

    bool allColumnsCovered(const HungarianState& state) {
        for (bool covered : state.cover.coveredColumns) {
            if (!covered) {
                return false;
            }
        }

        return true;
    }

    //--------------------------------------------------
    // Matrix Adjustment
    //--------------------------------------------------

    double findMinimumUncoveredValue(HungarianState& state) {
        double minimum = std::numeric_limits<double>::max();

        for (std::size_t row = 0; row < state.matrix.costs.size(); ++row) {
            if (state.cover.coveredRows[row]) {
                continue;
            }

            for (std::size_t col = 0; col < state.matrix.costs[row].size(); ++col) {
                if (state.cover.coveredColumns[col]) {
                    continue;
                }
                
                bool starred = false;

                for (const auto& current : state.starredZeros) {
                    if (current.row == static_cast<int>(row) && current.col == static_cast<int>(col)) {
                        starred = true;
                        break;
                    }
                }

                if (starred) {
                    continue;
                }

                bool primed = false;

                for (const auto& current : state.primedZeros) {
                    if (current.row == static_cast<int>(row) && current.col == static_cast<int>(col)) {
                        primed = true;
                        break;
                    }
                }

                if (primed) {
                    continue;
                }

                minimum = std::min(minimum, state.matrix.costs[row][col]);
            }
        }
        return minimum;
    }

    void adjustMatrix(CostMatrix& matrix, const CoverState& cover, double minimum) {
        for (std::size_t row = 0; row < matrix.costs.size(); ++row) {
            for (std::size_t col = 0; col < matrix.costs[row].size(); ++col) {
                bool rowCovered = cover.coveredRows[row];
                bool colCovered = cover.coveredColumns[col];

                if (!rowCovered && !colCovered) {
                    matrix.costs[row][col] -= minimum;
                }
                else if (rowCovered && colCovered) {
                    matrix.costs[row][col] += minimum;
                }
            }
        }
    }

    //--------------------------------------------------
    // Uncovered Zero Search
    //--------------------------------------------------

    bool findUncoveredZero(const HungarianState& state, ZeroState& zero) {
        constexpr double EPSILON = 1e-9;

        for (std::size_t row = 0; row < state.matrix.costs.size(); ++row) {
            if (state.cover.coveredRows[row])
                continue;

            for (std::size_t col = 0; col < state.matrix.costs[row].size(); ++col) {
                if (state.cover.coveredColumns[col])
                    continue;

                if (std::abs(state.matrix.costs[row][col]) < EPSILON) {
                    bool starred = false;

                    for (const auto& current : state.starredZeros) {
                        if (current.row == static_cast<int>(row) && current.col == static_cast<int>(col)) {
                            starred = true;
                            break;
                        }
                    }

                    if (starred) {
                        continue;
                    }

                    bool primed = false;

                    for (const auto& current : state.primedZeros) {
                        if (current.row == static_cast<int>(row) && current.col == static_cast<int>(col)) {
                            primed = true;
                            break;
                        }
                    }

                    if (primed) {
                        continue;
                    }

                    zero.row = static_cast<int>(row);
                    zero.col = static_cast<int>(col);

                    return true;
                }
            }
        }

        return false;
    }

    void primeZero(HungarianState& state, const ZeroState& zero) {
        state.primedZeros.push_back(zero);
    }

    //--------------------------------------------------
    // Zero Lookup
    //--------------------------------------------------
    // Container membership is the only source of star/prime state.
    const ZeroState* findStarInRow(const HungarianState& state, int row) {
        for (const auto& zero : state.starredZeros) {
            if (zero.row == row) {
                return &zero;
            }
        }
        return nullptr;
    }

    bool rowContainsStar(const HungarianState& state, int row) {
        return findStarInRow(state, row) != nullptr;
    }

    const ZeroState* findPrimeInRow(const HungarianState& state, int row) {
        for (const auto& zero : state.primedZeros) {
            if (zero.row == row) {
                return &zero;
            }
        }
        return nullptr;
    }

    const ZeroState* findPrime(const HungarianState& state, int row, int col) {
        for (const auto& zero : state.primedZeros) {
            if (zero.row == row && zero.col == col) {
                return &zero;
            }
        }
        return nullptr;
    }

    const ZeroState* findStarInColumn(const HungarianState& state, int col) {
        for (const auto& zero : state.starredZeros) {
            if (zero.col == col) {
                return &zero;
            }
        }
        return nullptr;
    }


    void clearPrimedZeros(HungarianState& state) {
        state.primedZeros.clear();
    }

    void clearCover(HungarianState& state) {
        std::fill(
            state.cover.coveredRows.begin(),
            state.cover.coveredRows.end(),
            false);

        std::fill(
            state.cover.coveredColumns.begin(),
            state.cover.coveredColumns.end(),
            false);
    }

    void updateCover(HungarianState& state, int row) {
        state.cover.coveredRows[row] = true;

        const ZeroState* star = findStarInRow(state, row);

        if (star != nullptr) {
            state.cover.coveredColumns[star->col] = false;
        }
    }

    //--------------------------------------------------
    // Augmenting Path
    //--------------------------------------------------

    AugmentingPath augmentPath(const HungarianState& state, const ZeroState& startingPrime) {
        AugmentingPath path;
        path.coordinates.push_back({startingPrime.row, startingPrime.col});

        // Build the entire alternating prime/star path before changing any marks.
        // Coordinates remain valid when starredZeros is erased or reallocated.
        while (true) {
            const auto* star = findStarInColumn(state, path.coordinates.back().col);
            if (star == nullptr) {
                break;
            }
            path.coordinates.push_back({star->row, star->col});

            const auto* prime = findPrimeInRow(state, star->row);
            if (prime == nullptr) {
                throw std::logic_error("Hungarian augmenting path is missing a primed zero");
            }
            path.coordinates.push_back({prime->row, prime->col});
        }

        return path;
    }

    void applyAugmentingPath(HungarianState& state, const AugmentingPath& path) {
        // Remove starred zeros on the path.
        for (const auto& node : path.coordinates) {
            auto it = std::remove_if(state.starredZeros.begin(), state.starredZeros.end(),[&](const ZeroState& current) {
                return current.row == node.row && current.col == node.col;
            });
            state.starredZeros.erase(it, state.starredZeros.end());
        }

        // Promote primed zeros to starred zeros.
        for (const auto& node : path.coordinates) {
            auto prime = findPrime(state, node.row, node.col);
            if (prime == nullptr) {
                continue;
            }

            ZeroState star = *prime;

            state.starredZeros.push_back(star);
        }

        // Remove all primed zeros.
        clearPrimedZeros(state);

        // Reset the cover.
        clearCover(state);

        // Reinitialize the cover.
        initializeCover(state);
    }

    //--------------------------------------------------
    // Debug Utilities
    //--------------------------------------------------

    void printCostMatrix(const CostMatrix& matrix, const std::string& title)
    {
        std::cout << "\n==============================\n";
        std::cout << title << "\n";
        std::cout << "==============================\n";

        if (matrix.costs.empty())
        {
            std::cout << "(empty)\n";
            return;
        }

        // Column headers (detections)
        std::cout << std::setw(8) << "";

        for (std::size_t j = 0; j < matrix.costs[0].size(); ++j)
        {
            std::cout << std::setw(10) << ("D" + std::to_string(j));
        }

        std::cout << "\n";

        // Rows (tracks)
        for (std::size_t i = 0; i < matrix.costs.size(); ++i)
        {
            std::cout << std::setw(8)
                    << ("T" + std::to_string(i));

            for (double cost : matrix.costs[i])
            {
                std::cout << std::setw(10)
                        << std::fixed
                        << std::setprecision(2)
                        << cost;
            }

            std::cout << "\n";
        }

        std::cout << "\n";
    }

    void printCoverState(const CoverState& cover) {
        std::cout << "\nCover State\n";
        std::cout << "-----------\n";

        std::cout << "\nCovered Rows\n";

        for (std::size_t i = 0; i < cover.coveredRows.size(); ++i) {
            std::cout
                << "T"
                << i
                << ": "
                << cover.coveredRows[i]
                << "\n";
        }

        std::cout << "\nCovered Columns\n";

        for (std::size_t j = 0; j < cover.coveredColumns.size(); ++j) {
            std::cout
                << "D"
                << j
                << ": "
                << cover.coveredColumns[j]
                << "\n";
        }
    }

    void printAugmentingPath(const AugmentingPath& path) {
        std::cout << "\nAugmenting Path\n";
        std::cout << "----------------\n";
        
        std::cout << path.coordinates.size() << "\n";

        for (std::size_t i = 0; i < path.coordinates.size(); ++i) {
            const auto& node = path.coordinates[i];
            std::cout << "(" << node.row << ", " << node.col << ") "
                      << (i % 2 == 0 ? "[PRIME]" : "[STAR]") << "\n";
        }
    }
}

//--------------------------------------------------
// Cost Matrix
//--------------------------------------------------

CostMatrix buildCostMatrix(const std::vector<Point>& predictedPositions, const std::vector<Point>& detections) {
    CostMatrix matrix;

    std::size_t trackCount = predictedPositions.size();
    std::size_t detectionCount = detections.size();

    matrix.originalTrackCount = trackCount;
    matrix.originalDetectionCount = detectionCount;

    std::size_t dimension = std::max(trackCount, detectionCount);

    constexpr double DUMMY_COST = 1e12;

    matrix.costs.assign(dimension, std::vector<double>(dimension,DUMMY_COST));

    for (std::size_t i = 0; i < trackCount; i++) {
        for (std::size_t j = 0; j < detectionCount; j++) {
            matrix.costs[i][j] = squaredDistance(predictedPositions[i],detections[j]);
        }
    }

    return matrix;
}

//--------------------------------------------------
// Hungarian Solver
//--------------------------------------------------

std::vector<Association> gatedHungarianAssignment(
    const std::vector<Point>& predictedPositions,
    const std::vector<Point>& detections,
    double maxAssociationDistanceSquared) {
    validateAssociationInputs(predictedPositions, detections, maxAssociationDistanceSquared);
    const auto trackCount = predictedPositions.size();
    const auto detectionCount = detections.size();
    if (trackCount == 0 || detectionCount == 0) return {};
    if (trackCount > static_cast<std::size_t>(std::numeric_limits<int>::max()) - detectionCount) {
        throw std::length_error("Gated assignment matrix exceeds supported indices");
    }

    // Scale by the largest permitted cost rather than the gate: a very large
    // gate must not unnecessarily collapse ordinary costs below solver tolerance.
    double scale = 0.0;
    bool hasValidPair = false;
    for (const auto& prediction : predictedPositions) {
        for (const auto& detection : detections) {
            const double distance = squaredDistance(prediction, detection);
            if (isWithinAssociationGate(distance, maxAssociationDistanceSquared)) {
                hasValidPair = true;
                scale = std::max(scale, distance);
            }
        }
    }
    if (!hasValidPair) return {};

    const double unmatchedCost = static_cast<double>(std::min(trackCount, detectionCount)) + 1.0;
    CostMatrix matrix;
    matrix.originalTrackCount = trackCount;
    matrix.originalDetectionCount = detectionCount;
    matrix.costs.assign(trackCount + detectionCount,
                        std::vector<double>(trackCount + detectionCount, 0.0));
    for (std::size_t row = 0; row < trackCount; ++row) {
        // One dummy column per track permits any number of unmatched tracks.
        // Dummy rows absorb unused detections at zero cost. Valid costs sum to
        // at most min(trackCount, detectionCount), so one extra match always wins.
        std::fill(matrix.costs[row].begin(), matrix.costs[row].end(), unmatchedCost);
        for (std::size_t col = 0; col < detectionCount; ++col) {
            const double distance = squaredDistance(predictedPositions[row], detections[col]);
            matrix.costs[row][col] = isWithinAssociationGate(distance, maxAssociationDistanceSquared)
                ? (scale > 0.0 ? distance / scale : 0.0) : 2.0 * unmatchedCost;
        }
    }
    auto assignments = hungarianAssignment(std::move(matrix));
    for (auto& assignment : assignments) {
        const double distance = squaredDistance(predictedPositions[assignment.trackIndex],
                                                detections[assignment.detectionIndex]);
        if (!isWithinAssociationGate(distance, maxAssociationDistanceSquared)) {
            throw std::logic_error("Gated Hungarian assignment selected a forbidden pair");
        }
        assignment.squaredDistance = distance;
    }
    return assignments;
}

std::vector<Association> hungarianAssignment(CostMatrix matrix) {
    // No real pair can be formed, including matrices padded for one empty side.
    if (matrix.costs.empty() || matrix.originalTrackCount == 0 ||
        matrix.originalDetectionCount == 0) {
        return {};
    }

    HungarianState state;
    state.matrix = std::move(matrix);

    #ifdef HUNGARIAN_DEBUG
    printCostMatrix(state.matrix, "Original Matrix");
    #endif

    reduceRows(state.matrix);
    reduceColumns(state.matrix);

    #ifdef HUNGARIAN_DEBUG
    printCostMatrix(state.matrix, "Reduced Matrix");
    #endif
    
    state.starredZeros = createInitialStarredZeros(state.matrix);
    
    initializeCover(state);

    int iteration = 0;

    

    while(true) {
        #ifdef HUNGARIAN_DEBUG
        std::cout << "Iteration " << iteration << "\n";
        #endif
        if (++iteration > 1000) {
            throw std::runtime_error("Hungarian algorithm exceeded iteration limit");
        }

        std::size_t coveredCount = 0;

        for (bool covered : state.cover.coveredColumns) {
            if (covered) {
                coveredCount++;
            }
        }
        #ifdef HUNGARIAN_DEBUG
        std::cout << "Covered columns: " << coveredCount << " / " << state.cover.coveredColumns.size() <<  "\n";

        
        printCoverState(state.cover);

        std::cout << "Columns covered: "
                  << allColumnsCovered(state)
                  << "\n";
        #endif


        if (allColumnsCovered(state)) {
            if (state.starredZeros.size() != state.matrix.costs.size()) {
                #ifdef HUNGARIAN_DEBUG
                std::cout << "\n===== Hungarian Failure =====\n";
                std::cout << "Original Tracks: "
                        << state.matrix.originalTrackCount << "\n";

                std::cout << "Original Detections: "
                        << state.matrix.originalDetectionCount << "\n";

                std::cout << "Matrix Dimension: "
                        << state.matrix.costs.size() << "\n";

                std::cout << "Starred Zeros: "
                        << state.starredZeros.size() << "\n";
                std::cout << "\nStarred Zeros:\n";

                for (const auto& zero : state.starredZeros) {
                    std::cout
                        << "("
                        << zero.row
                        << ", "
                        << zero.col
                        << ")\n";
                }
                #endif
                throw std::runtime_error ("Hungarian assignment incomplete.\n");
            }
            std::vector<Association> associations;
            for (const auto& zero : state.starredZeros) {
                if (static_cast<std::size_t>(zero.row) >= state.matrix.originalTrackCount) {
                    continue;
                }

                if (static_cast<std::size_t>(zero.col) >= state.matrix.originalDetectionCount) {
                    continue;
                }

                Association association;
                association.trackIndex = zero.row;
                association.detectionIndex = zero.col;

                association.squaredDistance = 0.0;
                associations.push_back(association);
            }
            return associations;
        }

        ZeroState uncoveredZero;

        bool foundUncovered = findUncoveredZero(state, uncoveredZero);
        
        if (foundUncovered) {
            // std::cout << "Zero at (" << uncoveredZero.row << ", " << uncoveredZero.col << ")\n";
            primeZero(state, uncoveredZero);
            // std::cout << "Primed zero\n";

            // std::cout << "Checking for starred zero in row" << uncoveredZero.row << "\n";
            if (rowContainsStar(state, uncoveredZero.row)){
                // std::cout << "Row contains a starred zero\n";
                updateCover(state, uncoveredZero.row);
                #ifdef HUNGARIAN_DEBUG
                printCoverState(state.cover);
                #endif
            }
            else {
                #ifdef HUNGARIAN_DEBUG
                std::cout << "Building augmenting path\n";
                #endif
                AugmentingPath path = augmentPath(state, state.primedZeros.back());
                
                #ifdef HUNGARIAN_DEBUG
                printAugmentingPath(path);
                #endif

                applyAugmentingPath(state, path);
            }
        } else {
            double minimum = findMinimumUncoveredValue(state);
            #ifdef HUNGARIAN_DEBUG
            std::cout << "Adjusting matrix by " << minimum << "\n";
            #endif
            adjustMatrix(state.matrix, state.cover, minimum);
            
            #ifdef HUNGARIAN_DEBUG
            printCostMatrix(state.matrix, "Adjusted Matrix");
            #endif
        }
    }

    return {};
}
