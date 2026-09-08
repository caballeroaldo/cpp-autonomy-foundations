# C++ Autonomy Foundations

A milestone-driven repository documenting my progression from learning modern C++ fundamentals to architecting and implementing a modular, production-inspired autonomous perception tracking and benchmarking platform.

Rather than relying on existing perception frameworks, every major component is implemented from first principles to develop a deeper understanding of the algorithms, software architecture, and engineering practices used in modern autonomous systems.

---

# Project Goals

This repository was created to strengthen the foundations required for software engineering roles in autonomous driving, robotics, and perception systems.

Major focus areas include:

- Modern C++ software engineering
- Data structures and algorithms
- Spatial search and nearest-neighbor queries
- Multi-object tracking
- State estimation
- Quantitative evaluation
- Benchmark automation
- Software architecture and modular design

## Why This Project?

Many perception projects rely heavily on existing frameworks and libraries.

The objective of this repository is different.

Every major component—from spatial indexing to state estimation, evaluation, benchmarking, and reporting—is implemented from first principles to develop a deeper understanding of the algorithms, software architecture, and engineering practices used in modern autonomous perception systems.

The emphasis is not only on building working software, but also on understanding how these systems are designed, evaluated, and maintained.

---
## Project Preview

<p align="center">
    <img
        src="docs/images/tracking_demo/tracking_demo_crossing.gif"
        alt="Autonomous Perception Tracking Demo"
        width="750">
</p>

<p align="center">
    <em>
        Crossing benchmark demonstrating persistent multi-object tracking using
        Hungarian assignment and Kalman filter state estimation.
    </em>
</p>

---

# Repository Progression

One of the goals of this repository is to document the progression from learning the language to applying it to increasingly complex engineering systems.

```text
Modern C++ Fundamentals
            │
            ▼
Data Structures & Algorithms
            │
            ▼
Spatial Search (KD-Tree)
            │
            ▼
Multi-Object Tracking
            │
            ▼
Kalman Filter State Estimation
            │
            ▼
Evaluation Framework
            │
            ▼
Benchmark Automation
            │
            ▼
Autonomous Perception Platform
```

Each milestone builds upon the previous one while emphasizing modular software design and reproducible experimentation.

---

# Repository Structure

```text
cpp-autonomy-foundations/

├── basics/                 # Modern C++ language fundamentals
├── data_structures/         # Foundational algorithms and data structures
├── tracking/                # Reusable tracking and evaluation library
├── perception_pipeline/     # End-to-end perception executable
│   └── frames/              # Synthetic benchmark datasets
├── tests/                   # Standalone C++ validation programs
├── tools/                   # Dataset generation and visualization utilities
├── docs/                    # Architecture and developer documentation
├── output/                  # Generated benchmark artifacts
├── bin/                     # Production and test executables
└── README.md
```

## Technology Stack

### Languages

- C++17
- Python 3

### Libraries

- Eigen
- Matplotlib

### Build System

- CMake

### Core Algorithms

- KD-Tree
- Hungarian Assignment
- Greedy Association
- Constant-Velocity Kalman Filter

### Engineering

- Modular Software Architecture
- Benchmark Automation
- Quantitative Evaluation

---

# Major Components

## Basics

Modern C++ programming exercises covering language fundamentals, problem solving, and object-oriented programming.

## Data Structures

Implementations of spatial search algorithms including a recursive 2D KD-tree used by the perception pipeline.

## Tracking Library

A reusable tracking framework implementing:

- Multi-object tracking
- KD-tree nearest-neighbor association
- Hungarian optimal assignment
- Constant-velocity Kalman filtering
- Track lifecycle management
- Quantitative evaluation
- Benchmark reporting

See: `tracking/README.md`

---

## Perception Pipeline

A modular perception pipeline that processes sequential frame detections, maintains object identities across time, evaluates tracking performance, and generates reproducible benchmark artifacts.

Major capabilities include:

- Runtime-selectable association algorithms
- Kalman filter state estimation
- Scenario-based benchmark datasets
- Quantitative evaluation metrics
- Automated benchmark execution
- CSV and Markdown report generation
- Python visualization tools

See: `perception_pipeline/README.md`

---

# Key Engineering Highlights

- Modular C++ perception pipeline built from first principles
- Runtime-selectable Greedy and Hungarian data association
- Custom KD-tree nearest-neighbor search
- Constant-velocity Kalman filter tracking
- Identity-switch and fragmentation evaluation
- Automated benchmark runner
- Structured CSV and Markdown reporting
- CMake-based build system
- Python visualization and debugging tools

---
## Quick Start

### Configure

```bash
cmake -S . -B build
```

### Build

```bash
cmake --build build
```

### Run

```bash
./bin/perception_pipeline \
perception_pipeline/frames/prediction_demo_clean \
hungarian
```

---

# Documentation

Additional project documentation is available in:

- [Project Architecture](docs/PROJECT_ARCHITECTURE.md)
- [Tracking Library](tracking/README.md)
- [Perception Pipeline](perception_pipeline/README.md)
- [Developer Guide](docs/DEVELOPER_GUIDE.md)
- [Project Decisions](docs/PROJECT_DECISIONS.md)
- [Project Roadmap](docs/PROJECT_ROADMAP.md)

---
## Version 1.0

Completed:

- Modern C++ foundations
- Spatial search
- Multi-object tracking
- Kalman filter state estimation
- Hungarian assignment
- Quantitative evaluation framework
- Automated benchmark platform
- Engineering tooling and CMake migration


## Version 2.0 Roadmap

Planned future work includes:

- OpenCV video input
- YOLO-based object detection
- Mahalanobis gating
- Constant-acceleration motion model
- ROS integration
- Sensor fusion
- Real-world perception datasets

---

# Philosophy

This repository emphasizes understanding systems from first principles before introducing third-party frameworks.

The objective is not only to build working software, but also to understand the engineering decisions, software architecture, and evaluation methodologies behind modern autonomous perception systems.