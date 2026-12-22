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
| `perception_pipeline/detection_source.hpp`, `text_directory_detection_source.*`, `frame_loader.*` | Detection-frame contract, text-source discovery/validation, and parsing |
| `perception_pipeline/video_frame_source.hpp` | Optional image-frame/source contract, separate from detections |
| `perception_pipeline/opencv_video_source.*`, `video_ingestion.cpp` | Optional local-video decoding and headless manifest/report publication |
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
of the exporter. The approved detection-input abstraction is being introduced:
`perception_pipeline/detection_source.hpp` defines `DetectionFrame` and
`DetectionSource`, verified by an in-memory test implementation.
`TextDirectoryDetectionSource` implements filename discovery/validation and lazy
parsing through the existing `loadFrame()`, with direct tests. Main constructs
the text source and consumes owned frames through `DetectionSource&`; discovery
and parsing are no longer part of main's frame-update loop. The
[detection input contract](DETECTION_INPUT.md) defines ownership, EOF, errors,
and completed cross-platform acceptance.

The extraction's result types, integration, and dedicated direct tracker unit
tests are implemented. The tests link `tracking_core` and cover lifecycle,
empty frames, stable IDs, reset, and validation under both association methods.
The extraction is closed following 46 passing local tests, 14 successful benchmark
experiments with unchanged tracking outputs and non-timing metrics, and
user-confirmed passing Ubuntu and macOS CI jobs. See the
[closure record](MULTI_OBJECT_TRACKER_EXTRACTION.md).

## Data flow

```text
Numbered detection files -> TextDirectoryDetectionSource -> DetectionFrame
                        -> main -> MultiObjectTracker -> histories/frame states
Ground-truth CSV + published confirmed observations -> independent evaluation
Evaluation + tracker metrics -> per-experiment reports
Histories/frame states -> trajectory/frame CSVs
Completed experiment reports -> successful-report manifest
                             -> aggregate CSV and Markdown
Completed experiments -> trajectory plots / state plots / GIF

Local video -> OpenCvVideoSource -> VideoFrame -> video_ingestion
                                             -> frame_manifest.csv
                                             -> ingestion_report.md (published last)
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
performance. Both tracker methods now use shared inclusive distance gating;
Hungarian maximizes permitted cardinality and then minimizes distance, while
Greedy retains its detection-order policy. Historical benchmark snapshots predate
this change; see [tracking robustness](TRACKING_ROBUSTNESS.md).

[The unified detection input milestone](DETECTION_INPUT.md) is complete and closed;
its contract, text-directory source, and pipeline integration are implemented.
All 60 local tests and 14 benchmarks passed with unchanged tracking outputs and
non-timing metrics. Documentation review and CI configuration verification are
complete, and the user confirmed passing Ubuntu and macOS CI jobs for the interface.
The [tracking robustness milestone](PROJECT_ROADMAP.md) is complete. Shared gating,
the gated Hungarian wrapper, confirmation, confirmed-first association, and
lifecycle rules are implemented. Track snapshots include status and confirmation
time. Main evaluates/exports `confirmedTracks()`, which excludes tentative and
pre-confirmation observations. All candidates remain in diagnostic histories and
frame states, with status captured per frame. Reports include lifecycle counters
and policy configuration; visualization supports statuses and empty publication.
The fresh local run passed all 91 tests and 14 benchmarks. Benchmark/documentation
review and CI configuration verification are complete, and the user confirmed
passing Ubuntu and macOS CI jobs for robustness. The milestone is closed; see the
[metric review and closure record](TRACKING_ROBUSTNESS_VALIDATION.md). The next
roadmap step is OpenCV video ingestion, whose design is approved.
Optional OpenCV setup, the video-frame contract, local-file `OpenCvVideoSource`,
and headless `video_ingestion` manifest/report executable are implemented.
`video_input` is a static library supplying OpenCV `core`/`videoio` and C++17
only to consumers that link it. It is created only
with `AUTONOMY_ENABLE_VIDEO=ON`; existing tracking targets retain their dependencies.
The video executable reuses the header-only staged artifact writer without
linking tracking/Eigen. It streams manifest rows and publishes the report last;
the report records decoder stop rather than claiming verified clean EOF.
Fresh OFF/ON builds passed 91/117 tests and 14 benchmarks each, preserving all
tracking outputs and non-timing metrics. CI now covers both option values on
Ubuntu/macOS; hosted acceptance is pending. See the
[validation record](VIDEO_INGESTION_VALIDATION.md) and
[video ingestion](VIDEO_INGESTION.md). YOLO/ONNX, ROS 2, CUDA, TensorRT, and
NVIDIA DRIVE are not integrated.
