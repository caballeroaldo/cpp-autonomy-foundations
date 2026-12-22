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

The full profile contains 46 CTest entries, including 11 direct tracker cases.
The user-confirmed Ubuntu and macOS CI passes apply to the 35-entry audit suite,
before the orchestration extraction. No known failures are disabled or marked as
expected failures. See [the audit record](../docs/V1_AUDIT.md) for the audit's local
versions, CI evidence, additional checks, and validation limits.

## Profiles

| Configuration | Discovered CTest entries | Dependencies |
| --- | ---: | --- |
| `BUILD_TESTING=OFF` | 0 | C++ compiler, CMake, Eigen |
| Tests on, Python unavailable | 24 | C++ compiler, CMake, Eigen; CMake warns about omissions |
| Default tests with Python 3.10+ | 45 | Above plus Python standard library |
| `AUTONOMY_TEST_VISUALIZATION=ON` | 46 | Above plus `requirements.txt`; missing packages fail configuration |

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

## Coverage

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
- Eight standard-library Python unit cases for annotation bounds, noise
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
