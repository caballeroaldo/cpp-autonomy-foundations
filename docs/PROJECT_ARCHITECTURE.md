# Project Architecture

## Current boundaries

| Component | Responsibilities |
| --- | --- |
| `tracking/kdtree.*` | Spatial indexing and nearest unused-track search |
| `tracking/association.*`, `hungarian.*` | Greedy association and minimum-cost assignment |
| `tracking/kalman_filter.*` | Eigen-based constant-velocity prediction/correction |
| `tracking/tracker.*`, `types.hpp`, `config.hpp` | Track data, observation helpers, and configuration |
| `tracking/multi_object_tracker.*`, `track_state.hpp`, `frame_result.hpp` | Stateful frame processing, owned track/filter pairs, and frame results |
| `tracking/identity_evaluator.*`, `evaluation.*` | Gated one-to-one evaluation and identity metrics |
| `tracking/*export*`, `csv_aggregator.*`, `artifact_io.hpp` | Reports, current-run aggregation, staged file publication |
| `perception_pipeline/main.cpp` | CLI/file input, tracker calls, diagnostics, evaluation, and artifact publication |
| `benchmark_runner.cpp` | Fourteen child experiments, current-run manifest, failure status, and aggregate summaries |
| `tools/` | Synthetic data generation and completed-experiment visualization |

`tracking_core` is a static CMake library containing `MultiObjectTracker` and the
existing association, Kalman-filter, KD-tree, and track-helper implementations.
The pipeline and relevant existing tests link that same core. Eigen and the C++17
requirement propagate to consumers through the target's public interface.
Evaluation and reporting sources remain in their current executable targets.

`MultiObjectTracker` owns the `TrackState` collection, completed histories, IDs,
configuration, frame order, and tracker metrics. `processFrame()` performs one
frame update and returns `TrackingFrameResult`: exported states, stable-ID match
and deletion diagnostics, and association timing. Main accumulates frame records
and timing, handles console presentation, evaluates histories, and publishes files.
`FrameState` and `FrameRecord` remain in `tracking/frame_result.hpp`, independent
of the exporter. A unified detection interface remains a later roadmap step.

The extraction's result types, integration, and dedicated direct tracker unit
tests are implemented. The tests link `tracking_core` and cover lifecycle,
empty frames, stable IDs, reset, and validation under both association methods.
Final regression/benchmark and cross-platform acceptance remain subsequent steps.

## Data flow

```text
Scenario generator -> numbered detection files and ground-truth CSV
                   -> frame loading -> Kalman prediction -> association
                   -> correction / births / missed-frame aging / deletion
                   -> observation histories and exported frame states
                   -> independent evaluation -> per-experiment reports
                   -> successful-report manifest -> aggregate CSV and Markdown
                   -> trajectory plots / state plots / GIF
```

Predicted states are exported for debugging but do not enter observation histories.
Track deletion preserves completed observation histories for evaluation. The
[evaluation contract](EVALUATION_METRICS.md) defines matching and all four identity
metrics. Tracker prediction error compares a prediction with its matched detection;
it is separate from ground-truth identity evaluation.

## Build and output boundaries

C++17 targets use CMake and Eigen's imported `Eigen3::Eigen` target. All executables
are written to the selected build directory. Test construction is controlled by
`BUILD_TESTING`; full plotting/GIF validation is optional through
`AUTONOMY_TEST_VISUALIZATION`. CTest invokes executable paths from target metadata,
so tests do not depend on a source-tree binary directory.

The benchmark runner has configured defaults plus CLI path overrides. Its default
CSV/Markdown summaries belong to `<build>/output/`, not `docs/`. The source `output/`
and `perception_pipeline/output/` files are historical examples. The documentation
[benchmark snapshot](BENCHMARK_RESULTS.md) states its validation environment.

The [artifact contract](PIPELINE_WORKFLOW.md) defines completion markers, output
ownership, and failures. Staging protects each file; it does not provide an atomic
transaction across an experiment directory. Runs sharing a directory are serialized.

## Reproducibility and limits

Fixed synthetic inputs and configuration support regression comparisons. Floating
point results can vary with compiler/Eigen versions; runtime measurements vary
between runs. The ten-frame scenarios do not establish large-scale or real-world
performance. Tracker Hungarian currently lacks the Greedy distance gate, so their
comparison includes that policy difference.

[Current development](PROJECT_ROADMAP.md) is completing and validating orchestration extraction.
OpenCV, YOLO/ONNX, ROS 2, CUDA, TensorRT, and NVIDIA DRIVE are not integrated.
