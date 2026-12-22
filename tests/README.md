# Tests

## Full local validation

From the repository root:

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DPython3_EXECUTABLE="$PWD/.venv/bin/python" \
  -DAUTONOMY_TEST_VISUALIZATION=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/bin/benchmark_runner
```

The full profile contains 91 CTest entries, including eight gating regressions,
fourteen confirmation/lifecycle cases, and nine publication cases; all 91 passed locally.
The fresh robustness validation also completed all 14 benchmarks and ten-frame
GIF rendering. Publication rows were audited against diagnostic status/observation
rows across all experiments. See the
[metric review and closure record](../docs/TRACKING_ROBUSTNESS_VALIDATION.md).
The user confirmed passing Ubuntu and macOS CI jobs for the current robustness
milestone, completing cross-platform acceptance of the 91-test workflow. The
previous 60-entry unified detection input milestone has separate CI evidence.
At that milestone, all
14 local benchmarks passed: 79 tracking CSVs were byte-identical to a fresh
pre-integration run, with unchanged non-timing CSV/Markdown report values. See the
[interface contract and closure record](../docs/DETECTION_INPUT.md).
No known failures are disabled or marked as expected failures. The earlier
[audit record](../docs/V1_AUDIT.md) retains the audit's 35-entry validation history.
The [tracker extraction record](../docs/MULTI_OBJECT_TRACKER_EXTRACTION.md) retains
its separate 46-entry validation history.

## Profiles

| Configuration | Discovered CTest entries | Dependencies |
| --- | ---: | --- |
| `BUILD_TESTING=OFF` | 0 | C++ compiler, CMake, Eigen |
| Tests on, Python unavailable | 67 | C++ compiler, CMake, Eigen; CMake warns about omissions |
| Default tests with Python 3.10+ | 90 | Above plus Python standard library |
| `AUTONOMY_TEST_VISUALIZATION=ON` | 91 | Above plus `requirements.txt`; missing packages fail configuration |

Filter tests with `ctest --test-dir build -L baseline`, `-L regression`, or
`-L python`, adding `--output-on-failure`. The six original component entries keep
the `baseline` label. The plotting/GIF entry also carries `visualization`.
Executables live under `<build>/bin/tests/`, not a source-tree `bin/` folder.
Multi-configuration builds require `ctest --test-dir <build> -C Release`.

Run only the direct `MultiObjectTracker` cases with:

```bash
ctest --test-dir build -L tracker --output-on-failure
```

`test_multi_object_tracker` links only `tracking_core`. Five cases run separately
for Greedy and Hungarian, with one additional constructor-configuration case.
Failures report the case through CTest and the failed assertion on stderr.

`test_tracker_confirmation` adds seven cases per association method. Run its
14 entries with `ctest --test-dir build -L confirmation --output-on-failure`.
The existing established-track tests explicitly use immediate confirmation;
new lifecycle cases and pipeline fixtures exercise the three-hit default.

Run all detection-input cases with:

```bash
ctest --test-dir build -L detection_input --output-on-failure
```

`test_detection_source` uses a test-only in-memory implementation, without linking
`tracking_core` or Eigen. These cases verify interface consumption, owned frames,
detection ordering, empty frames versus EOF, repeated EOF, propagated read errors,
and virtual destruction. The interface documents producer validation obligations;
`test_text_directory_detection_source` exercises the concrete adapter and existing
frame parser, also without tracker or Eigen linkage. Use `-L text_directory_source`
to run only its nine cases. The existing pipeline regressions now exercise the
integrated source path, including empty-frame lifecycle, numeric ordering,
malformed input, duplicate/missing numbers, and completion-marker invalidation.

## Coverage

- Publication: confirmation-frame cutoffs without backfilling, completed/active
  confirmed histories, snapshot independence, causal frame status, lifecycle
  counter/reset behavior, configuration/policy reporting, aggregate field retention,
  evaluation misses during confirmation delay, zero confirmations, and stale-file
  removal. Run nine focused entries with `-L publication`. The rendering integration
  additionally checks tentative/confirmed labels, legend/opacity, valid empty
  trajectory PNGs, and tentative-only GIFs.
- Confirmation and lifecycle: stable birth/confirmation IDs and confirmation time,
  default and configurable tentative grace, streak resets, confirmed recovery and
  expiry boundaries, confirmed-first competition, both-pass index mapping, one
  prediction/correction per track/frame, reset, copied configuration, and invalid
  new limits. Snapshot comparisons include status and confirmation time.
- Shared tracker gating: inclusive and zero thresholds, forbidden/unmatched
  square assignments, rectangular and empty sides, original-unit distances,
  finite large costs, overflow rejection, invalid inputs, and tracker integration.
  The gated Hungarian wrapper is compared with exhaustive partial-match enumeration
  for 1,200 seeded geometric cases. Run these eight entries with `-L gating`;
  see [the algorithm contract](../docs/TRACKING_ROBUSTNESS.md).
- Text-directory source: numeric ordering across filename widths, preserved
  fractional coordinates and detection order, empty/whitespace-only frames,
  persistent EOF, owned results, invalid/oversized names, duplicate and missing
  numbers, empty/missing/non-directory inputs, and ignored unrelated files.
  Malformed contents fail without publishing partial frames; removed files and
  parse errors require reconstruction even after repair. Paths resolve at
  construction, and later additions do not extend the discovered sequence.
- Direct tracker lifecycle: birth, match, consecutive-miss reset, exact expiry
  boundary, completed histories, and cumulative prediction/miss metrics.
- Empty tracker frames, moving-track extrapolation through repeated empty frames,
  deletion, and later births without adding predictions to observation histories.
- Stable IDs after vector compaction, reordered detection indices, monotonically
  allocated IDs, completed/active snapshot order, and independent snapshot copies.
- Reset before and after processing, cleared IDs/histories/filters/metrics/frame
  order, retained copied configuration, and independence between instances.
- Invalid frame order and nonfinite coordinates rejected without changing visible
  state or subsequent filter evolution, including a valid prefix before an invalid
  detection; maximum frame-number handling; invalid constructor configuration and
  valid zero limits. These cases exercise validation errors, not injected processing
  or allocation failures.
- Hungarian cardinality, bounds, uniqueness, and cost: deterministic cases and
  588 seeded matrices/geometric cases checked against exhaustive optima, including
  empty sides, rectangular inputs, and ties.
- Committed ground-truth fixture contents and explicit failure exits. The reader,
  evaluation, and identity tests accept an override CSV path for failure probes
  and use a CMake-supplied fixture path independent of the working directory.
- [Evaluation semantics](../docs/EVALUATION_METRICS.md): chronological histories,
  identity switches across gaps, same-ID continuity, sequence-wide identity
  mapping, invalid inputs, 96 gated matching oracles, and 100 identity-count oracles.
- [Frame and artifact behavior](../docs/PIPELINE_WORKFLOW.md): empty-frame boundaries
  under both association methods, state exports without false observation credit,
  missed counters, numeric ordering, malformed inputs, missing/duplicate frames,
  export errors, retries, individual-file publication, and staging cleanup.
- Aggregation with isolated temporary reports, matching headers, exact row counts,
  explicit manifests, malformed/duplicate report rejection, and preservation of a
  previous complete aggregate if validation fails.
- Runner failures, missing fresh reports despite exit zero, partial/current-run
  manifests, failed publication, and real pipeline/dataset/output paths containing
  spaces and apostrophes. Fake children control process-failure cases; a separate
  path test executes all 14 real experiments.
- Ten standard-library Python unit cases for annotation bounds, noise
  repeatability, invalid arguments, shorter reruns, CSV states, numeric track IDs,
  completion markers, and import side effects.
- Optional headless integration: real pipeline data, observation trajectories,
  predicted and all-empty states, decoded GIF frame count/loop/duration, PNG
  integrity, frame-range validation, rerun cleanup, and staging cleanup.

Tests use temporary directories and do not overwrite tracked benchmark examples.
Core CTest entries have 30-second timeouts, and their child processes are bounded.
The optional visualization entry allows 60 seconds. Crash regressions run in
separate processes so other tests can still report results. These small synthetic
checks are not a proof of correctness or a large-scale performance evaluation.
