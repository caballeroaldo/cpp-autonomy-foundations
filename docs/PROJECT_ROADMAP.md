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

The unified detection-input design is approved. Steps 1 through 3 are complete:
`DetectionFrame`, `DetectionSource`, and `TextDirectoryDetectionSource` are
implemented, with five in-memory contract cases and nine concrete source cases.
Main now consumes the source interface instead of discovering and reading files
directly. All 60 local tests and all 14 benchmark experiments passed. Compared
with a fresh pre-integration run, all 79 tracking CSVs were byte-identical and
all non-timing CSV/Markdown report values were unchanged. Step 4's documentation
review and CI configuration verification are complete. Both hosted jobs for the
interface revision remain pending; the [acceptance guide](DETECTION_INPUT.md)
lists the completion checks. Earlier tracker-extraction CI results do not close
this milestone.

The development sequence is:

1. Extract reusable tracking orchestration from the perception executable — complete.
2. Define a unified detection input interface — implemented and integrated; final acceptance pending.
3. Improve tracking robustness through gating, track confirmation, and lifecycle management.
4. Integrate OpenCV video ingestion.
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
