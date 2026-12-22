# Frame processing and artifact completion

This contract covers audit step 4. Tracking association algorithms and the
[evaluation definitions](EVALUATION_METRICS.md) remain unchanged.

## Frame input and time

The pipeline now consumes `DetectionFrame` values through `DetectionSource&`,
using `TextDirectoryDetectionSource` for its existing text input. The adapter
owns filename discovery/validation and uses `loadFrame()` for parsing. See the
[source contract](DETECTION_INPUT.md) for ownership, EOF, and failure semantics;
the file/time and artifact rules below remain in effect.

The pipeline reads `frame_<number>.txt` files in numeric order and uses the filename
number in histories and reports. Numbering may begin at zero or a later frame;
subsequent numbers must be consecutive and unique. `frame_1.txt` and
`frame_01.txt` are the same frame number. A numbering gap is an input error: supply
an empty file to represent a frame with no detections. This avoids silently
compressing elapsed time when files are missing.

Each nonblank line must contain exactly two finite coordinates. Empty files and
blank lines are valid. Unreadable files, incomplete coordinates, extra fields,
and malformed/nonfinite values produce a diagnostic and a nonzero exit status.

For each frame, existing tracks predict forward once. Matching updates the filter
and records an observation. An unmatched track retains its predicted state,
increments its missed-frame count, and adds one to `MissedAssociations`. New tracks
do not count as missed associations in their creation frame. Tracks start tentative
and confirm after three consecutive observations including birth. A tentative
track expires when misses **exceed** `tentativeMaxMissedFrames` (default zero:
delete on first miss). Tentative misses reset the hit streak. Confirmed tracks
retain confirmation and expire when misses **exceed** `maxMissedFrames`: the
default of three allows three missed frames and deletes the track on the fourth.
Confirmed tracks associate first, then tentative tracks use remaining detections.
Empty frames follow this same process,
including leading, trailing, and completely empty sequences.

Prediction-only states never enter `track.history` or `track_*.csv`, so they do not
earn observation-based evaluation credit. Association timing covers association
method calls with nonempty inputs on both sides, including gating and matrix
construction, using a monotonic clock. Both status-pass runtimes are summed, with
at most one processed-association-frame count per input frame; method-label
printing is outside the timed region.

## Frame exports

`frame_data.csv` retains its numeric fields and `state` column, and appends
`track_status` independently of observation state:

| State | Position and velocity | Prediction error |
| --- | --- | --- |
| `created` | First detection and zero initial velocity | Zero placeholder; no prediction sample |
| `matched` | Corrected Kalman state | Distance between prediction and associated detection |
| `predicted` | Predicted state without a detection | Zero placeholder; no prediction sample |

A predicted row is emitted for each unmatched track/frame, including the frame in
which that track expires. No rows follow its deletion. A frame with no active
tracks and no detections emits no state rows. The Python plotter distinguishes these states with markers and labels and accepts
legacy CSVs without a state column as matched-observation rows. Missing legacy
status is treated as confirmed. New rows explicitly retain their tentative or
confirmed status at that frame; later confirmation does not rewrite earlier rows.

## Confirmed publication

Main evaluates and exports `confirmedTracks()`, which includes completed and active
confirmed tracks but only observations at or after each confirmation frame.
Tentative histories remain available through `allTracks()` and diagnostic frame
CSV rows. `track_<id>.csv` retains the `frame,x,y` schema. No trajectory file is
written for a never-confirmed track; zero confirmations is a valid completed run.
Old trajectory files are removed on rerun even if the new publication is empty.

Reports identify `PublicationPolicy=confirmed_from_confirmation`, effective gate
and hit/miss limits, `TracksConfirmed`, and `TentativeTracksDeleted`. Other tracker
counters/errors remain totals over all internal tracks. Evaluation includes
confirmation delay as missing observations. The source/evaluator's matching
algorithm is unchanged; only the histories supplied by main are selected.

## Experiment completion and freshness

A validly configured pipeline attempt removes its old `benchmark_report.csv`
before reading inputs. That file is the completion marker. The pipeline writes
histories, frame data, and Markdown metrics first, then publishes the CSV report
last. Any processing or export error exits nonzero and leaves no completion marker.

Each exporter writes to a unique staging directory beside its destination,
checks stream errors through close, then renames the completed file into place.
Staging is removed on success or a caught failure. This protects individual files
from incomplete writes; it is not a transaction over the entire output directory.
After a failed attempt, other files may be older or partially refreshed and must
not be treated as a complete run without the completion marker.

Before successful exports, the pipeline removes reserved generated files directly
inside the chosen output directory: `track_<number>.csv`,
`tracker_frame_<number>.png`, `trajectory_plot.png`, and `tracking_demo.gif`. This prevents obsolete
tracks or rendered plots from being presented as current. Other filenames and
subdirectories are retained. Regenerate plots from the new CSVs. Runs sharing an
output directory must be serialized; distinct experiments use distinct directories.

## Benchmark failure and publication

The runner defaults to the configured pipeline and dataset paths, with outputs
under `<build>/output/`. `--pipeline`, `--frames-root`, `--output`, and `--summary`
override these locations; see `benchmark_runner --help`. Default summaries are
`<build>/output/benchmark_results.csv` and `<build>/output/BENCHMARK_RESULTS.md`.
It does not overwrite `docs/BENCHMARK_RESULTS.md` by default.

The runner removes both selected old summary files at startup. Before each child process,
it removes that experiment's old completion marker. An experiment succeeds only
if the child exits zero and produces a fresh report identifying the expected
dataset and association method. A failed child has its report invalidated, even
if it wrote one before returning failure.

Aggregation receives an explicit list of successful reports from this invocation.
Unregistered or previously failed experiment reports are excluded. Reports are
sorted and validated before output replacement: headers must agree, each report
must contain exactly one complete row, and experiment identities must be unique.
The directory-scanning overload remains available for standalone aggregation;
it creates an empty output file when no reports exist, including a missing root.

| Outcome | Published summaries | Runner exit status |
| --- | --- | --- |
| All experiments succeed | Current full CSV and Markdown | 0 |
| Some experiments fail | Current successful rows only; Markdown labels the run partial | Nonzero |
| All experiments fail | Neither summary | Nonzero |
| Aggregation or publication fails | Both summaries invalidated | Nonzero |

CSV column names remain unchanged and the CSV contains successful experiment rows
only. Check the runner exit status and Markdown partial-run notice when consuming
results. Publication failures include malformed reports and filesystem errors;
they cannot be reported as a successful benchmark run.

Audit steps 1–4 used scratch source copies. Step 5 moved build products outside
the checkout and removed the committed machine-specific executables. Current
validation builds directly from source into an external build directory. Committed
historical benchmark data and curated demonstration images are not regenerated
in place.
