# Project Architecture

## Overview

The C++ Autonomy Foundations repository is organized as a modular, production-inspired autonomous perception tracking platform. The project was developed incrementally, beginning with modern C++ fundamentals and progressing toward a complete perception, evaluation, and benchmarking workflow.

The architecture emphasizes:

- Modular subsystem design
- Separation of responsibilities
- Reusable components
- Quantitative evaluation
- Reproducible benchmarking
- Extensibility for future perception systems

Rather than relying on existing perception frameworks, every major subsystem is implemented from first principles to develop a deeper understanding of the algorithms and software architecture used in modern autonomous systems.

---

# Architectural Principles

The project is built around several guiding principles.

## Single Responsibility

Each subsystem owns one well-defined responsibility.

Examples include:

- Tracking
- Evaluation
- Benchmark orchestration
- Reporting
- Visualization

This minimizes coupling while improving maintainability.

---

## Modular Design

Reusable functionality is implemented independently of executable programs.

Examples:

- Tracking algorithms reside in the reusable `tracking/` library.
- The perception pipeline consumes the tracking library.
- The benchmark runner orchestrates experiments.
- Reporting utilities operate independently of tracking.

---

## Reproducible Experimentation

Every benchmark produces deterministic outputs.

Generated artifacts include:

- Track histories
- Frame state data
- Evaluation metrics
- Benchmark reports
- Aggregate benchmark summaries

This allows algorithmic changes to be evaluated quantitatively.

---

## First-Principles Implementation

Major components are implemented from scratch, including:

- KD-tree spatial indexing
- Hungarian assignment
- Constant-velocity Kalman filter
- Multi-object tracking
- Evaluation framework
- Benchmark automation

The goal is to understand both implementation details and system-level software architecture.

---

# Repository Architecture

```text
cpp-autonomy-foundations/

├── basics/
├── data_structures/
├── tracking/
├── perception_pipeline/
├── tests/
├── tools/
├── docs/
├── output/
└── bin/
```

Each directory has a single responsibility.

| Directory | Responsibility |
|-----------|----------------|
| basics | Modern C++ fundamentals |
| data_structures | Core algorithms and spatial data structures |
| tracking | Reusable tracking and evaluation library |
| perception_pipeline | End-to-end perception executable |
| tests | Standalone validation programs |
| tools | Dataset generation and visualization utilities |
| docs | Technical documentation |
| output | Generated benchmark artifacts |
| bin | Production and test executables |

---

# High-Level System Architecture

```text
                   Benchmark Runner
                          │
                          ▼
                 Perception Pipeline
                          │
        ┌─────────────────┼─────────────────┐
        ▼                 ▼                 ▼
   Frame Loader      Tracking Library   Evaluation
                          │                 │
                          ▼                 ▼
                    Report Export     Benchmark Report
                          │
                          ▼
                        Output/
```

The benchmark runner executes experiments.

The perception pipeline processes frame data.

The tracking library maintains object identities across time.

The evaluation subsystem measures tracking quality.

The reporting subsystem exports structured artifacts for later analysis.

---

# Core Components

## Tracking Library

The tracking library contains reusable algorithms used by the perception pipeline.

Responsibilities include:

- KD-tree nearest-neighbor search
- Greedy association
- Hungarian assignment
- Kalman filter state estimation
- Track lifecycle management
- Quantitative evaluation
- Report generation

The tracking library is intentionally independent of the executable pipeline.

---

## Perception Pipeline

The perception pipeline is the primary executable.

Responsibilities include:

- Frame ingestion
- Runtime configuration
- Tracker execution
- Evaluation
- Report generation

The pipeline consumes reusable tracking components without implementing tracking algorithms directly.

---

## Benchmark Runner

The benchmark runner automates experimentation.

Responsibilities include:

- Executing benchmark scenarios
- Running multiple association strategies
- Aggregating benchmark results
- Generating repository-wide benchmark reports

The benchmark runner does not perform tracking.

It orchestrates experiments.

---

## Evaluation Framework

The evaluation subsystem measures tracking quality.

Metrics include:

- Identity switches
- Fragmentations
- Track continuity
- Identity preservation
- Prediction error

Evaluation is independent of both tracking algorithms and benchmark orchestration.

---

## Reporting Pipeline

Every experiment produces structured artifacts.

```text
Track Histories (.csv)

↓

Frame Data (.csv)

↓

Evaluation Report (.md)

↓

Benchmark Report (.csv)

↓

Benchmark Results (.csv)

↓

Benchmark Results (.md)
```

Markdown provides human-readable summaries.

CSV provides machine-readable data for future tooling.

---

# Data Flow

The perception workflow follows a layered architecture.

```text
Scenario Generation
        │
        ▼
Frame Files
        │
        ▼
Frame Loader
        │
        ▼
Kalman Prediction
        │
        ▼
Data Association
        │
        ▼
Tracker Update
        │
        ▼
Evaluation
        │
        ▼
Reporting
        │
        ▼
Visualization
```

Each stage consumes the output of the previous stage while remaining logically independent.

---

# Build Architecture

The project uses CMake as its build system.

Production executables:

```text
bin/

    perception_pipeline

    benchmark_runner
```

Test executables:

```text
bin/tests/

    test_cost_matrix

    test_csv_aggregator

    test_evaluation

    test_ground_truth_reader

    test_hungarian

    test_identity_evaluator
```

The build system supports incremental compilation while preserving a clean separation between source code and generated artifacts.

---

# Version 2 Architecture

The current architecture intentionally separates perception infrastructure from future sensor integration.

Planned extensions include:

- OpenCV video input
- YOLO-based object detection
- Mahalanobis gating
- Constant-acceleration motion model
- Sensor fusion
- ROS integration

The existing modular architecture was designed to accommodate these additions without requiring major structural changes.

---

# Related Documentation

Subsystem documentation:

- [Repository Overview](../README.md)
- [Tracking Library](../tracking/README.md)
- [Perception Pipeline](../perception_pipeline/README.md)

Development documentation:

- [Developer Guide](DEVELOPER_GUIDE.md)
- [Project Decisions](PROJECT_DECISIONS.md)
- [Project Roadmap](PROJECT_ROADMAP.md)