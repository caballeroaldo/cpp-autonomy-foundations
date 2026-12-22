# Tracking Robustness — Benchmark Review and Acceptance

Status: complete and closed. Local validation, benchmark review, documentation
review, CI configuration verification, and cross-platform acceptance are complete.
The user confirmed passing Ubuntu and macOS CI jobs for the robustness milestone.

Implementation commit: `e647807`. Hosted outcomes are recorded from the user's
confirmation; run URLs were not supplied. Earlier milestone CI results remain
separate historical evidence.

## Validation environment and results

A fresh out-of-source Release build used macOS ARM64, Apple Clang 17.0.0,
CMake 4.4.3, Eigen 5.0.1, and Python 3.14.8 with visualization dependencies.

| Check | Result |
| --- | --- |
| Fresh Release configure/build | Passed |
| Complete CTest profile, including visualization | 91/91 passed |
| Gating / confirmation / publication entries | 8 / 14 / 9 passed |
| Seven datasets under both association methods | 14/14 benchmarks passed |
| Real crossing/Hungarian GIF | Rendered all 10 frames |
| Published trajectory files | 60 |
| Published observations / diagnostic state rows | 460 / 600 |
| Per-experiment CSV rows versus aggregate | All 14 matched |
| Published rows versus eligible diagnostic observations | Exact agreement for all 14 experiments |

Every published row was checked against a same-frame, same-ID, confirmed
created/matched diagnostic row. Predictions and tentative observations were
excluded, the first published frame matched the first confirmed frame, and file
counts matched `TracksConfirmed`. All reports recorded squared gate `1000`,
three consecutive hits, tentative miss limit `0`, confirmed miss limit `3`, and
`PublicationPolicy=confirmed_from_confirmation`.

## Before/after metrics

The baseline is the saved pre-robustness run following detection-input integration.
Its evaluator definitions and datasets match the current run, but its association,
lifecycle, and publication policies differ. Current Greedy and Hungarian runs
have identical non-timing report values on these seven datasets; this does not
establish algorithm equivalence on other inputs.

Preservation values below are percentages. Diagnostic preservation evaluates
`allTracks()` in a separate analysis replay; production reports evaluate
`confirmedTracks()`. The diagnostic replay matched production scores and lifecycle
counts when using the published view.

| Dataset | Baseline preservation G / H | Current published, both | Current diagnostic, both | Published continuity | Created / confirmed / rejected, per method |
| --- | ---: | ---: | ---: | ---: | ---: |
| acceleration_demo | 100 / 100 | 80 | 100 | 8 | 4 / 4 / 0 |
| crossing_demo | 100 / 100 | 80 | 100 | 8 | 4 / 4 / 0 |
| curved_demo | 100 / 100 | 80 | 100 | 8 | 4 / 4 / 0 |
| false_detection_demo | 100 / 56.6038 | 77.3585 | 100 | 6.83333 | 9 / 6 / 3 |
| occlusion_demo | 95 / 95 | 75 | 95 | 7 | 4 / 4 / 0 |
| prediction_demo_clean | 100 / 100 | 80 | 100 | 8 | 4 / 4 / 0 |
| prediction_demo_noisy | 97.5 / 100 | 77.5 | 97.5 | 7.75 | 5 / 4 / 1 |

All current published runs have zero identity switches. Occlusion retains one
fragmentation per method; other published runs have zero fragmentations.

## Why the metrics changed

- **Confirmation delay:** clean ten-frame tracks publish frames 3–10. Their raw
  preservation remains 100%, while published preservation becomes 80% and longest
  continuity becomes eight frames. Occlusion similarly changes 95% to 75%; its
  missed observations and fragmentation remain visible. Three-hit confirmation
  also delays the six true trajectories in the false-detection sequence.
- **Gated Hungarian:** false-detection Hungarian switches change from 10 to 0,
  fragmentations from 3 to 0, and diagnostic preservation from 56.6038% to 100%.
  Published preservation is 77.3585% after confirmation delay. Mean prediction
  error changes from 31.7335 to 4.52031, and maximum error from 139.628 to 21.2603.
  A controlled replay with immediate confirmation and the current shared gate
  also has 100% preservation and zero switches here, identifying gating's benefit
  independently of delayed publication.
- **Candidate expiry:** false-detection runs create nine candidates, confirm six,
  and reject three. Greedy missed associations change from 10 to 3 because each
  rejected candidate now contributes its first miss rather than continuing to
  coast. Counts are internal track/frame totals, not ground-truth false-positive
  measures. The three-hit rule prevents these candidates from publishing files.
- **Noisy tradeoff:** the baseline Hungarian maximum matched error was 33 position
  units, beyond the current gate radius of about 31.62. With the shared gate,
  Hungarian now has the same 97.5% diagnostic preservation as Greedy, followed by
  77.5% published preservation. Both diagnostic histories retain one identity
  switch, although published histories show zero: the early switch precedes
  confirmation and is absent from the published input. This output-selection
  effect must not be reported as elimination of the internal switch.

A separate replay with `minConsecutiveHits=1` held the other current settings
fixed. Its diagnostic preservation matched the default replay on all seven
datasets. Publication filtering explains the raw/published score difference for
the default replay; these small scenarios do not demonstrate every benefit of
confirmed-first priority. Direct adversarial tests cover that policy.

Identity preservation still does not penalize false positives. These are short
synthetic scenarios; no real-world accuracy or runtime ranking is claimed. Timing
fields were excluded from comparisons. Historical output byte equality is not
an acceptance criterion for these intentional policy changes.

## CI verification and completed acceptance

This section records the workflow at robustness closure. The later video
milestone expands its matrix; see [video acceptance](VIDEO_INGESTION_VALIDATION.md)
for current CI coverage and pending results.

The [workflow](../.github/workflows/ci.yml) remains suitable without edits:
`ubuntu-latest` and `macos-latest`, platform compiler/Eigen dependencies, Python
3.12, plotting dependencies, Release builds, all tests, all benchmarks, real GIF
rendering, and a tracked-file cleanliness check. Its exact configure command was
executed locally with an external build path and the existing local Python
environment. It discovered 91 tests, including all 31 gating/confirmation/
publication entries and visualization. This does not replace a hosted Python 3.12
run on either platform. CI runs benchmarks but does not perform this saved-baseline
comparison or diagnostic replay.

The user confirmed both hosted jobs passed for the robustness implementation:

| Acceptance check | Result |
| --- | --- |
| Ubuntu CI | Passed, user-confirmed |
| macOS CI | Passed, user-confirmed |
| Full local regression suite | 91/91 passed |
| Local benchmark experiments | 14/14 passed |
| Real GIF rendering and publication audits | Passed |
| Documentation and CI configuration review | Complete |

The accepted workflow covers Release builds, the 91-test profile, all 14 benchmark
experiments, real GIF rendering, and the tracked-file cleanliness check. Its hosted
passes complete the outstanding acceptance condition; the saved-baseline and
diagnostic comparisons remain local evidence.

All four robustness steps are complete, and no acceptance work remains. The next
roadmap item was OpenCV video ingestion. Its reader/executable are implemented
and locally validated; hosted acceptance is pending. See the
[video guide](VIDEO_INGESTION.md) for current progress. Future work should preserve
the confirmed-history publication contract and the distinction between diagnostic
and published metrics.
