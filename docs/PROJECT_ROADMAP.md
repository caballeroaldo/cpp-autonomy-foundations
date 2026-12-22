# Project Roadmap

The Version 1.0 audit repaired tests, Hungarian assignment state/empty inputs,
evaluation semantics, frame processing, artifact freshness, failure handling,
build configuration, and Python tools. The audit is closed following local
validation and user-confirmed passing Ubuntu and macOS CI jobs. The
[audit record](V1_AUDIT.md) documents the evidence and remaining scope limits.

The orchestration extraction is in progress: shared result types, the
`MultiObjectTracker` implementation, pipeline integration, and dedicated direct
unit tests are implemented. Final regression/benchmark and CI acceptance remain next.

The development sequence is:

1. Extract reusable tracking orchestration from the perception executable where needed.
2. Define a unified detection input interface.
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
