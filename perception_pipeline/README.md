# Perception Pipeline

The executable processes numbered text detections, maintains tracks, evaluates
against ground truth, and exports one experiment. It delegates each frame update
to `MultiObjectTracker` from `tracking_core`; file input, evaluation, diagnostics,
and artifact publication remain in the executable.

## Run

From the repository root after building:

```bash
./build/bin/perception_pipeline \
  perception_pipeline/frames/prediction_demo_clean hungarian \
  build/output/prediction_demo_clean/hungarian
```

Arguments are `<frame_directory> [greedy|hungarian] [output_directory]`. Association
defaults to Hungarian and output defaults to `output` relative to the invocation
directory. Supply an explicit experiment output to avoid mixing direct runs.
The [Developer Guide](../docs/DEVELOPER_GUIDE.md) covers build dependencies and the
benchmark runner, whose default outputs stay under the configured build directory.

## Inputs and processing

[Seven benchmark datasets](benchmarks/BENCHMARKS.md) each contain ten numbered
frames and `ground_truth_tracks.csv`. Other input directories must satisfy the
[frame contract](../docs/PIPELINE_WORKFLOW.md): consecutive numeric frame names,
finite coordinate pairs, and explicit empty files for frames with no detections.

The detection-input abstraction is implemented, integrated, and closed following
local validation and user-confirmed passing Ubuntu and macOS CI jobs.
`detection_source.hpp` defines an owned `DetectionFrame` (frame number and ordered
points) and the abstract `DetectionSource::next()` API. An empty frame is a valid
tick, `std::nullopt` means persistent end of sequence, and read errors throw.
Implementations must validate nonnegative/consecutive frame numbers and finite
coordinates before publishing a frame, using one consistent 2D coordinate system.
The contract is tested with an in-memory source. `TextDirectoryDetectionSource`
implements it using the existing `loadFrame()` parser and has direct tests. Main
constructs the text source and consumes frames through `DetectionSource&`, passing
each frame number and detection vector to `MultiObjectTracker::processFrame()`.
Filename discovery and the old file loop have been removed from main; CLI
arguments and ground-truth loading retain their existing behavior. Evaluation and
trajectory publication now select confirmed histories as described below.

The adapter validates and snapshots filenames at construction, resolves their
paths independently of later working-directory changes, and reads contents on
demand. It preserves the existing filename rules: regular `frame_<digits>.txt`
files in numeric order, arbitrary nonnegative starting numbers, and rejection of
gaps, duplicate numbers, and malformed frame-prefixed `.txt` names. Unrelated
files and directory entries are ignored; a directory with no frame files fails.
Empty frame files remain valid. EOF persists after the last discovered frame;
files added later do not extend the sequence. Read/parse errors retain file/line
diagnostics and invalidate the source; reconstruct after correcting the input.
Ground truth and evaluation remain outside the adapter.

At detection-input interface closure, integration passed all 60 local tests and all 14 benchmark experiments.
Compared with a fresh pre-integration run, all 65 track-history and 14 frame-state
CSVs were byte-identical, and all non-timing CSV/Markdown report values matched.
Association runtime measurements were excluded from the report comparison.
Frame headers are printed after a complete frame is read; a malformed frame now
fails before its header, with the source's diagnostic and no completion marker.
The [input contract and closure record](../docs/DETECTION_INPUT.md) records
ownership, source usage, local comparisons, and completed Ubuntu/macOS acceptance.
That comparison predates the intentional robustness/publication changes.

Main now evaluates and publishes `confirmedTracks()`: observations from each
track's confirmation frame onward, including histories of completed confirmed
tracks. Earlier candidate observations and predictions never enter published
trajectories. All candidates remain in `frame_data.csv` and diagnostic histories.
The default three-hit confirmation introduces a two-observation publication delay
which counts as missing observations during evaluation. Lifecycle counts still
include all internal tracks. The fresh local validation passed all 91 tests and
14 benchmarks. Benchmark/documentation review and CI configuration verification
are complete. The user confirmed passing Ubuntu and macOS CI jobs for robustness,
closing the milestone. See the
[metric review and closure record](../docs/TRACKING_ROBUSTNESS_VALIDATION.md).

Each existing track predicts once per frame. Matching corrects the filter;
unmatched detections create tracks and unmatched tracks age toward deletion.
Prediction-only states are exported for visualization without entering observation
histories. Configuration thresholds are currently C++ values, not CLI options.

## Outputs

| Artifact | Contents |
| --- | --- |
| `track_<id>.csv` | Confirmed observation histories from confirmation onward; birth only when immediately confirmed |
| `frame_data.csv` | All diagnostic frame states, with independent `state` and `track_status` |
| `metrics.md` | Published evaluation metrics, all-track counters, and configuration/policy |
| `benchmark_report.csv` | Completion marker, lifecycle counters, effective configuration, and publication policy |

The completion marker is removed at attempt start and published last after exports
succeed. Reserved generated tracks/plots/GIFs are invalidated on rerun; unrelated
files and subdirectories are retained. Export errors return a nonzero status.
[The artifact contract](../docs/PIPELINE_WORKFLOW.md) documents partial files and
output ownership. [The evaluation contract](../docs/EVALUATION_METRICS.md) defines
one-to-one matching and metric semantics.

No confirmed tracks is a valid completed experiment: reports and frame diagnostics
are written, with no `track_*.csv` files. Prior published files are removed on rerun.

## Visualization

The optional [video-ingestion workflow](../docs/VIDEO_INGESTION.md) is separate from
these tracking CSV tools. `VideoFrameSource` supplies image frames and
`OpenCvVideoSource` implements local-file decoding. The headless `video_ingestion`
executable writes `frame_manifest.csv` and `ingestion_report.md`, without producing
detections or tracking artifacts. Its CLI and failure semantics are in the video
guide. The existing
text detection executable retains its CLI and does not require OpenCV.

Trajectory plots show published observations only. Zero-confirmation runs render
an explanatory empty plot after verifying the completion metadata. Frame plots
and GIFs retain candidate diagnostics: tentative points are fainter, labels name
the status, and the legend distinguishes status from created/matched/predicted
state. Legacy frame CSVs without status are treated as confirmed.

```bash
.venv/bin/python tools/visualize_tracks.py --tracker --frame 5 \
  --output build/output/prediction_demo_clean/hungarian
.venv/bin/python tools/generate_tracking_demo.py \
  --output build/output/prediction_demo_clean/hungarian
```

Plots use the experiment's dataset/method labels. Save-only mode is the default;
add `--show` to the plot CLI for a GUI. Rendered files default to the experiment
folder or use `--save-dir`. Current [benchmark results](../docs/BENCHMARK_RESULTS.md)
are separate from [historical notes](benchmarks/benchmark_results.md).
