# MultiObjectTracker Extraction — Closure Record

Status: complete and closed following local regression comparisons and
user-confirmed passing Ubuntu and macOS CI jobs for the extraction.

## Completed scope

1. Moved frame-result types into `tracking/frame_result.hpp` and reused `TrackState`.
2. Extracted `MultiObjectTracker`, introduced the `tracking_core` static library,
   and replaced the executable's update loop with `processFrame()` calls.
3. Added permanent direct tests for lifecycle, empty frames, stable IDs, reset,
   input validation, and constructor configuration.
4. Completed the full local regression suite and comparisons against the saved
   pre-extraction benchmark baseline.
5. Verified the cross-platform workflow; the user confirmed both hosted jobs passed.

The implementation is committed in `54201c6`, with the permanent tests and their
CMake registration in `835ecd0`. Hosted CI results are recorded from the user's
confirmation; run URLs were not supplied.

## Validation evidence

| Check | Result |
| --- | --- |
| Fresh local macOS Release build | Passed |
| Full local CTest profile, including visualization | 46/46 passed |
| Direct tracker cases within that profile | 11/11 passed |
| Seven datasets under Greedy and Hungarian | 14/14 experiments passed |
| Track-history CSVs against pre-extraction baseline | 65/65 byte-identical |
| Frame-state CSVs against pre-extraction baseline | 14/14 byte-identical |
| Aggregate and per-experiment CSV non-timing values | Identical for all 14 experiments |
| Aggregate and per-experiment Markdown excluding timing | Identical |
| Ubuntu CI | Passed, user-confirmed |
| macOS CI | Passed, user-confirmed |

Only `TotalAssociationRuntimeMs` and `AverageAssociationRuntimeMs`, and their
corresponding Markdown values, were excluded from report comparisons. Tracking
CSV file sets and contents were compared exactly. The saved baseline's original
tracking files were also verified against its SHA-256 manifest.

The [CI workflow](../.github/workflows/ci.yml) installs platform dependencies and
Python 3.12, builds Release, runs the full tests and all benchmarks, renders a
completed experiment, and checks for tracked-file changes. CI does not perform
the saved-baseline comparison; that evidence comes from the local regression run.
See the [test guide](../tests/README.md) for repeatable validation commands.

## Result and next boundary

`MultiObjectTracker` owns tracking state, filters, IDs, metrics, and lifecycle
processing. The executable retains file input, diagnostics, evaluation, and
artifact publication. The extraction preserves the existing tracking behavior,
CSV schemas, lifecycle thresholds, and association policies on the tested suite.
These synthetic comparisons do not establish real-world tracking performance
or identical floating-point output across all toolchains.

No extraction acceptance work remains. At closure, the next roadmap item was a
unified detection input interface, which has since been
[completed and accepted](DETECTION_INPUT.md). Tracking robustness is now locally
reviewed with [hosted acceptance pending](TRACKING_ROBUSTNESS_VALIDATION.md).
Video ingestion, detector integration, and robotics work remain later steps.
