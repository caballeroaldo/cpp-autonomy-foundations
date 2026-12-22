# Version 1.0 Repository Audit — Repair and Validation Record

**Status: Closed — 2026-12-22 (UTC).**

The five agreed audit repair steps are implemented. Local full-profile validation
passes, and the user confirmed that both the Ubuntu and macOS GitHub Actions jobs
passed after the portable-header correction. The agreed Version 1.0 audit scope
has no remaining open repair or validation items. The limits below describe the
validated scope and future development, not audit blockers.

No camera ingestion, detector inference, ROS 2, CUDA, TensorRT, or DRIVE integration
was added by this audit.

## Completed repairs

| Step | Result |
| --- | --- |
| 1. Test fixtures and failure reporting | Committed fixtures, assertion-based checks, isolated outputs, CTest discovery, and visible defect regressions |
| 2. Hungarian state and empty inputs | Authoritative star/prime lists, coordinate-only augmenting paths, and safe empty-side results |
| 3. Evaluation matching and metrics | Gated one-to-one matching, switches across gaps, same-ID continuity, and optimal sequence identity overlap |
| 4. Frames, freshness, and failures | Empty-frame prediction/aging, numeric frame validation, explicit exported states, completion markers, staged writes, and current-run benchmark manifests |
| 5. Portability, Python, and documentation | Imported Eigen target, external build outputs, configurable runner paths, removal of eleven tracked Mach-O executables, dependency setup, corrected generator bounds, headless plots/GIFs, and updated documentation |

## Local validation environment

| Item | Version/profile |
| --- | --- |
| OS / architecture | macOS Darwin 25.5.0 / ARM64 |
| Compiler | AppleClang 17.0.0.17000603, C++17 |
| CMake | 4.4.3 |
| Primary build | Unix Makefiles, Release, external directory containing spaces |
| Primary Eigen | 5.0.1, discovered through `Eigen3::Eigen` |
| Alternate build | Ninja Multi-Config 1.13.2, Release |
| Alternate Eigen | Official Eigen 3.4.0 source package, installed only in audit workspace |
| Python | CPython 3.14.8 in an isolated workspace virtual environment |
| Plotting | Matplotlib 3.11.2 |
| GIF/image I/O | ImageIO 2.39.0, Pillow 12.3.0 |
| Numeric Python dependency | NumPy 2.5.5 |

Requirements declare supported version ranges, not an exact lockfile. Recorded
versions identify this run and do not imply every permitted dependency combination
has been validated.

## Results

| Check | Result |
| --- | --- |
| Ubuntu GitHub Actions job | Passed (user-confirmed) |
| macOS GitHub Actions job | Passed (user-confirmed) |
| Fresh external Release configure/build | Passed |
| Full CTest profile with visualization enabled | 35/35 passed |
| Alternate Eigen 3.4.0 / multi-config full profile | 35/35 passed |
| Production-only build (`BUILD_TESTING=OFF`) | Passed; two executables, no discovered tests |
| Primary benchmark suite from unrelated working directory | 14/14 completed, exit 0 |
| Alternate multi-config benchmark suite | 14/14 completed, exit 0 |
| Non-timing benchmark comparison against audit step 4 | Identical |
| Non-timing comparison between Eigen 3.4.0 and 5.0.1 | Identical |
| Observation history comparison | All 65 current track CSVs identical to committed synthetic histories |
| Dataset reproduction | All seven committed frame sequences and ground-truth files match documented recipes |
| Real crossing trajectory plot and GIF | Generated successfully; frame image inspected visually |
| GIF integration checks | Frame count, duration in milliseconds, looping, empty/predicted states, and rerun cleanup passed |
| Runner paths with spaces and apostrophes | All 14 real experiments completed in the integration test |
| Source/document integrity | Syntax, documentation links/case, and diff checks passed |

The 35 entries include six original component tests, C++ regression/semantic/I/O
checks, 20 Python-driven workflow cases, eight Python unit cases grouped in one
entry, and one headless image/GIF integration entry. Hungarian validation includes
588 seeded cases checked against exhaustive optima. Evaluation adds 96 gated
matching and 100 sequence identity cases checked against separate exhaustive
oracles. No tests are disabled or marked as expected failures.

## CI evidence and closure

Code revision at closure: `2dd422a` (`Fix portable standard-library includes`).
The first Ubuntu attempt exposed a missing direct `<limits>` include for
`std::numeric_limits` in `association.cpp`. The correction added that header and
an explicit `<utility>` include for `std::move` in `hungarian.cpp`. The subsequent
Ubuntu and macOS jobs passed, as confirmed by the user.

The workflow enables the full visualization test profile and runs a Release build,
all 35 CTest entries, all 14 benchmark experiments, real GIF generation, and a
source-tree integrity check. It configures Python 3.12 on the hosted runners.
CI pass status is recorded from the user's confirmation; run URLs and exact
hosted compiler/package versions were not supplied. The version table above
continues to describe local validation only.

All five repair steps and the required cross-platform CI validation are complete.
No additional development is required to close this agreed audit scope.

## Meaning and remaining limits

- The remaining generator defect is fixed: a three-frame request produces no
  ground-truth annotations after frame three. Longer sequences retain the scenario's
  defined trajectory lifetimes and can end in empty frames.
- Build products and new benchmark summaries stay under the configured build
  directory. Historical source-tree benchmark examples and curated images are
  retained; the documentation benchmark snapshot is refreshed separately.
- The tracker and its observation histories were not changed by step 5. Plotting
  now labels created, matched, and predicted states and uses experiment metadata.
- Runtime values remain per-run measurements of ten-frame synthetic scenarios;
  the audit does not establish an algorithm speed ranking or large-scale behavior.
- At audit closure, tracker Hungarian had no distance gate; Greedy was gated.
  Confirmation and robustness were future work; see the [current review](TRACKING_ROBUSTNESS_VALIDATION.md)
  for subsequent changes. The Hungarian iteration
  cap and numeric tolerance remain existing limits.
- Identity preservation is a project metric that does not penalize false positives.
  The ground-truth CSV fixtures use integer coordinates; arbitrary real-world
  annotation formats have not been integrated.
- Individual file writes are staged, but output directories are not transactional
  snapshots. A failed run has no completion marker; other residual files must not
  be interpreted as a complete current run. Shared output directories are serialized.
- GUI display, Windows execution, ROS 2, and real-camera workflows were not tested.
  The runner currently uses a POSIX shell launcher.
- Linux validation was completed through the passing Ubuntu CI job. Docker's
  unavailable local daemon no longer blocks audit closure. The hosted result does
  not establish compatibility with every Linux distribution or compiler version.

At audit closure, the next architectural task was reusable tracking-orchestration
extraction, followed by the agreed detection-input and robustness work.
The extraction has since been completed and closed; see its separate
[closure record](MULTI_OBJECT_TRACKER_EXTRACTION.md) and the
[current roadmap](PROJECT_ROADMAP.md).
