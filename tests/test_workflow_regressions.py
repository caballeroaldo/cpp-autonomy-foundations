#!/usr/bin/env python3
"""Run one behavioral regression in a disposable working directory."""

import argparse
import csv
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(command, cwd):
    return subprocess.run(
        [str(part) for part in command], cwd=cwd, capture_output=True,
        text=True, timeout=15,
    )


def successful(command, cwd):
    result = run(command, cwd)
    require(result.returncode == 0,
            f"Command failed ({result.returncode}): {command}\n{result.stdout}{result.stderr}")
    return result


def runner_command(args, root):
    return [args.runner, "--pipeline", root / "bin/perception_pipeline",
            "--frames-root", root / "perception_pipeline/frames", "--output", root / "output",
            "--summary", root / "docs/BENCHMARK_RESULTS.md"]


def rows(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def dataset(root, frames, name="frames"):
    folder = root / name
    folder.mkdir()
    for frame, text in enumerate(frames, 1):
        (folder / f"frame_{frame:02d}.txt").write_text(text)
    (folder / "ground_truth_tracks.csv").write_text(
        "object_id,frame,x,y\n" +
        "".join(f"0,{frame},0,0\n" for frame in range(1, len(frames) + 1))
    )
    return folder


def pipeline(args, root, folder, output=None, method="greedy"):
    output = output or root / "results"
    successful([args.pipeline, folder, method, output], root)
    return output


def empty_frame_lifecycle(args, root):
    folder = dataset(root, ["0 0\n"] * 3 + [""] * 4 + ["0 0\n"])
    report = rows(pipeline(args, root, folder) / "benchmark_report.csv")[0]
    require(int(report["TracksDeleted"]) == 1 and int(report["TracksCreated"]) == 2,
            "Four empty frames must expire the old track before the next detection; "
            f"created={report['TracksCreated']}, deleted={report['TracksDeleted']}")
    require(int(report["MissedAssociations"]) == 4, "Confirmed track must survive three misses and expire on fourth")


def empty_frame_prediction(args, root):
    folder = dataset(root, ["0 0\n", "10 0\n", "20 0\n", "", "40 0\n"])
    records = rows(pipeline(args, root, folder) / "frame_data.csv")
    last = [row for row in records if int(row["frame"]) == 5 and int(row["track_id"]) == 0]
    require(len(last) == 1 and float(last[0]["pred_x"]) > 35,
            "Prediction must advance across the empty frame for established motion; "
            f"frame-five records={last}")


def missed_associations(args, root):
    folder = dataset(root, ["0 0\n", "100 100\n"])
    report = rows(pipeline(args, root, folder) / "benchmark_report.csv")[0]
    require(int(report["MissedAssociations"]) == 1,
            "One existing track misses one frame: expected one missed association, "
            f"got {report['MissedAssociations']}")


def frame_export_births(args, root):
    folder = dataset(root, ["0 0\n", "0 0\n100 100\n"])
    output = pipeline(args, root, folder)
    observed = {(int(row["frame"]), int(row["track_id"]))
                for row in rows(output / "frame_data.csv")}
    require({(1, 0), (2, 0), (2, 1)} <= observed,
            f"Frame export must include initial and newly created tracks; got {observed}")


def stale_trajectories(args, root):
    first = dataset(root, ["0 0\n100 100\n"] * 3, "two_tracks")
    second = dataset(root, ["0 0\n"] * 3, "one_track")
    output = pipeline(args, root, first)
    require(len(list(output.glob("track_*.csv"))) == 2, "Setup must export two tracks")
    (output / "tracker_frame_02.png").write_bytes(b"old plot")
    (output / "trajectory_plot.png").write_bytes(b"old plot")
    (output / "tracking_demo.gif").write_bytes(b"old animation")
    (output / "notes.md").write_text("keep custom notes")
    (output / "unrelated.png").write_bytes(b"keep custom image")
    nested = output / "nested"
    nested.mkdir()
    (nested / "track_99.csv").write_text("keep separate output")
    pipeline(args, root, second, output)
    require(not (output / "tracker_frame_02.png").exists() and not (output / "trajectory_plot.png").exists() and not (output / "tracking_demo.gif").exists(),
            "Successful reruns must invalidate generated plots")
    require((output / "notes.md").read_text() == "keep custom notes" and
            (output / "unrelated.png").exists() and (nested / "track_99.csv").exists(),
            "Reruns must preserve unrelated files and subdirectories")
    names = {path.name for path in output.glob("track_*.csv")}
    require(names == {"track_0.csv"}, f"Rerun retained obsolete trajectories: {names}")


def malformed_frame(args, root):
    folder = dataset(root, ["0 0\n", "0 0\ninvalid detection\n"])
    result = run([args.pipeline, folder, "greedy", root / "results"], root)
    require(result.returncode != 0,
            "Malformed frame data must fail instead of silently accepting its valid prefix")


def numeric_frame_order(args, root):
    # Keep detections stationary to isolate ordering from association behavior.
    folder = dataset(root, ["0 0\n"] * 100)
    for frame in range(1, 101):
        with (folder / f"frame_{frame:02d}.txt").open("a") as stream:
            stream.write(f"{1000 * frame} 1000\n")
    output = pipeline(args, root, folder)
    # Diagnostic observation rows retain the deliberately unconfirmed extra points.
    observed = sorted(float(row["x"]) for row in rows(output / "frame_data.csv")
                      if int(row["frame"]) == 11 and row["state"] != "predicted")
    require(observed == [0.0, 11000.0],
            f"Processing frame 11 must read frame_11.txt, not frame_100.txt; got {observed}")


def generator_length(args, root, count):
    output = root / "generated"
    successful([sys.executable, args.generator, "--output", output, "--frames", count], root)
    annotations = rows(output / "ground_truth_tracks.csv")
    frames = {int(row["frame"]) for row in annotations}
    require(frames and max(frames) <= count,
            f"Ground truth extends beyond requested {count} frames: {sorted(frames)}")
    # A sequence that becomes empty after all trajectories end is valid. Annotations
    # must agree with detections; extending scenario lifetimes is a later decision.
    for frame in range(1, count + 1):
        text = (output / f"frame_{frame:02d}.txt").read_text().splitlines()
        expected = sorted((int(row["x"]), int(row["y"])) for row in annotations
                          if int(row["frame"]) == frame)
        actual = sorted(tuple(map(int, line.split())) for line in text)
        require(actual == expected, f"Detection/ground-truth mismatch at frame {frame}")


def benchmark_failure(args, root, stale):
    # The runner looks for ./bin/perception_pipeline. Leave it absent deliberately.
    output = root / "output"
    output.mkdir()
    if stale:
        old = output / "old_experiment"
        old.mkdir()
        (old / "benchmark_report.csv").write_text("Dataset,Method\nstale_sentinel,Greedy\n")
    (output / "benchmark_results.csv").write_text("stale summary")
    (root / "docs").mkdir()
    (root / "docs/BENCHMARK_RESULTS.md").write_text("stale summary")
    result = run(runner_command(args, root), root)
    require(not (output / "benchmark_results.csv").exists() and
            not (root / "docs/BENCHMARK_RESULTS.md").exists(), "All-failed run must invalidate old summaries")
    require("Failed Experiments: 14" in result.stdout,
            f"Setup must exercise all failed experiments:\n{result.stdout}{result.stderr}")
    if not stale:
        require(result.returncode != 0, "Runner returned success after all 14 experiments failed")
    else:
        for path in [output / "benchmark_results.csv", root / "docs/BENCHMARK_RESULTS.md"]:
            require(not path.exists() or "stale_sentinel" not in path.read_text(),
                    f"Failed run republished stale report in {path.name}")


def empty_frame_boundaries(args, root):
    cases = [
        (['', '', '0 0\n'], 1, 0, 0),
        (['', '  \n\t\n'], 0, 0, 0),
        (['0 0\n', '', ''], 1, 1, 1),
        (['0 0\n', '', '', '', '0 0\n'], 2, 1, 1),
        (['0 0\n'] * 3 + ['', ''], 1, 0, 2),
        (['0 0\n'] * 3 + ['', '', '', '0 0\n'], 1, 0, 3),
        (['0 0\n'] * 3 + ['', '', '', '', '0 0\n'], 2, 1, 4),
    ]
    for method in ('greedy', 'hungarian'):
        for index, (frames, created, deleted, missed) in enumerate(cases):
            case = root / f'{method}-{index}'
            case.mkdir()
            folder = dataset(case, frames)
            output = pipeline(args, case, folder, method=method)
            report = rows(output / 'benchmark_report.csv')[0]
            require([int(report[key]) for key in ('TracksCreated', 'TracksDeleted', 'MissedAssociations')]
                    == [created, deleted, missed], f'Incorrect lifecycle counts for {method}, boundary case {index}')
            records = rows(output / 'frame_data.csv')
            require(all(row['state'] in ('created', 'matched', 'predicted') for row in records),
                    'Frame states must distinguish measurements from predictions')
            predicted = [row for row in records if row['state'] == 'predicted']
            require(len(predicted) == missed, 'Every unmatched track/frame must export exactly one predicted state')
            histories = {(int(row['frame']), int(path.stem[6:]), float(row['x']), float(row['y']))
                         for path in output.glob('track_*.csv') for row in rows(path)}
            eligible = {(int(row['frame']), int(row['track_id']), float(row['x']), float(row['y']))
                        for row in records if row['state'] != 'predicted' and row['track_status'] == 'confirmed'}
            require(histories == eligible,
                    'Trajectories must contain exactly confirmed observation rows, never predictions or earlier candidates')


def confirmed_publication(args, root):
    for method in ('greedy', 'hungarian'):
        case = root / method
        case.mkdir()
        folder = dataset(case, ['0 0\n'] * 4 + [''])
        output = pipeline(args, case, folder, method=method)
        report = rows(output / 'benchmark_report.csv')[0]
        require([int(row['frame']) for row in rows(output / 'track_0.csv')] == [3, 4],
                'Published trajectory must start at confirmation and exclude the coasting frame')
        require(float(report['IdentityPreservationRate']) == 40.0,
                'Unpublished confirmation delay and prediction-only frames remain evaluation misses')
        for key, expected in {'TracksConfirmed': '1', 'TentativeTracksDeleted': '0',
                              'MinConsecutiveHits': '3', 'TentativeMaxMissedFrames': '0', 'MaxMissedFrames': '3',
                              'MaxAssociationDistanceSquared': '1000', 'PublicationPolicy': 'confirmed_from_confirmation'}.items():
            require(report[key] == expected, f'Incorrect publication report field {key}')
        records = rows(output / 'frame_data.csv')
        require([row['track_status'] for row in records] == ['tentative', 'tentative', 'confirmed', 'confirmed', 'confirmed'],
                'Frame status must reflect that time rather than final track status')
        require(records[-1]['state'] == 'predicted', 'Confirmation and prediction are distinct metadata')


def tentative_publication(args, root):
    for method in ('greedy', 'hungarian'):
        case = root / method
        case.mkdir()
        confirmed = dataset(case, ['0 0\n'] * 3, 'confirmed')
        output = pipeline(args, case, confirmed, method=method)
        require((output / 'track_0.csv').exists(), 'Set up stale published trajectory')
        tentative = dataset(case, ['0 0\n', '', '100 0\n'], 'tentative')
        pipeline(args, case, tentative, output=output, method=method)
        report = rows(output / 'benchmark_report.csv')[0]
        require(not list(output.glob('track_*.csv')), 'Zero-confirmation rerun must remove stale published trajectories')
        require(report['TracksCreated'] == '2' and report['TracksConfirmed'] == '0' and
                report['TentativeTracksDeleted'] == '1' and float(report['IdentityPreservationRate']) == 0.0,
                'Tentative-only sequence is a completed run with zero published tracks')
        require(all(row['track_status'] == 'tentative' for row in rows(output / 'frame_data.csv')),
                'Rejected and live candidates remain diagnostic')


def numbered_frame_errors(args, root):
    for name in ('gap', 'duplicate'):
        case = root / name
        case.mkdir()
        folder = dataset(case, ['0 0\n', '0 0\n', '0 0\n'])
        if name == 'gap':
            (folder / 'frame_02.txt').unlink()
        else:
            (folder / 'frame_1.txt').write_text('0 0\n')
        result = run([args.pipeline, folder, 'greedy', case / 'results'], case)
        require(result.returncode != 0 and 'Duplicate or missing numbered frame' in result.stderr,
                'Missing or duplicate frame numbers must be explicit errors')
        require(not (case / 'results/benchmark_report.csv').exists(), 'Invalid sequence must not publish a report')


def pipeline_export_failure(args, root):
    folder = dataset(root, ['0 0\n', '0 0\n'])
    output = root / 'results'
    output.mkdir()
    (output / 'benchmark_report.csv').write_text('old report')
    blocker = output / 'frame_data.csv'
    blocker.mkdir()
    (blocker / 'keep.txt').write_text('not an artifact file')
    result = run([args.pipeline, folder, 'greedy', output], root)
    require(result.returncode != 0 and 'Pipeline failed:' in result.stderr,
            'Export errors must fail the pipeline with a diagnostic')
    require(not (output / 'benchmark_report.csv').exists(), 'Failed export must invalidate old completion report')
    require((blocker / 'keep.txt').read_text() == 'not an artifact file', 'Do not delete blocking directories')
    require(not list(output.rglob('.artifact-*')), 'Failed writer must clean up its staging directories')
    (blocker / 'keep.txt').unlink()
    blocker.rmdir()
    pipeline(args, root, folder, output)
    require(len(rows(output / 'frame_data.csv')) == 2, 'A corrected output directory must support a clean retry')


def pipeline_invalid_input_marker(args, root):
    folder = dataset(root, ['0 0\n', '0 0\n'])
    output = pipeline(args, root, folder)
    require((output / 'benchmark_report.csv').exists(), 'Setup must complete a valid run')
    (folder / 'frame_02.txt').write_text('invalid detection\n')
    result = run([args.pipeline, folder, 'greedy', output], root)
    require(result.returncode != 0, 'Malformed rerun must fail')
    require(not (output / 'benchmark_report.csv').exists(), 'Malformed rerun must not retain a successful report')


def fake_pipeline(root, mode):
    executable = root / 'bin/perception_pipeline'
    executable.parent.mkdir()
    # This fake child controls process/report failures; it never changes project sources.
    executable.write_text('#!' + sys.executable + '\n' + f'MODE = {mode!r}\n' + r'''
from pathlib import Path
import sys
folder, method, destination = sys.argv[1:]
dataset_name = Path(folder).name
output = Path(destination)
output.mkdir(parents=True, exist_ok=True)
if MODE == 'missing':
    raise SystemExit(0)
(output / 'benchmark_report.csv').write_text('Dataset,Method\n' + dataset_name + ',' + method.capitalize() + '\n')
if MODE == 'partial' and dataset_name == 'prediction_demo_clean' and method == 'greedy':
    raise SystemExit(1)
if MODE == 'malformed':
    with (output / 'benchmark_report.csv').open('a') as stream:
        stream.write('unexpected,extra\n')
if MODE == 'publication' and not Path('docs').exists():
    Path('docs').write_text('block Markdown publication after experiments start')
''')
    executable.chmod(0o755)


def benchmark_manifest(args, root):
    fake_pipeline(root, 'partial')
    output = root / 'output'
    extra = output / 'unregistered'
    extra.mkdir(parents=True)
    (extra / 'benchmark_report.csv').write_text('Dataset,Method\nstale_sentinel,Greedy\n')
    (output / 'benchmark_results.csv').write_text('stale summary')
    (root / 'docs').mkdir()
    (root / 'docs/BENCHMARK_RESULTS.md').write_text('stale summary')
    result = run(runner_command(args, root), root)
    require(result.returncode != 0 and 'Successful Experiments: 13' in result.stdout and
            'Failed Experiments: 1' in result.stdout, 'A partial run must fail overall and identify its failure')
    aggregate = rows(output / 'benchmark_results.csv')
    require(len(aggregate) == 13 and not any(row['Dataset'] == 'stale_sentinel' for row in aggregate),
            'Partial summary must include only this invocation\'s successful report manifest')
    require(not (output / 'prediction_demo_clean/greedy/benchmark_report.csv').exists(),
            'A failed child that writes a report must not leave a completion marker')
    markdown = (root / 'docs/BENCHMARK_RESULTS.md').read_text()
    require('stale' not in markdown and 'Partial run: 1' in markdown,
            'Markdown summary must be fresh and explicitly identify a partial run')
    require((extra / 'benchmark_report.csv').exists(), 'Unregistered experiment files must not be deleted')


def benchmark_missing_report(args, root):
    fake_pipeline(root, 'missing')
    stale = root / 'output/prediction_demo_clean/greedy'
    stale.mkdir(parents=True)
    (stale / 'benchmark_report.csv').write_text('Dataset,Method\nprediction_demo_clean,Greedy\n')
    result = run(runner_command(args, root), root)
    require(result.returncode != 0 and 'Failed Experiments: 14' in result.stdout,
            'Exit-zero children without new reports must fail')
    require(not (stale / 'benchmark_report.csv').exists(), 'Old report cannot satisfy a fresh-report requirement')
    require(not (root / 'output/benchmark_results.csv').exists() and
            not (root / 'docs/BENCHMARK_RESULTS.md').exists(), 'All-failed runs must publish no summaries')


def benchmark_publication_failure(args, root):
    for mode in ('malformed', 'publication'):
        case = root / mode
        case.mkdir()
        fake_pipeline(case, mode)
        result = run(runner_command(args, case), case)
        require(result.returncode != 0 and 'Benchmark run failed:' in result.stderr,
                f'{mode} must produce a nonzero publication failure')
        require(not (case / 'output/benchmark_results.csv').exists() and
                not (case / 'docs/BENCHMARK_RESULTS.md').exists(),
                'Validation or Markdown publication failure must invalidate both summaries')
        require(not list(case.rglob('.artifact-*')), 'Publication errors must not leak staging directories')


def benchmark_path_spaces(args, root):
    folder = root / "input frames"
    source = args.generator.resolve().parents[1] / "perception_pipeline/frames"
    shutil.copytree(source, folder)
    executable = root / "binary folder" / "perception pipeline"
    executable.parent.mkdir()
    shutil.copy2(args.pipeline, executable)
    output = root / "output's folder"
    summary = root / "summary folder" / "results.md"
    result = successful([args.runner, "--pipeline", executable, "--frames-root", folder,
                         "--output", output, "--summary", summary], root)
    require("Successful Experiments: 14" in result.stdout, "Paths with spaces/quotes must execute all experiments")
    require(len(rows(output / "benchmark_results.csv")) == 14 and summary.exists(),
            "Portable runner paths must publish complete results")
    previous = (output / "benchmark_results.csv").read_bytes()
    invalid = run([args.runner, "--output", output, "--summary", output / "benchmark_results.csv"], root)
    require(invalid.returncode != 0 and (output / "benchmark_results.csv").read_bytes() == previous,
            "Aliasing CSV and Markdown outputs must fail before invalidating existing results")


def fixture_failure_reporting(args, root):
    missing = root / "missing-ground-truth.csv"
    for executable in (args.reader, args.evaluation, args.identity):
        result = run([executable, missing], root)
        require(result.returncode != 0, f"{executable.name} returned success on a missing fixture")
        require("FAILED:" in result.stderr, f"{executable.name} lacks a clear failure diagnostic")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("case")
    for name in ("pipeline", "runner", "generator", "reader", "evaluation", "identity"):
        parser.add_argument(f"--{name}", type=Path, required=True)
    args = parser.parse_args()
    cases = {
        "empty_frame_lifecycle": empty_frame_lifecycle,
        "empty_frame_prediction": empty_frame_prediction,
        "missed_associations": missed_associations,
        "frame_export_births": frame_export_births,
        "confirmed_publication": confirmed_publication,
        "tentative_publication": tentative_publication,
        "stale_trajectories": stale_trajectories,
        "malformed_frame": malformed_frame,
        "numeric_frame_order": numeric_frame_order,
        "generator_short_sequence": lambda a, p: generator_length(a, p, 3),
        "generator_long_sequence": lambda a, p: generator_length(a, p, 12),
        "benchmark_failure_exit": lambda a, p: benchmark_failure(a, p, False),
        "benchmark_stale_reports": lambda a, p: benchmark_failure(a, p, True),
        "empty_frame_boundaries": empty_frame_boundaries,
        "numbered_frame_errors": numbered_frame_errors,
        "pipeline_export_failure": pipeline_export_failure,
        "pipeline_invalid_input_marker": pipeline_invalid_input_marker,
        "benchmark_manifest": benchmark_manifest,
        "benchmark_missing_report": benchmark_missing_report,
        "benchmark_publication_failure": benchmark_publication_failure,
        "fixture_failure_reporting": fixture_failure_reporting,
        "benchmark_path_spaces": benchmark_path_spaces,
    }
    require(args.case in cases, f"Unknown regression: {args.case}")
    with tempfile.TemporaryDirectory(prefix="cpp-autonomy-regression-") as temporary:
        cases[args.case](args, Path(temporary))
    print(f"PASSED: {args.case}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as error:
        print(f"FAILED: {error}", file=sys.stderr)
        sys.exit(1)
