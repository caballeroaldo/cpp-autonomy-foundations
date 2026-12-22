# Developer Guide

## Install dependencies

macOS with Homebrew:

```bash
brew install cmake eigen python
```

Ubuntu/Debian:

```bash
sudo apt-get update
sudo apt-get install cmake g++ libeigen3-dev python3 python3-venv
```

The build requires C++17 and CMake 3.20+. Eigen is discovered through its CMake
configuration and linked as `Eigen3::Eigen`; no machine-specific include path is
embedded in the source. For a custom installation, pass
`-DEigen3_DIR=/path/to/share/eigen3/cmake` or `-DCMAKE_PREFIX_PATH=/installation/prefix`.
See [Eigen's CMake guide](https://libeigen.gitlab.io/eigen/docs-nightly/TopicCMakeGuide.html).
The local audit used Eigen 5.0.1, whose exported target retains the Eigen3 name.

## Configure, build, and test

Run from the repository root:

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DPython3_EXECUTABLE="$PWD/.venv/bin/python" \
  -DAUTONOMY_TEST_VISUALIZATION=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Use the virtual environment's executable path directly; resolving its symlink to
the base interpreter can lose access to its packages. Requirements use compatible
version ranges; the exact local validation versions are recorded in the
[audit record](V1_AUDIT.md). Python 3.10+ is required for the Python tools.

`BUILD_TESTING=OFF` produces the two default C++ executables without requiring Python
(plus `video_ingestion` when `AUTONOMY_ENABLE_VIDEO=ON`).
With tests enabled, missing Python produces a CMake warning and omits Python-based
tests. `AUTONOMY_TEST_VISUALIZATION=ON` requires the plotting dependencies and makes
missing dependencies a configuration error. Core tests and generation need only
the standard library. [Tests](../tests/README.md) lists the test profiles.

Builds must be outside the source directory. Any external build path is supported,
including spaces. Single-configuration generators place executables in
`<build>/bin/` and tests in `<build>/bin/tests/`. Multi-configuration generators add
the configuration directory, for example `<build>/bin/Release/`; use
`cmake --build <build> --config Release` and `ctest --test-dir <build> -C Release`.

## Run one experiment

Optional OpenCV setup is controlled by `AUTONOMY_ENABLE_VIDEO` (default `OFF`).
The [video-input guide](VIDEO_INGESTION.md) describes its C++ development dependency,
`OpenCV_DIR` override, `video_input` library, headless `video_ingestion` executable,
and contract/decoder/artifact tests. Video tests require the built-in MJPEG
reader/writer and fail rather than skip if unavailable. Existing text-based
validation requires no OpenCV installation; tracking from images awaits a detector
adapter. After enabling video, run:

```bash
./build-video/bin/video_ingestion /path/to/clip.avi build-video/output/video-demo
```

Both arguments are required. The output contains `frame_manifest.csv` and
`ingestion_report.md`; the report is published last as the completion marker.
Decoder stop does not certify clean EOF or file integrity. See the video guide
for schema, freshness, and failure semantics.

```bash
./build/bin/perception_pipeline \
  perception_pipeline/frames/prediction_demo_clean hungarian \
  build/output/prediction_demo_clean/hungarian
```

The arguments are frame directory, optional `greedy|hungarian`, and optional output
directory. Direct pipeline paths are relative to the invocation directory. Its
legacy output default remains `output`; supplying an experiment-specific build
output is recommended. Runtime tracker configuration currently selects association
only; filter parameters and lifecycle thresholds remain C++ configuration values.

## Run all benchmarks

```bash
./build/bin/benchmark_runner
```

The defaults point to the configured pipeline executable, the source checkout's
seven datasets, and `<build>/output/`. Reports appear at
`<build>/output/benchmark_results.csv` and `<build>/output/BENCHMARK_RESULTS.md`.
The runner does not overwrite the documentation snapshot by default.

Override locations explicitly when using relocated binaries or external data:

```bash
./build/bin/benchmark_runner \
  --pipeline /path/to/perception_pipeline \
  --frames-root /path/to/frames \
  --output /path/to/results \
  --summary /path/to/results/summary.md
```

Paths with spaces and apostrophes are covered by an integration test. The runner's
process launcher targets POSIX shells on macOS/Linux; Windows execution is not
validated. An exit status of zero means every experiment and summary succeeded.
Partial runs return nonzero and label the Markdown summary; failed runs cannot
reuse old completion reports. See the [artifact contract](PIPELINE_WORKFLOW.md).

## Generate datasets

```bash
.venv/bin/python tools/generate_traffic_frames.py \
  --output build/generated/occlusion --scenario occlusion --frames 10 --noise 0 --clear
```

[Dataset definitions](../perception_pipeline/benchmarks/BENCHMARKS.md) list all
seven benchmark recipes. Annotation bounds follow `--frames`. Trajectories still
end at their scenario-defined frame ten, so a longer sequence may end in empty
frames. Occluded objects remain annotated; false detections receive no ground
truth IDs. Noise must be finite and nonnegative, and frame count must be positive.
A shorter rerun with obsolete frame files requires `--clear`, which removes only
`frame_*.txt` files and preserves unrelated notes.

## Plot and animate completed experiments

```bash
.venv/bin/python tools/visualize_tracks.py \
  --output build/output/crossing_demo/hungarian
.venv/bin/python tools/visualize_tracks.py --tracker --frame 5 \
  --output build/output/occlusion_demo/greedy
.venv/bin/python tools/generate_tracking_demo.py \
  --output build/output/crossing_demo/hungarian --duration-ms 200
```

All tools work from another directory when passed script and data paths. The
visualizers default to the source checkout's `build/output/crossing_demo/hungarian`;
use `--output` for custom build directories. The experiment's completion report
supplies dataset/method labels. `--save-dir` separates rendered outputs from CSVs.
GIF generation uses the active interpreter, renders in-process, and infers frames
from exported states; `--first-frame` and `--last-frame` select an explicit range.

Plots save headlessly by default using Matplotlib's
[Agg backend](https://matplotlib.org/stable/users/explain/figure/backends.html).
`--show` enables an interactive window when a GUI backend is available.
`--list-frames` lists exported states without importing plotting packages.
Empty state tables render an explanatory frame instead of failing.
Created, matched, and prediction-only states have distinct markers and labels.
GIF duration is specified in milliseconds and checked by decoding the generated
file with Pillow. Missing packages, incomplete experiments, malformed CSVs, and
invalid arguments produce nonzero exits.

## Development and validation limits

Keep edits incremental: inspect, implement, build, test, benchmark, review outputs,
and document changed semantics. Debug macros remain `HUNGARIAN_DEBUG`,
`KALMAN_DEBUG`, and `TRACK_HISTORY_DEBUG`; supply compiler definitions when needed.

The [CI workflow](../.github/workflows/ci.yml) now configures four jobs: Linux and
macOS, each with video OFF and ON. Each uses a fresh build, Python dependencies,
the complete test suite (91 OFF / 117 ON), all 14 experiments, and a real GIF.
OFF disables OpenCV discovery explicitly; ON installs `libopencv-dev` on Ubuntu
or `opencv@4` on macOS and selects its keg-only CMake package path. The
[video acceptance record](VIDEO_INGESTION_VALIDATION.md) explains how to confirm
all four hosted passes; those results are pending.

Historically, the user confirmed passing Ubuntu and macOS jobs after the
portable-header correction, completing the Version 1.0 audit's cross-platform
validation. See the [audit record](V1_AUDIT.md) for the evidence source and limits.
No ROS 2 or detector integration is included in the audit.

The unified detection input interface is now implemented and integrated, with
60 passing local tests and unchanged benchmark outputs/non-timing metrics. Its
documentation and CI configuration review are complete. The user confirmed
passing Ubuntu and macOS CI jobs for the interface, completing acceptance and
closing the milestone. No workflow edit was required. See the
[input contract and closure record](DETECTION_INPUT.md). Earlier audit/extraction
CI passes remain historical evidence for those milestones.

Tracking robustness is implemented and locally reviewed: a fresh Release build,
91/91 tests, 14/14 benchmarks, real GIF rendering, and publication audits passed.
The [current review](TRACKING_ROBUSTNESS_VALIDATION.md) explains the changed metrics
and completed Ubuntu/macOS acceptance. The user confirmed passing both jobs for
the robustness milestone, which is now closed. The workflow at that milestone
discovered all 91 tests without changes. Earlier milestone runs remain separate
evidence from video acceptance.
