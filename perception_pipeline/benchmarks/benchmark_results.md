# Historical benchmark notes

The earlier comparison tables on this page predated the repository audit and do
not represent current datasets or metric definitions. Current results are in the
[validated benchmark snapshot](../../docs/BENCHMARK_RESULTS.md); older tables
remain available in Git history and the tracked top-level `output/` examples.

The false-detection scenario historically exposed augmenting-path pointer and
zero-selection issues. Later auditing found an additional stale assignment-state
grid and inadequate regression assertions. Audit steps 1 and 2 corrected those
problems and added independent exhaustive assignment checks.

Evaluation also changed from independent nearest-track assignment and first-match
identity anchoring to the documented [one-to-one evaluation contract](../../docs/EVALUATION_METRICS.md).
Those score definitions cannot be mixed in a single comparison. Tracker Hungarian
still has no distance gate, while Greedy is gated; differences include that policy.

Single ten-frame timing measurements do not establish an algorithm speed ranking.
See [dataset recipes](BENCHMARKS.md) and the [audit record](../../docs/V1_AUDIT.md)
for reproducibility and validation limits.
