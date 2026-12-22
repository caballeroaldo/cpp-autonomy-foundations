# Project Decisions

This document records the major architectural decisions made during the development of the autonomous perception platform.

Rather than documenting implementation details, this document explains the reasoning behind the project's design and the tradeoffs considered throughout development.

---

# AD-001 — Reusable Tracking Components

## Decision

Keep reusable association, estimation, evaluation, and reporting functions in `tracking/`.

Post-audit extraction: `MultiObjectTracker` now owns filter sequencing, IDs,
metrics, and lifecycle state. The `tracking_core` static target contains the
orchestrator and its tracking dependencies; the pipeline and relevant tests link
it. File input, evaluation, reporting, and presentation remain outside the class.
Direct tracker tests, local regression/benchmark comparisons, and cross-platform
acceptance are complete. The extraction is closed; see the
[closure record](MULTI_OBJECT_TRACKER_EXTRACTION.md) and
[architecture](PROJECT_ARCHITECTURE.md).

## Motivation

The perception pipeline should orchestrate tracking rather than implement tracking algorithms.

Separating reusable components supports direct testing and clear ownership of tracking state.

## Benefits

- Clear separation of responsibilities
- Independent unit testing
- Reusable tracking components
- Simplified perception pipeline

---

# AD-002 — Runtime-Selectable Association Algorithms

## Decision

Support runtime selection between Greedy KD-tree association and Hungarian optimal assignment.

## Motivation

The perception pipeline should compare multiple association strategies without requiring recompilation.

## Benefits

- Direct algorithm comparison
- Reproducible experimentation
- Extensible architecture for future association methods

---

# AD-003 — Quantitative Evaluation as a First-Class Component

## Decision

Implement evaluation as an independent subsystem rather than embedding metrics directly into the tracker.

## Motivation

Tracking performance should be evaluated independently of the tracking implementation.

Separating evaluation improves maintainability while supporting future tracking algorithms.

## Benefits

- Reusable evaluation framework
- Algorithm-independent metrics
- Consistent benchmarking

---

# AD-004 — Structured Reporting

## Decision

Separate structured data from presentation.

CSV files serve as the canonical machine-readable output.

Markdown reports provide human-readable summaries.

## Motivation

Structured data enables automation while Markdown improves readability.

Each format serves a different audience.

## Benefits

- Benchmark automation
- Future scripting support
- Human-readable reports

---

# AD-005 — Benchmark Runner as an Orchestrator

## Decision

Implement the benchmark runner as an orchestration tool rather than embedding benchmark logic inside the perception pipeline.

## Motivation

The perception pipeline should execute one experiment.

The benchmark runner should coordinate many experiments.

## Benefits

- Clear separation of workflow
- Independent benchmarking
- Simplified experimentation

---

# AD-006 — Repository Organization

## Decision

Separate source code, executables, documentation, tooling, and generated artifacts into dedicated top-level directories.

## Repository Layout

```text
basics/
data_structures/
tracking/
perception_pipeline/
tests/
tools/
docs/
build/                  # ignored executables and current results
output/                 # historical tracked examples
```

## Motivation

Each directory should have a single responsibility.

## Benefits

- Easier navigation
- Cleaner repository
- Scalable project organization

---

# AD-007 — Build System

## Decision

Adopt CMake as the project's build system.

## Motivation

Manual compilation became increasingly difficult as the project expanded.

CMake centralizes build configuration while supporting incremental compilation.

Audit update: build outputs stay under the selected binary directory; Eigen uses
its imported CMake target, CTest discovers validation programs, and `BUILD_TESTING`
controls tests. Python rendering dependencies and full-test setup are documented
in the [Developer Guide](DEVELOPER_GUIDE.md).

## Benefits

- Reproducible builds
- Incremental compilation
- Simplified project maintenance

---

# AD-008 — Debug Output Strategy

## Decision

Separate operational output from algorithm diagnostics using subsystem-specific debug macros.

Current debug categories include:

- HUNGARIAN_DEBUG
- KALMAN_DEBUG
- TRACK_HISTORY_DEBUG

## Motivation

Normal execution should remain concise while preserving rich debugging capabilities.

## Benefits

- Cleaner runtime output
- Easier debugging
- Better developer experience

---

# AD-009 — Incremental Development Methodology

## Decision

Develop every subsystem incrementally.

Each feature follows the workflow:

```text
Design

↓

Implement

↓

Build

↓

Validate

↓

Refactor

↓

Document
```

## Motivation

Incremental development minimizes debugging complexity while maintaining a stable codebase.

## Benefits

- Smaller changes
- Easier debugging
- Stable architecture
- Continuous validation

---

# AD-010 — First-Principles Implementation

## Decision

Implement major perception components from first principles rather than relying on existing perception frameworks.

Examples include:

- KD-tree spatial indexing
- Hungarian assignment
- Kalman filtering
- Evaluation framework
- Benchmark automation

## Motivation

The primary objective of the repository is educational depth rather than rapid implementation.

Understanding the algorithms and architectural decisions is considered more valuable than using existing libraries.

## Benefits

- Stronger algorithmic understanding
- Improved software architecture experience
- Greater flexibility for future experimentation

---

# AD-011 — Detection Sources Independent of Tracking

## Decision

Represent tracker input as an owned `DetectionFrame` and expose sequential reads
through `DetectionSource::next()`. The text-directory source owns filename
discovery/validation and delegates parsing to `loadFrame()`. Main consumes the
interface, while ground truth, evaluation, and artifact publication remain outside
the source. The tracker continues accepting frame numbers and ordered points.

## Motivation

Separating input production from tracking permits direct source tests and future
adapters without changing the tracking update loop. Owned frames avoid borrowing
source buffers; an empty frame, EOF, and an exception have separate meanings.
Bounding boxes, detector metadata, and variable time steps remain later work.

Implementation, local validation, documentation, and cross-platform acceptance
are complete. The user confirmed passing Ubuntu and macOS CI jobs for the
interface; the milestone is closed. See the
[contract and closure record](DETECTION_INPUT.md).

---

# AD-012 — Gated Association, Confirmation, and Published Histories

## Decision

Use one inclusive squared-distance gate for both tracker methods. The gated
Hungarian wrapper permits unmatched inputs and maximizes valid cardinality before
minimizing distance. Associate confirmed tracks before tentative candidates.
Confirm after three consecutive observations by default; expire tentative tracks
on their first miss and confirmed tracks on their fourth consecutive miss.

Publish confirmed observations from the confirmation frame onward, retaining all
candidate states as diagnostics. Report the policy/configuration and lifecycle
counters alongside evaluation scores. Frame status is recorded causally and never
rewritten after confirmation.

## Motivation and validation

The policies reject implausible assignments and short-lived candidates while
preserving established tracks through short gaps. Confirmation introduces latency
and can hide pre-publication identity changes from published metrics; diagnostic
histories are therefore reviewed separately. Local validation passed 91 tests
and 14 benchmarks. The user confirmed passing Ubuntu and macOS CI jobs for
robustness, completing acceptance and closing the milestone. See the
[contract](TRACKING_ROBUSTNESS.md) and [metric/closure review](TRACKING_ROBUSTNESS_VALIDATION.md).

---

# Architectural Philosophy

The overall architecture is guided by several recurring principles.

- Single Responsibility
- Modular Design
- Reusable Components
- Reproducible Experimentation
- Quantitative Evaluation
- Incremental Development
- First-Principles Implementation

These principles shaped every major subsystem developed throughout the project.

---

# Related Documentation

- [Repository Overview](../README.md)
- [Project Architecture](PROJECT_ARCHITECTURE.md)
- [Developer Guide](DEVELOPER_GUIDE.md)
- [Project Roadmap](PROJECT_ROADMAP.md)
