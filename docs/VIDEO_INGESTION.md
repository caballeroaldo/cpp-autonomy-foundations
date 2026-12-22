# OpenCV Video Ingestion

The design is approved. Steps 1 through 3 provide optional OpenCV build setup,
`VideoFrame`, `VideoFrameSource`, the local-file `OpenCvVideoSource`, and contract
and decoder tests, plus the headless ingestion executable and manifest/report
artifacts. Step 4's local regression/benchmark comparison, documentation review,
and CI configuration update are complete. Hosted acceptance remains pending; see
the [validation and acceptance record](VIDEO_INGESTION_VALIDATION.md).

## Optional build

`AUTONOMY_ENABLE_VIDEO` defaults to `OFF`. The existing tracker/pipeline build
does not search for or link OpenCV in that configuration.

When enabled, CMake requires an OpenCV 4 package exporting `core` and `videoio`.
It creates the static `video_input` library, which compiles the reader and supplies
the video include path, OpenCV headers/libraries, and C++17 requirement to
consumers. It does not link `tracking_core` or Eigen.
The existing project still requires Eigen for its tracking targets.

Use an OpenCV C++ development installation with `OpenCVConfig.cmake`; the Python
`opencv-python` package alone does not provide the required CMake development
setup. See the [OpenCV installation guide](https://docs.opencv.org/4.x/d7/d9f/tutorial_linux_install.html).

Ubuntu's C++ package is
[`libopencv-dev`](https://packages.ubuntu.com/noble/amd64/libopencv-dev)
(`sudo apt-get install libopencv-dev` after updating the package index). On macOS,
use [`brew install opencv@4`](https://formulae.brew.sh/formula/opencv@4) and pass
`-DOpenCV_DIR="$(brew --prefix opencv@4)/lib/cmake/opencv4"`. The versioned formula
is keg-only; Homebrew's unversioned formula currently provides OpenCV 5.

```bash
cmake -S . -B build-video -DCMAKE_BUILD_TYPE=Release \
  -DAUTONOMY_ENABLE_VIDEO=ON \
  -DOpenCV_DIR=/path/to/opencv/lib/cmake/opencv4
cmake --build build-video --parallel
ctest --test-dir build-video -L video --output-on-failure
```

`OpenCV_DIR` is the directory containing `OpenCVConfig.cmake`, from an installation
or a supported OpenCV build tree. Omit it when CMake already discovers the package. Existing Python/test
options still apply; add the Python environment and visualization options from
the [test guide](../tests/README.md) for the full suite. Enabling video without
the required package/components fails configuration. With `BUILD_TESTING=OFF`,
the video library and production `video_ingestion` executable remain available,
without Python or test executables.

## Video-frame contract

Include `video_frame_source.hpp` through the `video_input` target. The header is
separate from `DetectionSource`; image pixels are not tracker detections.

| Member | Meaning |
| --- | --- |
| `VideoFrame::frameNumber` | Consecutive successful-read index starting at zero |
| `VideoFrame::image` | Nonempty BGR8 `cv::Mat` (`CV_8UC3`) at decoded resolution |
| `VideoFrame::timestampSeconds` | Optional best-effort source time in seconds |

Sources validate their output before returning frames. The interface documents
these producer obligations; it does not enforce format or metadata validation
itself. Unknown, invalid, or non-progressing timestamp metadata stays unavailable
rather than being inferred from nominal FPS. Frame indices and timestamps do not
change the tracker's current one-time-unit-per-frame model.

Returned pixels remain valid after further reads or source destruction. Concrete
sources must detach returned storage from any reusable decoder buffer. A copied
`cv::Mat` still shares pixel storage with its copy; call `image.clone()` when an
independently mutable copy is required. The in-memory test source deliberately
reuses a buffer and returns clones to exercise this lifetime boundary.

`VideoFrameSource` exposes virtual `next()` returning `std::optional<VideoFrame>`
and has a virtual destructor. `std::nullopt` denotes persistent source termination,
not a valid empty image. It does not certify clean file EOF or file integrity:
each concrete adapter must document its termination detection. Read errors throw;
reconstruct after failure. An empty/partial image must not conceal an error or be
converted into an empty detection vector. A valid black image is still a frame.

The generic contract can represent an empty in-memory sequence. The file reader
rejects a file yielding no decodable frames.

## Local-file reader

Include `opencv_video_source.hpp` and link `video_input`:

```cpp
OpenCvVideoSource source("clip.avi");
while (auto frame = source.next()) {
    // Consume frame->image; frameNumber starts at zero.
}
// source.state() is DecoderStopped; source.decodedFrameCount() is authoritative.
```

Construction requires a nonempty local regular file. Missing paths, directories,
URLs, zero-byte files, and decoder-open failures throw. Camera indices are not an
API overload. Paths are made absolute before opening; later reads do not depend
on the working directory. Optional backend selection defaults to `cv::CAP_ANY`;
explicit or automatically selected `CAP_IMAGES` is rejected because it may expand
a numbered image into adjacent files. No seeking, resizing, image-sequence
enumeration, camera/network capture, or detector integration is added.

Each successful read returns a cloned, nonempty BGR8 image at decoded resolution
and increments a source-owned index. The reader cannot be copied or moved because
sharing an underlying capture cursor would break independent source state.

`metadata()` caches the backend name and optional positive, finite FPS and reported
frame-count hints. Those hints do not drive iteration or validate completeness.
`decodedFrameCount()` counts returned frames. Metadata remains available after
capture release.

Timestamps use `CAP_PROP_POS_MSEC` queried after decoding and converted to seconds.
Negative/nonfinite samples and samples not greater than the last accepted time
become unavailable, without changing the last accepted time. The first zero is
valid. A property-query exception also leaves time unavailable. No FPS-derived
times or corrections are fabricated. Backend position metadata may be offset
(including by one frame) and may report zero when unsupported; it is best-effort
metadata, not certified presentation timestamps or sensor synchronization.

The state begins as `Reading`. A false capture read after at least one frame
releases the capture and produces persistent `DecoderStopped`/`nullopt`. OpenCV
does not reliably distinguish normal EOF from damaged/truncated input in that
result, so this state does not certify file integrity. A first false read, decoder
exception, or invalid image throws, releases the capture, and sets `Failed`;
further calls throw `logic_error` until a new source is constructed. No reported
frame-count mismatch is treated as proof of corruption.

## Headless executable and artifacts

After building with video enabled:

```bash
./build-video/bin/video_ingestion /path/to/clip.avi build-video/output/video-demo
```

Both arguments are required; `--help` prints usage. Paths are relative to the
invocation directory. The output directory is created as needed. The executable
decodes every returned image without a display, detector, tracker, image export,
frame limit, or FPS throttle. It holds one returned frame at a time and streams
manifest rows to staged disk storage. The existing text detection CLI is unchanged.

The run owns exactly these two output names:

| Artifact | Contract |
| --- | --- |
| `frame_manifest.csv` | One row per decoded image, in successful-read order |
| `ingestion_report.md` | Summary and completion marker, published last |

The manifest schema is `frame_number,width,height,timestamp_seconds`. Frame indices
start at zero. Dimensions are the decoded dimensions of each frame, permitting
resolution changes. An unavailable timestamp is a blank field. Numeric output uses
the classic locale and enough digits to round-trip a `double`; times retain the
source's best-effort semantics and are never inferred from nominal FPS.

The Markdown report records `completion_status=completed`, absolute source path,
backend, `pixel_format=BGR8`, actual `decoded_frames`, `frames_with_timestamps`,
optional `nominal_fps_hint` and `reported_frame_count_hint` (`unavailable` when
missing), and `termination=decoder_stopped`. Source/backend text is escaped for
table delimiters and line breaks. Backend hints do not control iteration or
override actual decoded counts. Completion means that decoding stopped and both
artifacts were published; it does **not** certify clean EOF, complete-file decoding,
or file integrity. A backend may return false after a valid prefix of a damaged file.

Before opening the source, a valid invocation checks for collisions between the
input and either reserved destination (including symlink/hard-link aliases).
Collisions fail without changing artifacts or the input. Otherwise, the run
creates/validates the output directory and invalidates the old report first, then
the old manifest. Only owned files/symlinks are removed; unrelated files and
subdirectories are preserved, including symlink targets. A directory or other
non-file occupying a reserved name is an error and is never recursively removed.
Usage errors do not start a run or change outputs.

The existing staged artifact writer closes/checks each file before renaming it
into place. Decode/write failures return a nonzero exit status with a diagnostic,
clean their staging directories, and do not publish a new completion report.
Failed decoding publishes no partial manifest. If manifest publication succeeds
but report publication fails, a manifest may remain without a completion marker;
consumers must require the report. This is per-file publication, not an atomic
directory transaction. Runs sharing an output directory must be serialized.
An output path that cannot be accessed/modified cannot have stale artifacts
invalidated; any nonzero process exit means the attempt failed.

## Tests and next steps

Seven cases cover sequential indices, BGR pixels/dimensions, retained-frame
lifetime, shallow-copy/clone behavior, optional metadata, repeated termination,
error propagation/reconstruction, and polymorphic destruction. The executable
links only `video_input`, without tracker/Eigen linkage. It uses no video files,
decoding backends, cameras, display windows, or codecs.

Nine decoder cases generate short AVI files with OpenCV's built-in MJPEG backend.
They cover order, BGR/resolution preservation, detached storage after reads and
destruction, backend timestamps and invalid/non-progressing timestamp policy,
persistent termination, valid black frames, invalid inputs, relative/special paths,
metadata, zero-decodable-frame failure/reconstruction, and a valid prefix followed
by damaged JPEG data. The order test requires exact pixel agreement with an
independent decode of the same file and backend, with distinct reference frames
so reordered frames cannot pass. This avoids assuming an eight-level error bound
between uncompressed colors and a lossy MJPEG round trip across codec builds.
Black-frame lifetime/termination checks retain their compression tolerance. The fixture
backend must be available: tests fail explicitly rather than silently skipping.
No FFmpeg, GUI, camera, network, or external sample video is required. These tests
validate the built-in MJPEG path; codec/backend support for other files depends on
the user's OpenCV installation.

Ten additional Python standard-library regressions exercise the real executable
with C++-generated clips: manifest metadata compared with the default reader,
report semantics, relative/special paths, usage, invalid inputs/outputs, reruns,
preservation of unrelated files and symlink targets, direct/aliased reserved-path
collisions, blocked artifacts, zero decodable frames, and partial decoder stop.
They launch subprocesses without a shell; no Python OpenCV package is required.
The publication case uses Linux/macOS per-process file-size limits to exercise
real manifest/report flush failures, including a manifest published without a
report, without filling the disk or changing production code for fault injection.
The partial-stop case accepts either an explicit backend failure or an ambiguous
stop after the valid prefix, with the corresponding artifact rules.

With the full existing Python/visualization profile, video disabled discovers
91 tests and enabled adds 26 (117 total). Without Python the 16 C++ video cases
remain available. See the [test profiles](../tests/README.md).

Fresh step 4 local macOS validation passed:

| Check | Result |
| --- | --- |
| Video disabled, OpenCV discovery explicitly disabled | Build and 91/91 tests passed |
| Video enabled with OpenCV 4.13.0 | Build and 117/117 tests passed |
| Video cases | 26/26 passed (7 contract, 9 decoder, 10 CLI/artifact) |
| Existing synthetic benchmarks | 14/14 per build; all tracking outputs and non-timing metrics unchanged |
| Real crossing/Hungarian GIF | Rendered 10 frames per build |
| `BUILD_TESTING=OFF`, video enabled (step 3) | Production video executable built and ingested a generated clip |
| Enabled option with required OpenCV discovery disabled (step 1) | Configuration failed as expected |
| Standalone consumer linking only `video_input` | Built and ran; headers, libraries, and C++17 propagated |
| Existing executable links with either option value | No OpenCV dependency introduced |

OpenCV was absent from the host development environment. A limited OpenCV 4.13.0
core/videoio build with its module dependencies was built in the chat workspace;
no Homebrew installation was changed. The built-in MJPEG backend exercises real
file decoding. Tests also demonstrate that the video library does not require
tracker/Eigen linkage in consumers.
CI now includes video OFF and ON on both Ubuntu and macOS. Each job runs the
complete test profile, all benchmarks, and a real GIF. The four hosted passes
remain pending; the [acceptance record](VIDEO_INGESTION_VALIDATION.md) lists exact
counts and steps, and distinguishes local evidence from hosted execution.

Local step 4 work is complete. Only disabled/enabled Ubuntu/macOS acceptance
remains before closing the milestone.

The existing text detection pipeline, tracker, evaluation, publication policy,
and benchmark/visualization workflows retain their behavior. A detector adapter
connecting `VideoFrame` to `DetectionFrame` belongs to the later YOLO/ONNX milestone.
