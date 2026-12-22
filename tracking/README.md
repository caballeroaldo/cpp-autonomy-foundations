# Tracking Components

This directory contains reusable C++ data structures, association algorithms,
state estimation, evaluation, and reporting functions. These sources currently
compile directly into executables; there is no standalone CMake tracking library
target. `perception_pipeline/main.cpp` owns tracking orchestration and lifecycle
sequencing. See the [architecture](../docs/PROJECT_ARCHITECTURE.md).

| Files | Role |
| --- | --- |
| `types.hpp`, `config.hpp`, `tracker.*` | Points, tracks, observations, configuration, and helpers |
| `kdtree.*`, `association.*` | KD-tree search and distance-gated Greedy assignment |
| `hungarian.*` | Minimum-cost assignment with padded matrices and safe empty inputs |
| `kalman_filter.*` | Constant-velocity state estimation using Eigen |
| `identity_evaluator.*`, `evaluation.*` | Same-frame evaluation and sequence identity metrics |
| `metrics.*` | Tracker counters and prediction-error summaries |
| `*export*`, `csv_aggregator.*`, `artifact_io.hpp` | Structured reports and staged publication |

## Algorithm contracts

The tracker Greedy gate defaults to squared distance 1000. Tracker Hungarian
currently permits all real pairs in its cost matrix. Gating/track confirmation
improvements remain on the roadmap. Evaluation uses a separate inclusive distance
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
