# C++ Autonomy Foundations

A C++17 synthetic multi-object tracking, evaluation, and benchmarking project.
It documents a progression from language fundamentals to perception infrastructure,
with an emphasis on understanding the algorithms and their engineering tradeoffs.

Implemented components include a custom 2D KD-tree, Greedy and Hungarian
association, an Eigen-based constant-velocity Kalman filter, track lifecycle
handling, ground-truth identity evaluation, and CSV/Markdown reporting. Seven
synthetic datasets run under both association strategies for 14 experiments.
Python tools generate datasets, trajectory plots, frame-state plots, and GIFs.

<p align="center">
  <img src="docs/images/tracking_demo/tracking_demo_crossing.gif"
       alt="Illustrative crossing scenario with Hungarian association" width="750">
</p>

The image is an illustrative historical crossing run. Current plots can be
regenerated from a fresh completed experiment.

## Build and validate

Install a C++17 compiler, CMake 3.20+, an Eigen package exporting `Eigen3::Eigen`,
and Python 3.10+. Platform installation commands are in the
[Developer Guide](docs/DEVELOPER_GUIDE.md).

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DPython3_EXECUTABLE="$PWD/.venv/bin/python" \
  -DAUTONOMY_TEST_VISUALIZATION=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/bin/benchmark_runner
.venv/bin/python tools/generate_tracking_demo.py \
  --output build/output/crossing_demo/hungarian
```

Executables are built under `build/bin/`, tests under `build/bin/tests/`, and the
runner's default results under `build/output/`. The runner locates its configured
pipeline and datasets independently of the current working directory. All paths
can be overridden; see `./build/bin/benchmark_runner --help`.

For a C++ production-only build, omit the Python setup and configure with
`-DBUILD_TESTING=OFF`. Plotting dependencies are optional for generation and core
tests. Headless plots save without opening windows; `--show` opts into a GUI.

## Repository layout

| Directory | Contents |
| --- | --- |
| `basics/`, `data_structures/` | Earlier C++ learning exercises |
| `tracking/` | Association, state estimation, evaluation, and reporting components |
| `perception_pipeline/` | Frame loading, tracking orchestration, and synthetic datasets |
| `tests/` | C++ tests and Python workflow/visualization checks |
| `tools/` | Dataset generator and plotting/GIF CLIs |
| `docs/` | Architecture, contracts, audit results, and roadmap |
| `build/` | Ignored build products and current generated results |
| `output/`, `perception_pipeline/output/` | Tracked historical artifacts; not current validation results |

`MultiObjectTracker` now owns frame-update sequencing and lifecycle state in the
`tracking_core` CMake library. The executable handles inputs, diagnostics,
evaluation, and artifact publication. The extraction is complete and closed:
all 46 local tests and 14 benchmarks passed, tracking outputs and non-timing
metrics matched the pre-extraction baseline, and the user confirmed passing
Ubuntu and macOS CI jobs. See the [closure record](docs/MULTI_OBJECT_TRACKER_EXTRACTION.md).

## Version 1.0 audit status

The Version 1.0 audit is closed. All five repair steps are complete. Local
validation at audit closure passed all 35 CTest entries and all 14 benchmark
experiments, and the user confirmed passing Ubuntu and macOS CI jobs after the
portable-header fix.
See the [audit record](docs/V1_AUDIT.md) for evidence, validation scope, and limits.

Both tracker association methods now use an inclusive squared-distance gate;
Hungarian explicitly permits unmatched points. Evaluation uses its own separate
one-to-one distance-gated matching. The four
identity metrics are project-specific, and preservation alone does not measure
false positives. Single short-run timings are not performance conclusions.

## Documentation

- [Developer Guide](docs/DEVELOPER_GUIDE.md)
- [Architecture](docs/PROJECT_ARCHITECTURE.md)
- [Tracker Extraction Closure](docs/MULTI_OBJECT_TRACKER_EXTRACTION.md)
- [Tracking Components](tracking/README.md)
- [Perception Pipeline](perception_pipeline/README.md)
- [Detection Input Contract and Closure](docs/DETECTION_INPUT.md)
- [Evaluation Contract](docs/EVALUATION_METRICS.md)
- [Frame and Artifact Contract](docs/PIPELINE_WORKFLOW.md)
- [Current Robustness Benchmark Review](docs/TRACKING_ROBUSTNESS_VALIDATION.md)
- [Historical Audit Benchmark Snapshot](docs/BENCHMARK_RESULTS.md)
- [Design Decisions](docs/PROJECT_DECISIONS.md)
- [Roadmap](docs/PROJECT_ROADMAP.md)
- [Tracking Robustness Contract](docs/TRACKING_ROBUSTNESS.md)
- [Optional Video Ingestion](docs/VIDEO_INGESTION.md)
- [Video Validation and Acceptance](docs/VIDEO_INGESTION_VALIDATION.md)

Development follows the [roadmap](docs/PROJECT_ROADMAP.md). The unified detection
input contract, text-directory source, and pipeline integration are implemented;
all 60 local tests passed, and 14 benchmarks retained identical tracking outputs
and non-timing metrics. Documentation and cross-platform acceptance are complete:
the user confirmed passing Ubuntu and macOS CI jobs, closing this milestone.
See the [contract and closure record](docs/DETECTION_INPUT.md).
The tracking robustness design is approved: shared gating, gated Hungarian
assignment, confirmation, confirmed-first association, and lifecycle rules are
implemented, along with confirmation-aware publication, reporting, and visualization.
The fresh local run passed all 91 tests and 14 benchmarks. Metric/documentation
review and CI configuration verification are complete. The user confirmed passing
Ubuntu and macOS CI jobs, closing the robustness milestone. See the
[review and closure record](docs/TRACKING_ROBUSTNESS_VALIDATION.md).
The video-ingestion design is approved: optional OpenCV setup, the video-frame
contract, local-file `OpenCvVideoSource`, and headless `video_ingestion` executable
are implemented. The executable exports a per-frame manifest and an ingestion
report. Local validation passes 91/91 tests with video disabled and 117/117 when
enabled, including 26 video cases. All 14 benchmarks per build preserve the
pre-video tracking outputs and non-timing metrics. Documentation and CI review are
complete; video OFF/ON hosted acceptance on Ubuntu and macOS remains pending. See
the [video guide](docs/VIDEO_INGESTION.md) and
[validation record](docs/VIDEO_INGESTION_VALIDATION.md). Later steps
include YOLO/ONNX inference, real-world evaluation, ROS 2 integration
on Linux, and CUDA/TensorRT/NVIDIA DRIVE investigation. Those later integrations
are not implemented.
