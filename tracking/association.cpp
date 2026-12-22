#include "association.hpp"
#include "tracker.hpp"

#include <limits>
#include <cmath>
#include <stdexcept>

void validateAssociationInputs(const std::vector<Point>& predictedPositions,
                               const std::vector<Point>& detections,
                               double maxAssociationDistanceSquared) {
    if (!std::isfinite(maxAssociationDistanceSquared) || maxAssociationDistanceSquared < 0.0) {
        throw std::invalid_argument("Association gate must be finite and nonnegative");
    }
    for (const auto* points : {&predictedPositions, &detections}) {
        if (points->size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            throw std::length_error("Too many points for association indices");
        }
        for (const auto& point : *points) {
            if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
                throw std::invalid_argument("Association coordinates must be finite");
            }
        }
    }
}

bool isWithinAssociationGate(double distanceSquared, double maxAssociationDistanceSquared) {
    return std::isfinite(distanceSquared) && distanceSquared >= 0.0 &&
           std::isfinite(maxAssociationDistanceSquared) && maxAssociationDistanceSquared >= 0.0 &&
           distanceSquared <= maxAssociationDistanceSquared;
}

Association findBestAssociation(Node* kdTree, const Point& detection, const std::vector<bool>& trackUsed) {
    Association result;
    result.trackIndex = -1;
    result.squaredDistance = std::numeric_limits<double>::max();

    if (kdTree == nullptr) {
        return result;
    }

    KDItem nearest = findBestUnusedTrack(kdTree, detection, trackUsed);

    result.trackIndex = nearest.trackIndex;

    if (nearest.trackIndex != -1) {
        result.squaredDistance = squaredDistance(detection, nearest.point);
    }

    return result;

}

std::vector<Association> greedyAssignment(const std::vector<Point>& predictedPositions, const std::vector<Point>& detections, double maxAssociationDistanceSquared) {      
    validateAssociationInputs(predictedPositions, detections, maxAssociationDistanceSquared);
    std::vector<Association> associations;

    std::vector<KDItem> items;
    std::vector<bool> tracksUsed(predictedPositions.size(),false);
    for (std::size_t i = 0; i < predictedPositions.size(); ++i) {
        items.push_back({
            predictedPositions[i],
            static_cast<int>(i)
        });
    }

    Node* root = buildKDTree(items);

    for (std::size_t detectionIndex = 0; detectionIndex < detections.size(); ++detectionIndex) {
        const Point& detection = detections[detectionIndex];

        Association association =  findBestAssociation(root, detection, tracksUsed);
        association.detectionIndex = static_cast<int>(detectionIndex);

        if (association.trackIndex != -1 &&
            isWithinAssociationGate(association.squaredDistance, maxAssociationDistanceSquared)) {
            associations.push_back(association);

            tracksUsed[association.trackIndex] = true;
        }
    }

    deleteTree(root);

    return associations;
}

