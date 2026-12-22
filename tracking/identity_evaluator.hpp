#ifndef IDENTITY_EVALUATOR_HPP
#define IDENTITY_EVALUATOR_HPP

#include <vector>
#include <unordered_map>

#include "ground_truth.hpp"
#include "identity_assignment.hpp"
#include "tracker.hpp"

struct EvaluationConfig {
    // Inclusive Euclidean distance gate, in the input position's units.
    double maxAssignmentDistance = 25.0;
};

// Last annotated result for each object, using same-frame temporal matching.
std::vector<IdentityAssignment> buildIdentityAssignments(
    const std::vector<GroundTruthObject>& groundTruth, const std::vector<Track>& tracks,
    const EvaluationConfig& config = {});

// One record per annotated object/frame, ordered by frame then object ID.
// Maximize in-gate one-to-one matches, then minimize total squared distance.
// Missing matches use trackId = -1; invalid or duplicate input throws invalid_argument.
std::vector<IdentityAssignment> buildTemporalIdentityAssignments(
    const std::vector<GroundTruthObject>& groundTruth, const std::vector<Track>& tracks,
    const EvaluationConfig& config = {});

// Changes from the last matched identity, including after unmatched intervals.
int countIdentitySwitches(const std::vector<IdentityAssignment>& assignments);

// Matched -> explicitly unmatched -> matched intervals, per object.
int countFragmentations(const std::vector<IdentityAssignment>& assignments);

// Mean per-object longest consecutive same-ID run, in frames.
double averageTrackContinuity(const std::vector<IdentityAssignment>& assignments);

// Fraction of all GT observations preserved by the best sequence-wide one-to-one
// object/track mapping. This project metric does not penalize false positives.
double identityPreservationRate(const std::vector<IdentityAssignment>& assignments);

// Score a caller-supplied one-to-one mapping instead of learning the best mapping.
double identityPreservationRate(const std::vector<IdentityAssignment>& assignments,
                                const std::unordered_map<int, int>& identityMap);

#endif
