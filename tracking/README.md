# Tracking Library

The `tracking/` directory contains the reusable algorithms, data structures, evaluation framework, and reporting components used throughout the autonomous perception platform.

The library was developed from first principles to emphasize modular software design, reusable components, and quantitative evaluation rather than relying on existing perception frameworks.

The tracking library is intentionally independent of the perception pipeline, allowing tracking functionality to be reused across multiple executables, benchmark scenarios, and future perception systems.

---

# Library Responsibilities

The tracking library is responsible for the complete object tracking workflow, including:

- Multi-object tracking
- Runtime-selectable data association
- State estimation
- Track lifecycle management
- Quantitative evaluation
- Benchmark reporting

Rather than implementing application-specific logic, the library provides reusable building blocks consumed by the perception pipeline and benchmark runner.

---

# Design Philosophy

The library follows several architectural principles.

## Modular Design

Each subsystem owns a single responsibility.

Examples include:

- Tracking
- Data association
- State estimation
- Evaluation
- Reporting

This separation minimizes coupling while improving maintainability and extensibility.

---

## Reusable Components

Tracking algorithms are implemented independently of executable programs.

The perception pipeline consumes the tracking library rather than implementing tracking algorithms directly.

This allows the same tracking components to be reused across multiple applications and benchmark workflows.

---

## Quantitative Evaluation

Evaluation is treated as a first-class subsystem rather than an afterthought.

Tracking quality is measured using reproducible quantitative metrics instead of relying solely on visual inspection.

---

# Library Architecture

```text
                    Frame Detections
                            │
                            ▼
                    State Prediction
                            │
                            ▼
                    Data Association
                            │
                            ▼
                     Kalman Correction
                            │
                            ▼
                   Track Management
                            │
                            ▼
                      Evaluation
                            │
                            ▼
                       Reporting
```

Each stage performs one well-defined responsibility before passing results to the next subsystem.

---

# Core Components

## Tracker Screenshot

<p align="center">
    <img
        src="../docs/images/tracking_demo/tracker_frame_08.png"
        alt="Tracker Frame 8 of Crossing Demo"
        width="750">
</p>

<p align="center">
    <em>
        Tracker visualization showing predicted positions, corrected state estimates, Kalman corrections, estimated velocities,
        and persistent track identities during the crossing benchmark
    </em>
</p>


## Tracking

Responsible for maintaining persistent object identities across sequential frames.

Responsibilities include:

- Track creation
- Track deletion
- Observation history
- Missed-frame handling
- Track lifecycle management

---

## Data Association

Provides interchangeable association algorithms.

Current implementations include:

- KD-tree accelerated Greedy association
- Hungarian optimal assignment

Association algorithms are runtime selectable through the project configuration.

---

## State Estimation

Implements a constant-velocity Kalman Filter responsible for:

- State prediction
- Measurement correction
- Velocity estimation
- Prediction error tracking

The Kalman filter operates independently of the association algorithm.

---

## Evaluation Framework

Measures tracking quality using quantitative metrics.

Current metrics include:

- Identity switches
- Track fragmentations
- Average track continuity
- Identity preservation rate
- Prediction error

Evaluation is performed independently of the tracking implementation, allowing different tracking approaches to be compared consistently.

Matching, units, gap handling, and the sequence identity score are defined in
[Evaluation Matching and Metrics](../docs/EVALUATION_METRICS.md).

---

## Reporting Framework

Generates structured experiment artifacts.

Current outputs include:

- Track history CSV
- Frame state CSV
- Evaluation report (Markdown)
- Benchmark report (CSV)
- Aggregated benchmark results (CSV)
- Aggregated benchmark summary (Markdown)

The reporting framework separates machine-readable outputs from human-readable documentation.

---

# Directory Structure

```text
tracking/

association.*
benchmark_results_export.*
config.*
csv_aggregator.*
csv_report_export.*
evaluation.*
ground_truth_reader.*
hungarian.*
identity_evaluator.*
kalman_filter.*
kdtree.*
metrics.*
report_export.*
tracker.*
types.*
README.md
```

---

# Tracking Workflow

The tracking library processes detections using the following workflow.

```text
Frame Detections
        │
        ▼
Prediction
        │
        ▼
Association
        │
        ▼
Kalman Update
        │
        ▼
Track Management
        │
        ▼
Evaluation
        │
        ▼
Reporting
```

Each subsystem consumes the output of the previous stage while remaining logically independent.

---

# Public Interfaces

The tracking library exposes reusable interfaces for:

- KD-tree nearest-neighbor search
- Data association
- Kalman filtering
- Multi-object tracking
- Ground truth loading
- Identity evaluation
- Benchmark evaluation
- Report generation

These interfaces are consumed by the perception pipeline while remaining independent of application-specific logic.

---

# Testing

The tracking library is validated through independent C++ test executables.

Current validation includes:

- Hungarian assignment
- Cost matrix generation
- Ground truth parsing
- Identity evaluation
- Evaluation framework
- Benchmark CSV aggregation

All test executables are built through the project's CMake build system and are located in:

```text
bin/tests/
```

---

# Future Extensions

The modular architecture was intentionally designed to support future tracking improvements.

Planned extensions include:

- Mahalanobis gating
- Constant-acceleration motion model
- Adaptive tracking parameters
- Additional association strategies
- Sensor fusion
- Learned motion models

These additions can be incorporated without requiring major architectural changes to the existing tracking library.

---

# Related Documentation

- [Repository Overview](../README.md)
- [Project Architecture](../docs/PROJECT_ARCHITECTURE.md)
- [Perception Pipeline](../perception_pipeline/README.md)
- [Developer Guide](../docs/DEVELOPER_GUIDE.md)