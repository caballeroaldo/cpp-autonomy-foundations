# Tracking Components

This directory contains C++ tracking, evaluation, and reporting components.
`tracking_core` builds `MultiObjectTracker`, association, state estimation, KD-tree,
and track helpers as one static library. Evaluation and reporting sources remain
in executable targets. See the [architecture](../docs/PROJECT_ARCHITECTURE.md).

| Files | Role |
| --- | --- |
| `multi_object_tracker.*`, `track_state.hpp`, `frame_result.hpp` | Frame orchestration, owned filter state, and frame results |
| `types.hpp`, `config.hpp`, `tracker.*` | Points, tracks, observations, configuration, and helpers |
| `kdtree.*`, `association.*` | KD-tree search and distance-gated Greedy assignment |
| `hungarian.*` | Minimum-cost assignment with padded matrices and safe empty inputs |
| `kalman_filter.*` | Constant-velocity state estimation using Eigen |
| `identity_evaluator.*`, `evaluation.*` | Same-frame evaluation and sequence identity metrics |
| `metrics.*` | Tracker counters and prediction-error summaries |
| `*export*`, `csv_aggregator.*`, `artifact_io.hpp` | Structured reports and staged publication |

## Tracker API

Link `tracking_core` and include `multi_object_tracker.hpp`. The target supplies
its public include path, Eigen dependency, and C++17 requirement.

```cpp
TrackerConfig config;
config.associationMethod = AssociationMethod::Greedy;
MultiObjectTracker tracker(config);
auto first = tracker.processFrame(0, {{10.0, 20.0}});
auto second = tracker.processFrame(1, {}); // Predict and expire this tentative track.
auto histories = tracker.allTracks();
```

Configuration is copied on construction. Each call advances one unit of time;
frame numbers must be nonnegative and consecutive after the first call. Empty
input is a valid frame. Prediction-only records never enter observation histories.
`TrackingFrameResult` contains frame records, stable track IDs paired with input
detection indices, deleted IDs, and per-call association timing. Histories and
filters are not copied into every frame result. Frame records also capture the
historical `trackStatus`; exported frame CSVs append `track_status`.

`metrics()` returns a const view of cumulative counters; `activeTrackCount()`
returns the current count. `activeTrackSnapshot()` and `allTracks()` copy histories
only when called. The latter preserves completed/deletion order before active
tracks. `reset()` retains configuration while clearing all sequence state and
restarting IDs. Invalid configuration, frame order, or nonfinite detections are
rejected before mutation. If processing itself throws, state queries and further
processing require reset or reconstruction; there is no full-history rollback.

New tracks are tentative. The default `minConsecutiveHits = 3` counts birth as
the first hit; `tentativeMaxMissedFrames = 0` discards candidates on their first
miss. Confirmed tracks retain their status and use `maxMissedFrames = 3`, expiring
on the fourth consecutive miss. Matches reset misses; tentative misses reset the
hit streak. Snapshots expose `status` and `confirmedAtFrame`; IDs remain stable.
Confirmed tracks associate first, then tentative tracks use remaining detections.
Filters predict once per frame and timings sum both association calls. Active
counts and `allTracks()` include both statuses. `confirmedTracks()` returns
completed then active confirmed histories with observations from the confirmation
frame onward. Main now uses this view for evaluation and trajectory export;
earlier observations remain diagnostic data. Lifecycle counters and effective
configuration are included in reports. See the
[publication contract](../docs/TRACKING_ROBUSTNESS.md).

The orchestrator performs no operational console or filesystem I/O. Main prints
diagnostics from its results. Existing algorithm debug macros may still print;
define Kalman/solver diagnostics on `tracking_core`, and presentation diagnostics
on the executable. The legacy `velocitySmoothing` field is retained and remains
unused by the Kalman workflow.

Input adapters implement the
[detection-source contract](../docs/DETECTION_INPUT.md) outside `tracking_core`.
The pipeline now obtains frames from `TextDirectoryDetectionSource` and passes
their numbers and ordered points to the existing tracker API. Tracker ownership,
association policies, and fixed time-step behavior are unchanged.

The class, executable integration, and permanent direct tracker tests are
implemented. Run the direct cases with `ctest --test-dir build -L tracker --output-on-failure`;
see the [test guide](../tests/README.md) for coverage.
The extraction is closed after full local regression/benchmark comparisons and
user-confirmed passing Ubuntu and macOS CI jobs. See the
[closure record](../docs/MULTI_OBJECT_TRACKER_EXTRACTION.md).

## Algorithm contracts

Both tracker methods apply the shared inclusive squared-distance gate, default
1000; zero permits coincident points. `gatedHungarianAssignment()` permits both
sides to remain unmatched and maximizes valid cardinality before minimizing
distance. Greedy retains its detection-order nearest-unused policy. The generic
solver and evaluation matching are unchanged. Confirmation, lifecycle rules,
and confirmation-aware publication are implemented. See
[tracking robustness](../docs/TRACKING_ROBUSTNESS.md).
The fresh full suite and all benchmarks pass locally; the
[metric review](../docs/TRACKING_ROBUSTNESS_VALIDATION.md) explains confirmation
delay and remaining diagnostic switches, and records user-confirmed passing
Ubuntu/macOS CI jobs. Tracking robustness is complete and closed.
Evaluation uses a separate inclusive distance
gate of 25 position units and one-to-one matching. These thresholds are different
policies; the evaluator does not change the tracker.

The Hungarian solver keeps stars and primes in authoritative lists and stores
augmenting paths as coordinates. Empty sides return no assignments. Tests compare
small matrices against exhaustive optima; the existing iteration limit and numeric
tolerance remain practical limits for larger inputs.

[Evaluation Matching and Metrics](../docs/EVALUATION_METRICS.md) defines switches,
fragmentations, same-ID continuity, and sequence-wide identity preservation.
[Frame Processing and Artifacts](../docs/PIPELINE_WORKFLOW.md) defines missed
associations, observations versus predictions, and completion markers.

## Build and test

Follow the [Developer Guide](../docs/DEVELOPER_GUIDE.md). Executables live under
`<build>/bin/`, with test binaries under `<build>/bin/tests/`. The
[test guide](../tests/README.md) explains the CTest profiles and exhaustive oracles.
Earlier files `main.cpp`, `object-tracker.cpp`, and `kalman_filter_test.cpp` are
learning/demo programs and are not production CMake targets or assertion-based tests.
