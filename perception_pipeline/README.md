# Perception Pipeline

The perception pipeline is the primary executable of the autonomous perception platform.

It is responsible for orchestrating the complete perception workflow by loading benchmark datasets, configuring the tracking library, processing sequential frame detections, evaluating tracking performance, and exporting structured experiment artifacts.

Rather than implementing tracking algorithms directly, the perception pipeline coordinates the reusable tracking library to create a configurable, reproducible experimentation platform.

---

# Executable Responsibilities

The perception pipeline is responsible for:

- Loading frame-based benchmark datasets
- Configuring runtime tracking parameters
- Selecting the desired data association algorithm
- Executing the tracking workflow
- Running quantitative evaluation
- Exporting experiment artifacts
- Supporting reproducible benchmark execution

The executable intentionally delegates tracking, state estimation, evaluation, and reporting logic to the reusable `tracking/` library.

---

# Runtime Workflow

The perception pipeline follows the workflow below.

```text
Frame Files
      │
      ▼
Frame Loader
      │
      ▼
Tracking Library
      │
      ▼
Evaluation
      │
      ▼
Report Export
      │
      ▼
Output/
```

Each stage performs one well-defined responsibility while remaining independent of the surrounding components.

---

# Inputs

The perception pipeline consumes sequential frame detections stored in benchmark datasets.

Current datasets include:

```text
perception_pipeline/
└── frames/
      prediction_demo_clean/
      prediction_demo_noisy/
      acceleration_demo/
      curved_demo/
      occlusion_demo/
      false_detection_demo/
      crossing_demo/
```

Each dataset represents a specific tracking scenario designed for reproducible experimentation.

---

# Runtime Configuration

The perception pipeline supports runtime selection of the data association algorithm.

Example:

```bash
./bin/perception_pipeline \
    perception_pipeline/frames/prediction_demo_clean \
    hungarian
```

Currently supported association methods:

- Greedy (KD-tree accelerated)
- Hungarian optimal assignment

This allows different tracking strategies to be evaluated without recompiling the project.

---

The [Frame Processing and Artifact Completion](../docs/PIPELINE_WORKFLOW.md)
contract defines empty frames, numeric frame ordering, state exports, output
freshness, and failure handling.

# Generated Artifacts

Each pipeline execution exports structured artifacts for analysis and visualization.

Current outputs include:

- Track history (`track_*.csv`)
- Frame state (`frame_data.csv`)
- Evaluation report (`metrics.md`)
- Benchmark report (`benchmark_report.csv`)

These artifacts support both human-readable inspection and machine-readable benchmarking.

## Trajectory Plot

<p align="center">
    <img
        src="../docs/images/tracking_demo/trajectory_plot_crossing.png"
        alt="Trajectory Plot for Crossing Demo"
        width="750">
</p>

<p align="center">
    <em>
        Trajectory visualization generated from the crossing benchmark. Each trajectory represents the corrected
        Kalman filter state estimate maintained throughout the sequence.
    </em>
</p>

---

# Output Directory Structure

Each experiment stores its outputs independently.

```text
output/

prediction_demo_clean/

    greedy/
        track_0.csv
        track_1.csv
        frame_data.csv
        metrics.md
        benchmark_report.csv

    hungarian/
        track_0.csv
        track_1.csv
        frame_data.csv
        metrics.md
        benchmark_report.csv
```

This organization allows experiments to remain reproducible while preventing outputs from different runs from overwriting one another.

---

# Benchmark Integration

The perception pipeline may be executed directly or as part of the automated benchmark workflow.

When executed through the benchmark runner, the pipeline is responsible for processing one experiment while exporting the corresponding evaluation artifacts.

The benchmark runner then aggregates these individual experiment reports into repository-wide benchmark summaries.

---

# Relationship to the Tracking Library

The perception pipeline consumes the reusable tracking library.

Responsibilities are intentionally separated.

The tracking library provides:

- Tracking algorithms
- Data association
- State estimation
- Evaluation
- Reporting

The perception pipeline provides:

- Runtime configuration
- Dataset loading
- Workflow orchestration
- Experiment execution

This separation allows the tracking library to remain reusable while keeping the executable focused on coordinating the overall perception workflow.

---

# Running the Pipeline

Configure and build the project:

```bash
cmake -S . -B build
cmake --build build
```

Run the perception pipeline:

```bash
./bin/perception_pipeline \
    perception_pipeline/frames/prediction_demo_clean \
    hungarian
```

---

# Future Extensions

The executable architecture was designed to support future perception capabilities, including:

- OpenCV video input
- YOLO-based object detection
- Real-world sensor streams
- Additional association algorithms
- Alternative motion models
- Sensor fusion

Because tracking functionality is implemented within the reusable tracking library, these additions can be incorporated without requiring major architectural changes to the executable.

---

# Related Documentation

- [Repository Overview](../README.md)
- [Project Architecture](../docs/PROJECT_ARCHITECTURE.md)
- [Tracking Library](../tracking/README.md)
- [Developer Guide](../docs/DEVELOPER_GUIDE.md)