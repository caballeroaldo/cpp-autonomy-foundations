# Project Roadmap

The Version 1.0 audit repaired tests, Hungarian assignment state/empty inputs,
evaluation semantics, frame processing, artifact freshness, failure handling,
build configuration, and Python tools. The audit is closed following local
validation and user-confirmed passing Ubuntu and macOS CI jobs. The
[audit record](V1_AUDIT.md) documents the evidence and remaining scope limits.

The orchestration extraction is complete and closed. Shared result types,
`MultiObjectTracker`, pipeline integration, and permanent direct tests are
implemented. All 46 local tests and 14 benchmarks passed; all 79 tracking CSVs
and all non-timing benchmark metrics matched the pre-extraction baseline.
The user confirmed passing Ubuntu and macOS CI jobs. See the
[extraction closure record](MULTI_OBJECT_TRACKER_EXTRACTION.md).

The unified detection input interface is complete and closed. All four steps
are complete:
`DetectionFrame`, `DetectionSource`, and `TextDirectoryDetectionSource` are
implemented, with five in-memory contract cases and nine concrete source cases.
Main now consumes the source interface instead of discovering and reading files
directly. All 60 local tests and all 14 benchmark experiments passed. Compared
with a fresh pre-integration run, all 79 tracking CSVs were byte-identical and
all non-timing CSV/Markdown report values were unchanged. Step 4's documentation
review and CI configuration verification are complete. The user confirmed passing
Ubuntu and macOS CI jobs for the interface, completing cross-platform acceptance.
See the [contract and closure record](DETECTION_INPUT.md).

Tracking robustness is complete and closed. All four steps are complete: both methods use
shared inclusive gating, and Hungarian now supports unmatched alternatives while
maximizing valid cardinality before minimizing distance. Eight new gating entries
include 1,200 exhaustive-oracle comparisons. Fourteen new direct tracker cases
cover confirmation, confirmed-first association, lifecycle, and reset under both
methods. Confirmation-aware publication, lifecycle/configuration reporting, and
status-aware visualization are implemented, with nine publication regressions.
The fresh step 4 Release run passed all 91 tests and 14 benchmarks. Metric review,
publication audits, documentation review, and CI configuration verification are
complete. The user confirmed passing Ubuntu and macOS CI jobs for robustness,
completing cross-platform acceptance. The
[validation and closure record](TRACKING_ROBUSTNESS_VALIDATION.md) explains score
changes and the evidence. See [tracking robustness](TRACKING_ROBUSTNESS.md) for
the implemented contracts.

The OpenCV video-ingestion design is approved. Steps 1 through 3 implement the optional
`video_input` library, `VideoFrame`/`VideoFrameSource`, and local-file
`OpenCvVideoSource`, plus headless `video_ingestion` and manifest/report artifacts.
Local macOS validation passed 91/91 tests with video disabled and 117/117 enabled
against OpenCV 4.13.0, including seven in-memory contract cases, nine decoder cases,
and ten CLI/artifact regressions. Step 4's fresh builds passed those full profiles
and all 14 benchmarks per build. All 74 tracking CSVs and all non-timing CSV/Markdown
report values matched the accepted pre-video baseline. Documentation review and
CI configuration update are complete; four hosted Ubuntu/macOS jobs covering
video OFF/ON remain pending. See the [video ingestion guide](VIDEO_INGESTION.md)
and [validation/acceptance record](VIDEO_INGESTION_VALIDATION.md).

The development sequence is:

1. Extract reusable tracking orchestration from the perception executable — complete.
2. Define a unified detection input interface — complete.
3. Improve tracking robustness through gating, track confirmation, and lifecycle management — complete.
4. Integrate OpenCV video ingestion — locally validated; hosted Ubuntu/macOS OFF/ON acceptance pending.
5. Integrate a pretrained YOLO detector using ONNX.
6. Extend evaluation to annotated real-world driving datasets.
7. Validate the Linux robotics workflow and introduce ROS 2.
8. Investigate CUDA, TensorRT, and NVIDIA DRIVE technologies.

Later roadmap items remain planned. Constant-acceleration models,
adaptive noise, sensor fusion, and multi-camera tracking remain optional research
directions; they do not precede the agreed sequence by default.

Work incrementally: inspect before implementing, consider affected components and
regressions, validate a complete step, then explain results before proceeding.
Preserve the educational focus by documenting algorithmic choices and limits.
