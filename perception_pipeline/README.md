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

The approved detection-input abstraction is implemented and integrated; hosted
CI acceptance remains pending.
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
arguments, ground-truth loading, evaluation, and artifact publication are unchanged.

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

The integration passed all 60 local tests and all 14 benchmark experiments.
Compared with a fresh pre-integration run, all 65 track-history and 14 frame-state
CSVs were byte-identical, and all non-timing CSV/Markdown report values matched.
Association runtime measurements were excluded from the report comparison.
Frame headers are printed after a complete frame is read; a malformed frame now
fails before its header, with the source's diagnostic and no completion marker.
The [input contract and acceptance guide](../docs/DETECTION_INPUT.md) records
ownership, source usage, validation evidence, and the remaining Ubuntu/macOS checks.

Each existing track predicts once per frame. Matching corrects the filter;
unmatched detections create tracks and unmatched tracks age toward deletion.
Prediction-only states are exported for visualization without entering observation
histories. Configuration thresholds are currently C++ values, not CLI options.

## Outputs

| Artifact | Contents |
| --- | --- |
| `track_<id>.csv` | Observed/corrected histories, including creation observations |
| `frame_data.csv` | Created, matched, and predicted frame states |
| `metrics.md` | Evaluation metrics and tracker counters |
| `benchmark_report.csv` | Completion marker and machine-readable experiment row |

The completion marker is removed at attempt start and published last after exports
succeed. Reserved generated tracks/plots/GIFs are invalidated on rerun; unrelated
files and subdirectories are retained. Export errors return a nonzero status.
[The artifact contract](../docs/PIPELINE_WORKFLOW.md) documents partial files and
output ownership. [The evaluation contract](../docs/EVALUATION_METRICS.md) defines
one-to-one matching and metric semantics.

## Visualization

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
