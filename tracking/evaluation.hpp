#ifndef EVALUATION_HPP
#define EVALUATION_HPP

#include <vector>

#include "identity_evaluator.hpp"

struct EvaluationReport {
    int identitySwitches = 0;

    int fragmentations = 0;

    // Mean longest consecutive same-ID run per annotated object (frames).
    double averageTrackContinuity = 0.0;

    // Best one-to-one sequence identity overlap / all GT observations, in [0,1].
    double identityPreservationRate = 0.0;
};

EvaluationReport evaluateTracking(
    const std::vector<GroundTruthObject>& groundTruth,
    const std::vector<Track>& tracks,
    const EvaluationConfig& config = {});

#endif