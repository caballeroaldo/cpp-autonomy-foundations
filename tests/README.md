# Tests

From the repository root, configure, build, and run the complete suite:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Run the six existing component tests separately:

```bash
ctest --test-dir build -L baseline --output-on-failure
```

Run the behavioral regressions separately:

```bash
ctest --test-dir build -L regression --output-on-failure
```

Python workflow tests require only a Python 3 interpreter and its standard library.
CMake prints a warning if Python is unavailable; those workflow tests will then
be absent. The complete suite contains 32 CTest entries when Python is available.
No plotting packages are needed.

The ground-truth, identity, and evaluation tests use the committed
`perception_pipeline/frames/prediction_demo_clean` fixture through a path supplied
by CMake. They run independently of the current working directory. Each also
accepts an explicit ground-truth CSV path as its first argument for failure-path
validation. Fixture errors return a nonzero exit code and a `FAILED:` diagnostic.
Shared fixture checks require four objects and ten ordered observations per object.
The evaluation checks cover complete tracks, a two-frame observation gap, and no
tracks; the identity checks also cover an adjacent-frame identity switch.

The CSV aggregation test creates and removes its own temporary reports, checks
header and row contents, and verifies that a repeated run does not duplicate rows.
The Hungarian test checks assignment cardinality, index bounds, uniqueness, and
optimal cost using exhaustive enumeration of the small fixture matrices. It does
not require assignment results to be returned in a particular order.

## Audit repair status through step 4

Step 1 repaired the test infrastructure and recorded existing production failures.
Step 2 fixed Hungarian state handling and empty inputs. Step 3 corrected evaluation
matching and metric semantics. Step 4 corrected empty-frame processing, artifact
freshness, and benchmark failure handling. The full suite currently returns failure:
six baseline tests and twenty-five regression checks pass. Only the Python
generator's short-sequence annotation regression remains failing; its repair is
deferred to step 5. No tests are disabled or marked as expected failures.
A green baseline alone is not release validation.

Hungarian coverage now includes both empty sides, tracks without detections,
detections without tracks, both rectangular orientations, and tied assignments.
The component test also compares 588 fixed-seed cases (sizes zero through six on
each side) against exhaustive optima, alternating geometric and arbitrary costs.
Generated geometric coordinates include quarter-unit fractions. These small cases
exercise assignment validity and optimality; they do not establish a scalability
or runtime bound. The existing iteration limit remains unchanged.

| Regression cases | Current result |
| --- | --- |
| Hungarian geometric assignment and empty inputs | Pass |
| One-to-one identity matching and preservation scoring | Pass |
| CSV aggregation with an absent output directory | Pass |
| Prediction and track expiration across empty frames | Pass |
| Missed-association counter | Pass |
| Initial and newly created tracks in frame export | Pass |
| Removal of obsolete trajectory files on rerun | Pass |
| Rejection of malformed frame data | Pass |
| Numeric frame ordering across frame 100 | Pass |
| Ground-truth bounds for a three-frame generated sequence | Fail |
| Benchmark failure exit status and stale-report exclusion | Pass |
| Detection/ground-truth consistency for a twelve-frame sequence | Pass |
| Missing-fixture failure reporting in all three component tests | Pass |

The twelve-frame check allows empty trailing frames after the scenario's defined
trajectories end at frame ten. Extending trajectory lifetimes is a scenario-design
decision; annotations must agree with the detections that are generated.
Identity-matching tie tests allow either object to receive the single track, but
they reject assigning that track to both. The evaluation semantic tests now check
[the evaluation contract](../docs/EVALUATION_METRICS.md), including switches across
misses, same-ID continuity, and optimal sequence-wide identity mapping. They also
compare 96 generated gated-matching cases and 100 sequence-mapping cases against
independent exhaustive oracles. Invalid inputs and out-of-order histories are
covered. These are project-specific point-tracking metrics.

Workflow tests use disposable working directories, so they never rewrite repository
benchmark artifacts. Each CTest entry has a 30-second timeout; subprocesses have
15-second timeouts. Crash-prone C++ regressions run in separate processes so the
rest of the suite still reports results. The benchmark failure probes deliberately
run without the pipeline executable in their temporary working directory.

The existing CMake output policy still writes build products under the source
`bin/` directory. Audit validation used scratch source copies to preserve tracked
executables and benchmark artifacts. Changing that output policy remains deferred.

Step 4 adds [frame and artifact completion checks](../docs/PIPELINE_WORKFLOW.md):
empty-sequence boundaries under both association methods, missing/duplicate frame
numbers, malformed inputs, export failure and retry, stale-report invalidation,
partial benchmark manifests, exit-zero children without fresh reports, and failed
summary publication. `test_pipeline_io` verifies input errors and individual-file
publication/cleanup. The CSV aggregator test checks explicit manifests and rejects
malformed, inconsistent, and duplicate reports without replacing a complete output.
