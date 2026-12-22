# Unified Detection Input

Status: complete and closed. Implementation, local regression comparisons,
documentation review, and CI configuration verification are complete. The user
confirmed passing Ubuntu and macOS CI jobs for this interface.

The implementation is recorded in commit `ee94eaa`. Hosted results are recorded
from the user's confirmation; run URLs were not supplied.

## Contract and ownership

`perception_pipeline/detection_source.hpp` defines:

- `DetectionFrame`: an owned frame number and ordered `std::vector<Point>`.
- `DetectionSource`: an abstract `next()` operation returning
  `std::optional<DetectionFrame>`, with a virtual destructor.

| Outcome from `next()` | Meaning |
| --- | --- |
| A frame containing detections | Process that frame once |
| A frame with an empty detection vector | Valid tick with no detections; predict and age tracks |
| `std::nullopt` | End of sequence; subsequent calls also return EOF |
| An exception | Input failure; no partial frame is returned; reconstruct the source |

Producers must validate nonnegative frame numbers, consecutive numbering after
the first frame, and finite coordinates before returning a frame. The abstract
interface documents these obligations; concrete sources enforce them. One frame
advances the current tracker by one time unit, regardless of the first frame
number. Timestamps and variable time steps are not part of this interface.

Returned frames own their point vectors and remain valid after subsequent reads
or source destruction. Detection order is preserved because tracker match indices
refer to that vector. Points use one consistent 2D coordinate system per sequence;
the interface does not convert between image pixels and physical coordinates.

## Text-directory source and pipeline

`TextDirectoryDetectionSource` snapshots and validates numbered filenames at
construction, resolves their paths, and reads their contents lazily through
`loadFrame()`. The filename set is fixed; file contents are not snapshotted.
Later working-directory changes do not redirect reads, and newly added files do
not extend the sequence. Missing files and malformed contents fail when read.

The adapter preserves the [file-input rules](PIPELINE_WORKFLOW.md): numeric order,
arbitrary nonnegative starting numbers, consecutive unique numbers, exactly two
finite coordinates per nonblank line, and explicit empty files for missed
detections. A directory with no frame files is invalid. Unrelated files and
non-file directory entries are ignored; malformed frame-prefixed `.txt` filenames
are rejected. A read failure invalidates the instance even if the file is repaired.

Main constructs the concrete source, then consumes the abstract interface:

```cpp
TextDirectoryDetectionSource textSource(frameFolder);
DetectionSource& source = textSource;

while (const auto frame = source.next()) {
    const auto result = tracker.processFrame(frame->frameNumber, frame->detections);
    // Main handles diagnostics, result accumulation, evaluation, and exports.
}
```

The source supplies detections only. Ground-truth loading and experiment reporting
remain in main, and `MultiObjectTracker` retains its existing API. Frame headers
are printed after successful reads, so malformed frames fail before their header.
File/line diagnostics and completion-marker invalidation remain available.

The contract header has no Eigen or OpenCV dependency. The text source and parser
are compiled into the pipeline and the concrete source test target; they are not
part of `tracking_core`. No video reader or object detector is implemented here.

## Validation and completed acceptance

The local Release build passed all 60 tests, including five in-memory contract
cases, nine text-directory source cases, and visualization integration. All 14
benchmarks passed after integration. Against a fresh pre-integration run, all
65 track-history and 14 frame-state CSVs were byte-identical, and all non-timing
CSV/Markdown report values matched. Only total and average association runtime
fields were excluded. See the [test guide](../tests/README.md) for commands.

The [CI workflow](../.github/workflows/ci.yml) already runs on `ubuntu-latest` and
`macos-latest`, with platform C++/Eigen dependencies, Python 3.12, plotting
dependencies, Release builds, tests, benchmarks, a real GIF, and a tracked-file
cleanliness check. Its configure command was verified locally, discovering all
60 tests, including all 14 detection-input cases and visualization. This local
configuration check used the existing local Python environment; it does not
substitute for either hosted job. No workflow changes were required.

Cross-platform acceptance is complete:

| Check | Result |
| --- | --- |
| Ubuntu CI for the unified detection input interface | Passed, user-confirmed |
| macOS CI for the unified detection input interface | Passed, user-confirmed |
| Full local test profile | 60/60 passed, including 14 detection-input cases |
| Local benchmark experiments | 14/14 passed |
| Tracking CSVs against fresh pre-integration baseline | 79/79 byte-identical |
| Non-timing CSV/Markdown report values | Identical |

The accepted workflow covers Release builds, the 60-test profile, all 14 benchmark
experiments, GIF rendering, and the tracked-file check. These results are for the
interface milestone, separate from the earlier tracker-extraction acceptance.

CI executes the benchmarks but does not compare against the saved local baseline.
The exact-output comparison above is local evidence, not a claim that different
compilers or Eigen versions produce identical floating-point text.

No interface acceptance work remains. At closure, tracking robustness was the
next roadmap item. Its implementation and local review are now complete; see the
[robustness validation record](TRACKING_ROBUSTNESS_VALIDATION.md) for changed
metrics and remaining hosted acceptance. The milestones have separate CI evidence.
