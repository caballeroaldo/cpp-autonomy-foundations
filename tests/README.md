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

All 35 CTest entries pass locally, and the user confirmed passing full-profile
Ubuntu and macOS CI jobs after the portable-header fix. No known failures are
disabled or marked as expected failures. See [the audit record](../docs/V1_AUDIT.md)
for local versions, CI evidence, additional checks, and validation limits.

## Profiles

| Configuration | Discovered CTest entries | Dependencies |
| --- | ---: | --- |
| `BUILD_TESTING=OFF` | 0 | C++ compiler, CMake, Eigen |
| Tests on, Python unavailable | 13 | C++ compiler, CMake, Eigen; CMake warns about omissions |
| Default tests with Python 3.10+ | 34 | Above plus Python standard library |
| `AUTONOMY_TEST_VISUALIZATION=ON` | 35 | Above plus `requirements.txt`; missing packages fail configuration |

Filter tests with `ctest --test-dir build -L baseline`, `-L regression`, or
`-L python`, adding `--output-on-failure`. The six original component entries keep
the `baseline` label. The plotting/GIF entry also carries `visualization`.
Executables live under `<build>/bin/tests/`, not a source-tree `bin/` folder.
Multi-configuration builds require `ctest --test-dir <build> -C Release`.

## Coverage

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
