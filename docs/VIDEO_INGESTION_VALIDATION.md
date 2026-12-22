# OpenCV Video Ingestion — Regression Review and Acceptance

Status: implementation and local step 4 validation are complete. Documentation
and CI configuration review are complete. The user reports passing tests in the
Ubuntu OFF/ON and macOS OFF configurations. Following the initial macOS ON loader
failure and CI correction, the subsequent supplied run passes 116/117 tests; only
the MJPEG order fixture's original-color comparison fails. Its test correction
passes locally and awaits a new hosted run. The milestone remains open.
Earlier milestone CI passes do not establish
acceptance for the new video code or workflow.

## Fresh local validation

Two new out-of-source Release builds used macOS 26.5.1 ARM64, Apple Clang 17.0.0,
CMake 4.4.3, Eigen 5.0.1, and Python 3.14.8 with visualization dependencies.
The enabled build used the workspace's OpenCV 4.13.0 development build, with the
built-in MJPEG backend; Homebrew was not modified. Both builds used parallelism 2
for compilation and CTest, matching the workflow.

| Check | Video OFF | Video ON |
| --- | ---: | ---: |
| Fresh Release configure/build | Passed | Passed |
| Full CTest profile, including visualization | 91/91 | 117/117 |
| Video entries: contract / decoder / CLI-artifact | Not built | 7 / 9 / 10 |
| Seven datasets, both association methods | 14/14 | 14/14 |
| Real crossing/Hungarian GIF | 10 frames | 10 frames |
| Existing pipeline/runner OpenCV linkage | None | None |

The OFF build set `CMAKE_DISABLE_FIND_PACKAGE_OpenCV=TRUE`; configuration/build
and tests succeeded without OpenCV discovery. CMake reported that this variable
was unused because the OFF branch never calls `find_package(OpenCV)`.
The enabled tests cover real local-file decoding, ownership, timestamps, failure
and stop semantics, manifests/reports, rerun freshness, collisions, and actual
artifact write failures. Step 3 also verified a production video build with
`BUILD_TESTING=OFF`, successfully ingesting a generated clip.

## Benchmark comparison

The baseline is the saved, accepted tracking-robustness step 4 output, from the
implementation subsequently committed as `e647807`. The pre-video checkout is
`be16a41ff0c596aaa7b10d5686e5c56b356595fe`; intervening tracking-robustness changes
were documentation. Eighty pre-existing C++/Python source files matched the saved
source hash inventory. All 95 tracked synthetic input files matched the pre-video
checkout, and the baseline-implementation-to-checkout range did not alter them.

Each new build was compared independently with the baseline, with identical
schemas and complete experiment/file sets required:

| Comparison, per build | Result |
| --- | --- |
| Published trajectory CSVs | All 60 byte-identical |
| Diagnostic `frame_data.csv` files | All 14 byte-identical |
| Published observations / diagnostic state rows | 460 / 600, unchanged |
| Aggregate CSV experiment rows | All 14 non-timing rows identical |
| Per-experiment CSV and Markdown reports | All 14 identical except timing |
| Aggregate Markdown table | Identical except timing |

Only `TotalAssociationRuntimeMs` and `AverageAssociationRuntimeMs` were excluded,
together with their corresponding two per-experiment Markdown rows. No accuracy,
identity, lifecycle, prediction-error, configuration, or publication-policy fields
were excluded. Comparisons used exact exported values rather than numeric
tolerances. Therefore the OFF and ON builds also agree with one another.

This confirms preservation on the seven existing synthetic datasets. It is not
a real-world accuracy result, video benchmark, or performance comparison. The
video executable produces image metadata; it does not send detections to tracking.

## Documentation and CI review

The main README, pipeline README, developer guide, architecture, roadmap, test
guide, and [video contract/artifact guide](VIDEO_INGESTION.md) were reviewed and
updated. They distinguish local validation from pending hosted acceptance and
retain the timestamp, ambiguous decoder-stop, and completion-marker contracts.

The [workflow](../.github/workflows/ci.yml) previously covered only the default
video-disabled profile. It now has four combinations:

| Runner | Video option | Expected CTest entries | Latest supplied test evidence |
| --- | --- | ---: | --- |
| `ubuntu-latest` | OFF | 91 | Passed, user-confirmed |
| `ubuntu-latest` | ON | 117 | Passed, user-confirmed |
| `macos-latest` | OFF | 91 | Passed, user-confirmed |
| `macos-latest` | ON | 117 | 116/117; JPEG fixture comparison correction awaits hosted rerun |

Each job retains Python 3.12, visualization dependencies, Release build, all tests,
all 14 benchmarks, a real GIF, and the tracked-file cleanliness check. OFF jobs
explicitly disable OpenCV discovery. ON jobs install Ubuntu's
[`libopencv-dev`](https://packages.ubuntu.com/noble/amd64/libopencv-dev) or
Homebrew's [`opencv@4`](https://formulae.brew.sh/formula/opencv@4). The latter is
keg-only and is selected through `OpenCV_DIR`; an unversioned Homebrew install
currently selects OpenCV 5 and does not satisfy this project's OpenCV 4 contract.

The workflow YAML was parsed locally, matrix/conditional dependency steps were
checked, and all four expanded configure blocks passed `bash -n`. The fresh local
builds exercised equivalent configure flags and the test/benchmark/render commands
with local dependency paths and Python 3.14.8. `actionlint` was unavailable and was
not run. These checks do not execute Actions, install hosted packages, or substitute
for hosted Python 3.12/packaged-OpenCV coverage. CI runs benchmarks but does not
reproduce the saved local baseline comparison above.

## Complete Ubuntu/macOS acceptance

The initial macOS ON log references `opencv@4/4.14.0_15` and `ffmpeg/9.1_1` and reports
`Symbol not found: _av_hwdevice_get_hwframe_constraints`. All 26 video entries
fail because the loader cannot resolve OpenCV's FFmpeg dependency, before test
assertions execute; the 91 existing tests pass. This is evidence of an incompatible
installed runtime pair, not a failed tracking assertion. The exact packaging cause
and a successful replacement pair have not been reproduced locally.

The macOS ON dependency step now explicitly runs `brew update`, installs and
upgrades `ffmpeg` and `opencv@4` together, and logs their installed versions.
Homebrew currently lists OpenCV 4.14.0 revision 16, newer than the supplied runner's
revision 15; this alone does not prove that revision 16 fixes this symbol failure.
A post-build smoke check logs videoio dependencies and runs
`DYLD_BIND_AT_LAUNCH=1 ./build/bin/video_ingestion --help` to resolve symbols before
the full test suite. That CI-only change did not modify C++ behavior or assertions.
The [Homebrew command reference](https://docs.brew.sh/Manpage) documents metadata
refresh and targeted package upgrades. The corrected dependency installation must
be validated on a fresh hosted runner; the local workspace OpenCV build does not
use FFmpeg and cannot reproduce this bottle failure.

Local checks after this CI-only correction passed: workflow YAML parsing,
matrix/step conditions and smoke-check ordering, 24 expanded shell blocks through
`bash -n`, the eager-binding help command against the compatible local OpenCV
build, and all 26 video tests. Tracking implementation and test assertions are
unchanged. The Homebrew install/upgrade commands were not executed on the user's
machine. The subsequent supplied run executes video tests instead of failing at
load time; the exact replacement package versions were not supplied.

That subsequent run passes 116/117 tests. `video_decoder_order` reports
`Decoded color/order differs beyond JPEG tolerance`: its check assumed each
decoded mean channel stayed within 8 of the original uncompressed fixture color.
That is a codec round-trip fidelity assumption, while the adapter contract is to
preserve the actual decoded image. The supplied error does not provide the channel
values, so the precise codec-dependent color difference is not quantified here.

The corrected test decodes the same file independently through `VideoCapture`
with the same explicit MJPEG backend, verifies five distinct BGR8 reference frames,
then requires exact pixel agreement for every adapter result in file order.
Indices, dimensions, format, successful-read counts, and termination remain checked.
Pixel mismatches now identify the frame and maximum channel difference.
This changes only the test oracle; production decoding, fixture colors, and
existing black-frame lifetime/termination checks are unchanged.

After rebuilding the decoder test, the corrected order case passed 50 consecutive
local runs and the full enabled suite passed 117/117. Hosted acceptance still
requires a run containing this test correction; no test is skipped.

1. Commit and push the complete video changes, including new source/test/docs
   files and the updated workflow, or open/update a pull request. This validation
   step does not commit, push, or launch remote jobs automatically.
2. In GitHub Actions, open **Build, test, and benchmark** for that exact revision;
   a push/PR triggers it, or use **Run workflow** on the updated branch. Re-running
   the old failed revision does not pick up a changed workflow.
3. Require all four jobs above to pass. Confirm 91 tests for each OFF job and 117
   for each ON job, 14 successful/zero failed benchmark experiments per job,
   successful GIF rendering, and the final cleanliness check.
4. Record the revision and all four results; run URLs are useful when available.
   Once those passes are confirmed, update this record and close the milestone.

If a packaged backend exposes a failure, preserve the logs and resolve/revalidate
that failure before acceptance. Codec availability and timestamp behavior depend
on the actual OpenCV build; the tests must not silently skip required coverage.
YOLO/ONNX integration is the next roadmap item after closure and separate approval.
