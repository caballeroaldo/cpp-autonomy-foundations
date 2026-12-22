# Project Roadmap

The Version 1.0 audit repaired tests, Hungarian assignment state/empty inputs,
evaluation semantics, frame processing, artifact freshness, failure handling,
build configuration, and Python tools. The [audit record](V1_AUDIT.md) distinguishes
completed local validation from pending Linux execution.

The next development sequence is:

1. Review the Version 1.0 audit results and run the Linux CI job when available.
2. Extract reusable tracking orchestration from the perception executable where needed.
3. Define a unified detection input interface.
4. Improve tracking robustness through gating, track confirmation, and lifecycle management.
5. Integrate OpenCV video ingestion.
6. Integrate a pretrained YOLO detector using ONNX.
7. Extend evaluation to annotated real-world driving datasets.
8. Validate the Linux robotics workflow and introduce ROS 2.
9. Investigate CUDA, TensorRT, and NVIDIA DRIVE technologies.

Steps after the audit are planned, not implemented. Constant-acceleration models,
adaptive noise, sensor fusion, and multi-camera tracking remain optional research
directions; they do not precede the agreed sequence by default.

Work incrementally: inspect before implementing, consider affected components and
regressions, validate a complete step, then explain results before proceeding.
Preserve the educational focus by documenting algorithmic choices and limits.
