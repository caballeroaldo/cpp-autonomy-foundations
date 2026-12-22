#pragma once

#include <vector>
#include "types.hpp"
#include "association.hpp"

struct CostMatrix
{
    std::vector<std::vector<double>> costs;

    std::size_t originalTrackCount = 0;
    std::size_t originalDetectionCount = 0;
};

//--------------------------------------------------
// Cost Matrix
//--------------------------------------------------

CostMatrix buildCostMatrix(
    const std::vector<Point>& predictedPositions,
    const std::vector<Point>& detections);

// Tracker policy: shared inclusive gate, maximum valid match cardinality, then
// minimum squared distance. Both sides may remain unmatched, even for square
// inputs. Returned distances use the original coordinate units, not solver costs.
std::vector<Association> gatedHungarianAssignment(
    const std::vector<Point>& predictedPositions,
    const std::vector<Point>& detections,
    double maxAssociationDistanceSquared);

//--------------------------------------------------
// Hungarian Solver
//--------------------------------------------------

// Returns no assignments when either input set is empty.
std::vector<Association> hungarianAssignment(
    CostMatrix matrix);
