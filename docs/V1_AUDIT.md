# Version 1.0 Repository Audit — Repair and Validation Record

The five agreed audit repair steps are implemented. All registered full-profile
checks pass in the local macOS environment. The first Linux CI attempt failed at
compilation because `association.cpp` used `std::numeric_limits` without directly
including `<limits>`. That include is now explicit; `hungarian.cpp` also directly
includes `<utility>` for `std::move`. A successful Linux CI rerun is still required.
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

## Validation environment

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
- Tracker Hungarian still has no distance gate; Greedy is gated. Track confirmation
  and robustness improvements remain future development. The Hungarian iteration
  cap and numeric tolerance remain existing limits.
- Identity preservation is a project metric that does not penalize false positives.
  The ground-truth CSV fixtures use integer coordinates; arbitrary real-world
  annotation formats have not been integrated.
- Individual file writes are staged, but output directories are not transactional
  snapshots. A failed run has no completion marker; other residual files must not
  be interpreted as a complete current run. Shared output directories are serialized.
- GUI display, Windows execution, ROS 2, and real-camera workflows were not tested.
  The runner currently uses a POSIX shell launcher.
- Linux could not be exercised locally because Docker's daemon was unavailable.
  The first remote Linux build exposed the missing `<limits>` include described
  above. This portability fix is validated locally; the remote rerun remains
  pending. Do not claim Linux validation until the full Ubuntu job passes.

The next architectural task is reusable tracking-orchestration extraction, followed
by the agreed detection-input and robustness work. Those changes have not begun.
