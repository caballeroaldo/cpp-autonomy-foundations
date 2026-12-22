#!/usr/bin/env python3
"""Run one behavioral regression in a disposable working directory."""

import argparse
import csv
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


def pipeline(args, root, folder, output=None):
    output = output or root / "results"
    successful([args.pipeline, folder, "greedy", output], root)
    return output


def empty_frame_lifecycle(args, root):
    folder = dataset(root, ["0 0\n", "", "", "", "", "0 0\n"])
    report = rows(pipeline(args, root, folder) / "benchmark_report.csv")[0]
    require(int(report["TracksDeleted"]) == 1 and int(report["TracksCreated"]) == 2,
            "Four empty frames must expire the old track before the next detection; "
            f"created={report['TracksCreated']}, deleted={report['TracksDeleted']}")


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
    first = dataset(root, ["0 0\n100 100\n"], "two_tracks")
    second = dataset(root, ["0 0\n"], "one_track")
    output = pipeline(args, root, first)
    require(len(list(output.glob("track_*.csv"))) == 2, "Setup must export two tracks")
    pipeline(args, root, second, output)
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
    observed = sorted(float(row["x"]) for path in output.glob("track_*.csv")
                      for row in rows(path) if int(row["frame"]) == 11)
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
    result = run([args.runner], root)
    require("Failed Experiments: 14" in result.stdout,
            f"Setup must exercise all failed experiments:\n{result.stdout}{result.stderr}")
    if not stale:
        require(result.returncode != 0, "Runner returned success after all 14 experiments failed")
    else:
        for path in [output / "benchmark_results.csv", root / "docs/BENCHMARK_RESULTS.md"]:
            require(not path.exists() or "stale_sentinel" not in path.read_text(),
                    f"Failed run republished stale report in {path.name}")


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
        "stale_trajectories": stale_trajectories,
        "malformed_frame": malformed_frame,
        "numeric_frame_order": numeric_frame_order,
        "generator_short_sequence": lambda a, p: generator_length(a, p, 3),
        "generator_long_sequence": lambda a, p: generator_length(a, p, 12),
        "benchmark_failure_exit": lambda a, p: benchmark_failure(a, p, False),
        "benchmark_stale_reports": lambda a, p: benchmark_failure(a, p, True),
        "fixture_failure_reporting": fixture_failure_reporting,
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
