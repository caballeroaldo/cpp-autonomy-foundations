# Evaluation matching and metric semantics

This contract defines evaluation semantics v2, introduced by audit step 3.
It applies to `buildTemporalIdentityAssignments()` and `evaluateTracking()`.
These are project-specific point-tracking metrics. Identity preservation does not
measure false positives, and a high value alone does not establish tracker quality.

## Per-frame matching

1. Collect annotated objects and recorded track observations for the same frame.
2. Permit an edge when Euclidean position distance is less than or equal to
   `EvaluationConfig::maxAssignmentDistance`. The default is 25 input position
   units (pixels for the current synthetic datasets). Zero permits exact matches.
3. Find a one-to-one assignment that maximizes the number of permitted matches.
4. Among assignments with that cardinality, minimize total squared Euclidean distance.
5. Emit one `IdentityAssignment` per annotated object/frame, including unmatched
   records with `trackId = -1`. Sort output by frame, then object ID.

Matching uses the repaired Hungarian solver. Explicit dummy rows and columns allow
both sides to remain unmatched. Real edge costs are squared distances divided by
the square of the gate, so they lie in [0,1]. The zero-gate case has zero valid
edge cost. With `m = min(object_count, track_count)`, an unmatched object costs
`m + 1`, and a forbidden edge costs `2 * (m + 1)`. Dummy rows cost zero. One extra
valid match therefore improves cost more than every possible change in valid
edge costs. This prevents a cheap local match from stranding another object.
Forbidden edges cannot improve on the available unmatched option.

Object and track IDs are sorted before solving. Ties are reproducible for the same
IDs and observations regardless of input container order; no particular tied
mapping or preference for an earlier identity is part of the contract.

Frames without a ground-truth annotation are outside that object's evaluation
coverage. They do not create unmatched records. Empty object histories contribute
no observations and are excluded from per-object averages. Unmatched tracks do
not enter these four metrics.

The compatibility helper `buildIdentityAssignments()` returns each object's last
annotated result from this same temporal matching. It includes unmatched results
and never compares observations recorded at different frames.

## Metric definitions

Metrics sort each object's assignment history chronologically. Counts are summed
across objects; continuity is averaged across objects with annotations.

| Metric | Definition | Units and empty input |
| --- | --- | --- |
| Identity switches | A matched track ID differs from that object's last matched ID. Remember the ID across unmatched and unannotated gaps. An initial match is not a switch. | Count; zero for no observations |
| Fragmentations | A matched interval is followed by one or more explicitly unmatched annotated observations, then a match. Count once upon reacquisition. Leading and trailing misses do not count. | Count; zero for no observations |
| Average track continuity | For each object, find the longest run of matches to the same track ID on numerically consecutive frames. Misses, ID changes, and unannotated frame gaps break a run. Average those longest runs. Never-matched annotated objects contribute zero. | Frames; zero for no observations |
| Identity preservation rate | Choose one fixed, one-to-one object-ID/track-ID mapping for the entire sequence that maximizes matched observation overlap. Divide that overlap by the total number of annotated observations, including misses. | Fraction in [0,1] internally; CSV and Markdown reports multiply by 100. Zero for no observations |

The sequence identity mapping uses a second Hungarian assignment on observation
counts. A track ID cannot preserve two different object identities across time.
ID numbers are labels; a correct track does not need the same numeric ID as the
object. The metric selects the mapping after the sequence, so an incorrect first
match does not establish the reference identity for every later observation.

`identityPreservationRate(assignments, identityMap)` remains available to score
an explicit caller-supplied one-to-one mapping. `evaluateTracking()` uses the
best sequence mapping instead.

Examples for one object (`-` means an annotated unmatched observation):

| Track IDs on consecutive annotated frames | Switches | Fragmentations | Continuity | Preservation |
| --- | --- | --- | --- | --- |
| 7, 7, 7 | 0 | 0 | 3 | 100% |
| 7, -, 7 | 0 | 1 | 1 | 66.67% |
| 7, -, 8 | 1 | 1 | 1 | 33.33% |
| 7, 8, 8 | 1 | 0 | 2 | 66.67% |
| -, 7, - | 0 | 0 | 1 | 33.33% |

A switch and a fragmentation can occur at the same reacquisition. Two nearby
objects sharing only one available track can receive at most one match in a
frame and at most 50% preservation for that single-frame example.

## Input requirements

Object IDs, track IDs, and frame numbers are nonnegative. IDs are unique within
each input collection. Each identity has at most one observation per frame.
Positions and the nonnegative distance gate must be finite. Histories may be
unsorted and frame numbering may begin at zero or contain gaps.

Invalid positions, IDs, gates, or duplicate observations throw
`std::invalid_argument`. Public metric functions also reject duplicate object/frame
records, a track assigned to multiple objects in one frame, and track IDs below
-1. Explicit sequence maps must be one-to-one with nonnegative IDs; the unmatched
sentinel can never count as a preserved identity.

## Interpretation and compatibility

The current pipeline passes `confirmedTracks()` to this unchanged evaluator.
Only observations from the confirmation frame onward are eligible. Earlier
tentative observations remain diagnostic data, so confirmation delay counts as
missed ground truth; predictions also receive no observation credit. With three
hits required and observations on frames 1–3, publication begins at frame 3 and
preservation is 1/3 for that stationary three-frame example. Reports identify
this input-selection policy as `confirmed_from_confirmation`. The standalone
evaluator still evaluates whichever valid track histories its caller supplies.
See [tracking robustness](TRACKING_ROBUSTNESS.md).

Evaluation gating is separate from tracker association gating. This change does
not alter tracker association, Kalman state estimates, lifecycle handling, or the
tracker's prediction-error and missed-association counters. Prediction error is
computed by the tracker against detections; it is not ground-truth localization
error. The missed-association counter is defined by the
[frame-processing contract](PIPELINE_WORKFLOW.md).

The four evaluation report field names and their definitions follow this contract;
lifecycle/configuration columns are appended separately by the current report
exporters. Earlier reports used independent nearest-track matching,
first-match identity anchoring, adjacent-record switch counting that lost identity
across misses, and continuity that allowed identity changes within a run.
Checked-in data under `output/` and `perception_pipeline/output/` predates v2 and
remains historical. `docs/BENCHMARK_RESULTS.md` now contains a refreshed audit
snapshot with its environment stated. Earlier narrative results are described in
`perception_pipeline/benchmarks/benchmark_results.md`. Do not compare pre-v2 scores
as if the definitions were unchanged. Fresh benchmark outputs stay under the
configured build directory.

Matching is validated on small synthetic cases, including exhaustive assignment
oracles. Runtime and the Hungarian solver's existing iteration limit still bound
larger workloads; large-dataset evaluation has not been validated in this step.
