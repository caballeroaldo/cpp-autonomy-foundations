# Developer Guide

This document describes how to build, run, test, benchmark, and extend the autonomous perception platform.

It is intended for developers working on the project rather than users exploring the repository.


# Development Philosophy

This project follows an incremental development methodology:
1. Implement one feature
2. Build
3. Validate
4. Refactor
5. Document

This approach was used consistently throughout the project to maintain stability while introducing new functionality

---

# Prerequisites

The project currently requires:

- C++17 compatible compiler
- CMake (3.20 or newer)
- Eigen 3
- Python 3 (visualization and dataset generation)

Recommended development environment:

- macOS or Linux
- Clang or GCC
- Visual Studio Code

---

# Building the Project

Configure the build:

```bash
cmake -S . -B build
```

Build all targets:

```bash
cmake --build build
```

Production executables are generated in:

```text
bin/
```

Test executables are generated in:

```text
bin/tests/
```

---

# Running the Perception Pipeline

The perception pipeline processes a single benchmark dataset using a selected association algorithm.

Example:

```bash
./bin/perception_pipeline \
    perception_pipeline/frames/prediction_demo_clean \
    hungarian
```

Supported association methods:

- greedy
- hungarian

Each execution exports experiment artifacts into the configured output directory.

---

# Running the Benchmark Suite

The benchmark runner automates execution across every benchmark dataset and supported association strategy.

Run:

```bash
./bin/benchmark_runner
```

The benchmark runner will:

- Execute every benchmark dataset
- Run every supported association algorithm
- Export per-experiment reports
- Aggregate benchmark results
- Generate repository-wide benchmark summaries

Generated outputs include:

- Benchmark CSV summaries
- Markdown benchmark reports

---

Benchmark failures return a nonzero exit status. Partial summaries contain only
successful experiments from the current invocation and are labeled in Markdown.
See [Frame Processing and Artifact Completion](PIPELINE_WORKFLOW.md) for the
completion-marker contract, output ownership, and failure behavior.

# Running Individual Tests

Individual validation programs are available in:

```text
bin/tests/
```

Examples:

```bash
./bin/tests/test_hungarian

./bin/tests/test_identity_evaluator

./bin/tests/test_ground_truth_reader
```

These tests validate individual library components independently of the perception pipeline.

---

# Repository Layout

```text
cpp-autonomy-foundations/

basics/

data_structures/

tracking/

perception_pipeline/

tests/

tools/

docs/

output/

bin/
```

Each directory has a single responsibility and is documented independently.

---

# Common Development Workflow

A typical development cycle follows the workflow below.

```text
Modify Source Code
        │
        ▼
Build Project
        │
        ▼
Run Individual Tests
        │
        ▼
Run Perception Pipeline
        │
        ▼
Run Benchmark Suite
        │
        ▼
Review Generated Reports
```

This workflow encourages incremental validation before running full benchmark experiments.

---

# Adding a New Benchmark Dataset

To add a benchmark:

1. Generate a new frame sequence.
2. Generate the corresponding ground-truth file.
3. Add the dataset under:

```text
perception_pipeline/frames/
```

4. Register the dataset in:

```text
benchmark_runner.cpp
```

The benchmark runner will automatically include the new experiment during execution.

---

# Adding a New Association Algorithm

The tracking library is designed to support interchangeable association strategies.

Adding a new algorithm typically involves:

1. Implementing the algorithm within the tracking library.
2. Registering the algorithm in the runtime configuration.
3. Updating the perception pipeline runtime selection.
4. Adding benchmark coverage.
5. Comparing results against existing algorithms.

The benchmarking workflow allows new approaches to be evaluated without modifying the surrounding pipeline.

---

# Debugging

Subsystem-specific debug macros are available throughout the project.

Current debug categories include:

- HUNGARIAN_DEBUG
- KALMAN_DEBUG
- TRACK_HISTORY_DEBUG

These provide detailed algorithm diagnostics while keeping normal execution output concise.

---

# Troubleshooting

Common issues include:

### CMake configuration

Reconfigure the project:

```bash
cmake -S . -B build
```

Rebuild:

```bash
cmake --build build
```

---

### Missing benchmark artifacts

Run the benchmark suite again:

```bash
./bin/benchmark_runner
```

---

### Visualization updates

Visualization tools are located in:

```text
tools/
```

Generated artifacts are stored under:

```text
output/
```

---

# Related Documentation

- [Repository Overview](../README.md)
- [Project Architecture](PROJECT_ARCHITECTURE.md)
- [Tracking Library](../tracking/README.md)
- [Perception Pipeline](../perception_pipeline/README.md)
- [Project Decisions](PROJECT_DECISIONS.md)