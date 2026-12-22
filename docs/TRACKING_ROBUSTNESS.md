# Tracking Robustness — Incremental Implementation

The design is approved. Steps 1 through 3 (gating, confirmation/lifecycle,
publication, reporting, and visualization) are implemented and locally validated.
Step 4's local full-suite run, benchmark review, documentation review, and CI
configuration verification are complete. Hosted Ubuntu/macOS acceptance remains
pending. See the [validation and acceptance record](TRACKING_ROBUSTNESS_VALIDATION.md).

## Shared tracker gate

Both Greedy and the tracker's Hungarian wrapper permit a pair when its finite
squared Euclidean distance is less than or equal to
`TrackerConfig::maxAssociationDistanceSquared`. The default remains `1000`.
The boundary is inclusive, and zero permits exactly coincident points. Negative
or nonfinite gates and nonfinite input coordinates are rejected before assignment,
including empty-side calls. Overflowing squared separations are forbidden pairs.

Greedy retains its detection-order nearest-unused-track policy; it is not a
maximum-cardinality algorithm. Both methods use the same gate predicate. The
KD-tree search starts with an infinite best-distance bound so the largest finite
distance can still be considered by the inclusive gate.

## Gated Hungarian assignment

`gatedHungarianAssignment()` wraps the existing generic solver. It maximizes
the number of permitted matches, then minimizes total squared distance among
assignments with that cardinality. Tracks and detections may remain unmatched
even when their counts are equal.

For `n` tracks, `m` detections, and `k = min(n, m)`:

- Build an `(n + m)` square matrix, with one dummy column per track and dummy
  rows to absorb unused detections.
- Divide valid squared distances by the largest valid distance, giving costs in
  `[0,1]`. All-zero valid distances remain zero, without division. Scaling by the
  largest valid cost avoids needless precision loss when the configured gate is loose.
- Give each unmatched track cost `k + 1`, each forbidden edge cost `2 * (k + 1)`,
  and dummy rows zero cost.

One additional valid match saves more unmatched penalty than the sum of all
possible valid costs. A forbidden edge can always be replaced with an available
dummy assignment at lower cost. This implements the two-level objective without
infinite solver costs. Returned matches contain original input indices and
unscaled squared distances. Empty sides and entirely forbidden inputs return no
matches. An unexpected forbidden solver result raises an error.

The augmented matrix uses more memory/work than the old `max(n, m)` padding.
The generic solver's existing numerical tolerance and iteration limit still
apply; near-ties across extreme cost ranges are not exact-arithmetic guarantees.
The generic `hungarianAssignment()`, `buildCostMatrix()`, and evaluation matching
policy are unchanged. Post-filtering an unrestricted assignment is not used:
it can lose valid alternative matches.

## Confirmation and lifecycle

| Configuration | Default | Rule |
| --- | ---: | --- |
| `minConsecutiveHits` | 3 | Birth counts as hit one; confirm on the third consecutive observation |
| `tentativeMaxMissedFrames` | 0 | Tentative track expires on its first miss |
| `maxMissedFrames` | 3 | Confirmed track survives three consecutive misses and expires on the fourth |

Confirmation requires a positive threshold; both miss limits must be nonnegative.
`minConsecutiveHits = 1` confirms immediately at birth. A configurable tentative
grace period allows misses, but each miss resets the consecutive-hit streak.
Confirmed tracks do not revert to tentative status while coasting. A match resets
consecutive misses. Expiry always uses `missedFrames >` the applicable limit.

Each track snapshot/history now carries `TrackStatus` (`Tentative` or `Confirmed`)
and optional `confirmedAtFrame`. IDs are assigned at birth, unchanged on
confirmation, and not reused until reset. Confirmation time is recorded once and
survives coasting and completion. Deleted tracks leave the active collection;
their observations and status remain in `allTracks()`. Predictions, including the
expiry-frame record, never become observations. Reset clears hit streaks, status,
confirmation times, histories, IDs, frame order, and metrics through fresh state,
while retaining copied configuration.

## Confirmed-first association

All existing filters predict once before matching. The first association pass
matches confirmed tracks (including coasting ones) against all detections. The
second matches tentative tracks against the remaining detections. Both passes
use the configured method and shared gate. Confirmed-first priority is intentional;
Hungarian's cardinality/distance objective applies within each pass, not globally
across the two status groups.

Stage-local indices are mapped back to original active-track and caller detection
indices. Matches are decided before corrections/status transitions, preventing a
track that confirms in the second pass from being matched again. Unmatched tracks
age once, and remaining detections create candidates after both passes. Timing is
the sum of invoked association-method calls; `associationExecuted` is one per-frame
flag, so main still counts at most one processed association frame. Empty stages
are skipped; no call means zero association runtime.

## Confirmation-aware publication and reporting

`confirmedTracks()` returns completed then active confirmed tracks, copying only
observations at or after each track's `confirmedAtFrame`. Main passes this view
to evaluation and trajectory export. `allTracks()` remains the complete diagnostic
history, and active counts include tentative candidates. Confirmation never
retroactively publishes earlier observations. With the default three-hit rule,
a stationary object observed on frames 1–3 first publishes frame 3, giving one
matched observation out of three annotated observations in evaluation. Predicted
states remain excluded even after confirmation.

`track_<id>.csv` keeps its `frame,x,y` schema and now contains published observations
only. Rejected candidates have no trajectory file. A completed run with no
confirmed tracks has no trajectory files, but still has reports and diagnostic
`frame_data.csv`. Rerun cleanup removes stale published files in this case.

`frame_data.csv` appends `track_status` (`tentative` or `confirmed`) independently
of `state` (`created`, `matched`, or `predicted`). Status is captured when the row
is emitted, so pre-confirmation rows stay tentative after later promotion.

CSV and Markdown reports add lifecycle/policy fields, also retained by aggregate
reports:

- `TracksConfirmed`: unique confirmations, including immediately confirmed births.
- `TentativeTracksDeleted`: candidates deleted before confirmation.
- `MaxAssociationDistanceSquared`, `MinConsecutiveHits`,
  `TentativeMaxMissedFrames`, and `MaxMissedFrames`: effective configuration.
- `PublicationPolicy`: `confirmed_from_confirmation`.

Existing created/deleted, association, and prediction-error counters still cover
all internal tracks. Evaluation scores cover published observations; confirmation
delay therefore remains a miss rather than being hidden from the denominator.
Reset clears the added counters. These counters are not false-positive metrics.

## Visualization

Trajectory plots use published CSVs. Known zero-confirmation runs render
"No confirmed trajectories"; their completion report must explicitly declare zero
confirmed tracks and the current publication policy. Trajectory counts must agree
with that report, so missing/stale outputs do not silently become empty plots.

Frame plots/GIFs retain candidate diagnostics: labels include status and observation
state, tentative marks use lower opacity, and the legend explains both attributes.
Older frame CSVs without status are read as confirmed, retaining the earlier
immediate-publication convention. Invalid status values are rejected.

## Validation and behavior changes

Eight gating CTest entries cover inclusive/zero boundaries, empty and rectangular
inputs, unmatched square cases, the post-filtering counterexample, numeric limits,
invalid inputs, tracker recovery after a gated miss, and 1,200 seeded geometric
cases compared with exhaustive enumeration of partial matchings. Results are
checked for cardinality, optimal cost, unique/in-range indices, and original-unit
distances. Fourteen direct confirmation cases run seven behaviors under both
methods: confirmation/defaults, tentative expiry and streak resets, confirmed
expiry/recovery, confirmed priority, subset-index mapping, single prediction/update,
and reset/configuration copying. Constructor tests also reject invalid new limits.
Nine publication entries cover both-method history selection, completed tracks,
lifecycle counters/reset, serialization/aggregation, and real pipeline publication
and stale-file removal. Python tests cover legacy/new status parsing, invalid
statuses, zero-confirmation output, and missing trajectories. Headless rendering
checks real PNGs/GIFs plus status annotations, legend entries, and opacity.
The full local Release suite passed all 91 entries, including evaluation
and visualization regressions. Run the focused cases with:

```bash
ctest --test-dir build -L gating --output-on-failure
ctest --test-dir build -L confirmation --output-on-failure
ctest --test-dir build -L publication --output-on-failure
```

This intentionally changes the former strict Greedy boundary and removes forced
out-of-gate Hungarian matches. Such detections now create tracks while unmatched
existing tracks age according to their status. Births now start tentative unless
immediate confirmation is configured. Existing association/API tests explicitly
use immediate confirmation to isolate their original contracts; dedicated lifecycle
tests and pipeline fixtures exercise the new defaults and both expiry policies.

Publication now suppresses tentative histories from evaluation and trajectories,
while retaining diagnostic states. Benchmark scores and output schemas therefore
intentionally differ from older milestones; byte-identical historical outputs
are not an acceptance criterion. The fresh local run passed all 91 tests and 14
benchmarks, with ten-frame GIF rendering and per-row publication checks. The
[metric review](TRACKING_ROBUSTNESS_VALIDATION.md) separates diagnostic identity
behavior from confirmation delay and describes remaining hosted acceptance.
