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
