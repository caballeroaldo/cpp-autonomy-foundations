# Benchmark Results — Audit Snapshot

For current robustness results and changed publication semantics, see the
[robustness benchmark review](TRACKING_ROBUSTNESS_VALIDATION.md). The table here
remains the historical audit snapshot.

This snapshot uses evaluation semantics v2 after all five audit repair steps.
Environment: macOS ARM64, AppleClang 17.0.0, CMake 4.4.3, Eigen 5.0.1, Release
build. All seven ten-frame datasets completed under both association methods.
An alternate local Release build with Eigen 3.4.0 and Ninja Multi-Config also
completed all 14 experiments. The user subsequently confirmed passing Ubuntu and
macOS CI jobs. The numeric table below remains the recorded local snapshot; it
does not claim to reproduce hosted-runner toolchain versions or timings.

The subsequent `MultiObjectTracker` extraction is also closed. Its local
regression run completed all 14 experiments with 79 tracking CSVs byte-identical
to the pre-extraction baseline and unchanged non-timing CSV/Markdown values.
The user confirmed passing Ubuntu and macOS CI jobs for that extraction. See the
[closure record](MULTI_OBJECT_TRACKER_EXTRACTION.md); the audit snapshot below
remains historical.

| Dataset | Method | ID switches | Fragments | Continuity (frames) | Preservation (%) | Missed associations |
| --- | --- | --- | --- | --- | --- | --- |
| acceleration_demo | Greedy | 0 | 0 | 10 | 100 | 0 |
| acceleration_demo | Hungarian | 0 | 0 | 10 | 100 | 0 |
| crossing_demo | Greedy | 0 | 0 | 10 | 100 | 0 |
| crossing_demo | Hungarian | 0 | 0 | 10 | 100 | 0 |
| curved_demo | Greedy | 0 | 0 | 10 | 100 | 0 |
| curved_demo | Hungarian | 0 | 0 | 10 | 100 | 0 |
| false_detection_demo | Greedy | 0 | 0 | 8.83333 | 100 | 10 |
| false_detection_demo | Hungarian | 10 | 3 | 5.33333 | 56.6038 | 5 |
| occlusion_demo | Greedy | 0 | 1 | 8.5 | 95 | 2 |
| occlusion_demo | Hungarian | 0 | 1 | 8.5 | 95 | 2 |
| prediction_demo_clean | Greedy | 0 | 0 | 10 | 100 | 0 |
| prediction_demo_clean | Hungarian | 0 | 0 | 10 | 100 | 0 |
| prediction_demo_noisy | Greedy | 1 | 0 | 9.75 | 97.5 | 4 |
| prediction_demo_noisy | Hungarian | 0 | 0 | 10 | 100 | 0 |

Continuity measures the longest consecutive same-ID run per object, averaged over
annotated objects. Preservation uses a fixed one-to-one identity mapping across
the sequence and includes missed observations in its denominator. It does not
penalize false positives. See the [evaluation contract](EVALUATION_METRICS.md).
Missed associations count existing track/frame pairs with no matched detection,
including prediction-only intervals; see the [frame contract](PIPELINE_WORKFLOW.md).

At the time of this snapshot, tracker Greedy used a squared-distance gate of 1000
and tracker Hungarian had no gate. The current tracker now gates both methods;
see [tracking robustness](TRACKING_ROBUSTNESS.md). Evaluation applies its separate
inclusive 25-unit gate to both. This
comparison includes those association-policy differences. Prediction errors,
creation/deletion counts, and per-run runtimes are available in each current
`<build>/output/*/*/benchmark_report.csv` and the aggregate CSV. These are short,
single-process measurements without warmup/repetition; no speed ranking is claimed.

The step-5 default-run non-timing metrics match step 4. All 65 exported observation
history files remain identical to the committed synthetic histories. The
source-tree `output/` and `perception_pipeline/output/` remain historical examples,
including metrics from older definitions. The runner now writes its generated
Markdown under the build output instead of replacing this documentation snapshot.

See [dataset recipes](../perception_pipeline/benchmarks/BENCHMARKS.md), the
[Developer Guide](DEVELOPER_GUIDE.md), and the [audit record](V1_AUDIT.md).
