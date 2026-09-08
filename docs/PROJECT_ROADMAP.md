# Project Roadmap

This document outlines the planned evolution of the autonomous perception platform beyond Version 1.0.

The project follows an incremental, milestone-driven development philosophy where each version builds upon a stable architectural foundation while preserving modularity, reproducibility, and quantitative evaluation.

---

# Vision

The long-term vision of this repository is to evolve from a synthetic multi-object tracking platform into a modular perception system capable of processing real-world sensor data while maintaining a strong emphasis on software architecture and first-principles implementation.

Each milestone introduces new capabilities without fundamentally changing the underlying architecture.

---

# Version 1.0 — Completed

Version 1.0 establishes the foundation of the platform.

Major accomplishments include:

## Modern C++

- Modern C++ fundamentals
- Modular software architecture
- CMake build system

## Data Structures

- KD-tree spatial indexing
- Recursive nearest-neighbor search

## Tracking

- Multi-object tracking
- Runtime-selectable association algorithms
- Track lifecycle management
- Constant-velocity Kalman filter

## Evaluation

- Identity switch evaluation
- Track fragmentation
- Track continuity
- Identity preservation
- Prediction error evaluation

## Benchmarking

- Scenario-based benchmark generation
- Automated benchmark runner
- Structured CSV reporting
- Markdown benchmark summaries

## Tooling

- Python visualization
- Debugging utilities
- Reproducible experiment workflow

---

# Version 2.0 — Planned

The next milestone focuses on expanding the perception capabilities of the platform.

## Motion Models

Planned improvements:

- Constant-acceleration Kalman filter
- Adaptive process noise
- Adaptive measurement noise

---

## Data Association

Future work includes:

- Mahalanobis gating
- Adaptive association thresholds
- Additional association algorithms

---

## Perception

Transition from synthetic detections toward real perception inputs.

Planned capabilities:

- OpenCV video input
- Video sequence processing
- Camera-based detections

---

## Benchmarking

Expand the benchmark suite with additional scenarios.

Examples include:

- Dense traffic
- Stop-and-go traffic
- High object density
- Long-duration tracking

---

## Visualization

Improve developer tooling through richer visualizations.

Potential improvements:

- Animated trajectory playback
- Interactive benchmark visualization
- Real-time tracker visualization

---

# Version 3.0 — Long-Term Research

Potential future directions include:

- YOLO-based object detection
- Multi-camera tracking
- Sensor fusion
- ROS integration
- Real-world datasets
- Learned motion models

These topics are exploratory and may evolve as the project grows.

---

# Guiding Principles

Future development will continue following the same engineering principles established during Version 1.0.

- Modular architecture
- Reusable components
- Quantitative evaluation
- Reproducible experimentation
- Incremental development
- First-principles implementation

These principles are considered core to the project and should remain consistent as additional capabilities are introduced.

---

# Success Criteria

Future milestones should continue improving the platform while preserving:

- Clean subsystem boundaries
- Independent testing
- Reproducible benchmarks
- Clear documentation
- Maintainable software architecture

New features should integrate into the existing architecture rather than replacing it whenever possible.

---

# Related Documentation

- [Repository Overview](../README.md)
- [Project Architecture](PROJECT_ARCHITECTURE.md)
- [Developer Guide](DEVELOPER_GUIDE.md)
- [Project Decisions](PROJECT_DECISIONS.md)