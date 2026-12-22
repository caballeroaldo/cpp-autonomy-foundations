#pragma once

#include <vector>

#include "types.hpp"
#include "kdtree.hpp"

struct Association {
    int trackIndex = -1;
    int detectionIndex = -1;
    double squaredDistance = 0.0;
};

Association findBestAssociation(
    Node* kdTree,
    const Point& detection,
    const std::vector<bool>& tracksUsed
);

// Shared contract for tracker association methods. Invalid coordinates or gates
// throw before assignment, including when one input set is empty.
void validateAssociationInputs(const std::vector<Point>& predictedPositions,
                               const std::vector<Point>& detections,
                               double maxAssociationDistanceSquared);

// Inclusive squared-distance gate; nonfinite or negative values never pass.
bool isWithinAssociationGate(double distanceSquared, double maxAssociationDistanceSquared);

std::vector<Association> greedyAssignment(
    const std::vector<Point>& predictedPositions,
    const std::vector<Point>& detections,
    double maxAssociationDistanceSquared
);
