#!/usr/bin/env python3
"""Render completed experiment CSVs; save without opening windows by default."""
from __future__ import annotations

import argparse
import csv
from dataclasses import dataclass
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_OUTPUT = ROOT / "build/output/crossing_demo/hungarian"


@dataclass
class FrameRecord:
    frame: int
    track_id: int
    pred_x: float
    pred_y: float
    x: float
    y: float
    vel_x: float
    vel_y: float
    prediction_error: float
    state: str = "matched"  # Legacy CSVs contain observation rows only.
    track_status: str = "confirmed"  # Legacy runs published tracks immediately.


def experiment_metadata(output_dir: Path) -> dict[str, str]:
    report = output_dir / "benchmark_report.csv"
    if not report.is_file():
        raise ValueError(f"No completed experiment in {output_dir}; run the pipeline successfully first")
    with report.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if len(rows) != 1 or not rows[0].get("Dataset") or not rows[0].get("Method"):
        raise ValueError(f"Invalid experiment report: {report}")
    return rows[0]


def experiment_label(output_dir: Path) -> str:
    row = experiment_metadata(output_dir)
    return f"{row['Dataset']} | {row['Method']} association"


def load_frame_data(csv_path: Path) -> list[FrameRecord]:
    records = []
    seen = set()
    with csv_path.open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        required = {"frame", "track_id", "pred_x", "pred_y", "x", "y", "vel_x", "vel_y", "prediction_error"}
        if not required.issubset(reader.fieldnames or []):
            raise ValueError(f"Missing frame-data columns in {csv_path}")
        for row in reader:
            if any(row.get(key) is None or row[key] == "" for key in required):
                raise ValueError(f"Missing frame-data values in {csv_path}")
            numbers = [float(row[key]) for key in ("pred_x", "pred_y", "x", "y", "vel_x", "vel_y", "prediction_error")]
            record = FrameRecord(int(row["frame"]), int(row["track_id"]), *numbers,
                                 row.get("state", "matched"), row.get("track_status", "confirmed"))
            key = record.frame, record.track_id
            if (record.state not in {"created", "matched", "predicted"} or
                    record.track_status not in {"tentative", "confirmed"} or key in seen or
                    record.frame < 0 or record.track_id < 0 or not all(map(math.isfinite, numbers))):
                raise ValueError(f"Invalid or duplicate frame state in {csv_path}: {key}")
            seen.add(key)
            records.append(record)
    return sorted(records, key=lambda row: (row.frame, row.track_id))


def list_available_frames(records: list[FrameRecord]) -> None:
    counts = {}
    for record in records:
        counts[record.frame] = counts.get(record.frame, 0) + 1
    for frame, count in sorted(counts.items()):
        print(f"Frame {frame:>2} ({count} tracks)")
    print(f"Total exported frames: {len(counts)}")


def load_tracks(output_dir: Path) -> dict[str, list[tuple[int, float, float]]]:
    tracks = {}
    paths = [path for path in output_dir.glob("track_*.csv") if path.stem[6:].isdigit()]
    metadata = experiment_metadata(output_dir) if (output_dir / "benchmark_report.csv").is_file() else {}
    expected = None
    if metadata.get("PublicationPolicy") == "confirmed_from_confirmation":
        try:
            expected = int(metadata.get("TracksConfirmed", ""))
        except (TypeError, ValueError) as error:
            raise ValueError("Invalid confirmed-track count in completion report") from error
        if expected < 0 or len(paths) != expected:
            raise ValueError("Published trajectory count differs from completion report")
    for path in sorted(paths, key=lambda path: int(path.stem[6:])):
        with path.open(newline="", encoding="utf-8") as stream:
            reader = csv.DictReader(stream)
            if not {"frame", "x", "y"}.issubset(reader.fieldnames or []):
                raise ValueError(f"{path.name} must contain frame,x,y columns")
            points = [(int(row["frame"]), float(row["x"]), float(row["y"])) for row in reader]
        if any(frame < 0 or not math.isfinite(x) or not math.isfinite(y) for frame, x, y in points):
            raise ValueError(f"Invalid trajectory coordinates in {path}")
        tracks[path.stem] = sorted(points)
    if not tracks and expected != 0:
        raise ValueError(f"No track_*.csv files in {output_dir}")
    return tracks


def plotting(show=False):
    try:
        import matplotlib
        if not show:
            matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        return plt
    except ImportError as error:
        raise RuntimeError("Install plotting dependencies: python -m pip install -r requirements.txt") from error


def finish(plt, figure, save_path: Path, show: bool):
    save_path.parent.mkdir(parents=True, exist_ok=True)
    try:
        figure.savefig(save_path, dpi=120)
        if show:
            plt.show()
    finally:
        plt.close(figure)


def plot_tracks(tracks, save_path: Path, label: str, show=False) -> None:
    plt = plotting(show)
    figure, axes = plt.subplots(figsize=(10, 8), layout="constrained")
    for name, points in tracks.items():
        axes.plot([p[1] for p in points], [p[2] for p in points], marker="o", label=f"Track {name[6:]}")
        for frame, x, y in points:
            axes.annotate(f"F{frame}", (x, y), xytext=(3, 3), textcoords="offset points", fontsize=6)
    axes.set(title=f"Published observation trajectories\n{label}", xlabel="X position", ylabel="Y position")
    axes.set_aspect("equal", adjustable="datalim")
    axes.grid(True)
    if tracks:
        axes.legend()
    else:
        axes.text(0.5, 0.5, "No confirmed trajectories", transform=axes.transAxes, ha="center")
    finish(plt, figure, save_path, show)


def plot_tracker_frame(records, frame_number: int, save_path: Path, label: str, show=False) -> None:
    plt = plotting(show)
    from matplotlib.lines import Line2D
    figure, axes = plt.subplots(figsize=(8, 8), layout="constrained")
    current = [record for record in records if record.frame == frame_number]
    for record in current:
        color = f"C{record.track_id % 10}"
        alpha = 0.4 if record.track_status == "tentative" else 1.0
        if record.state == "matched":
            axes.scatter(record.pred_x, record.pred_y, marker="x", s=90, color=color, alpha=alpha)
            axes.plot([record.pred_x, record.x], [record.pred_y, record.y], "--", color=color, alpha=0.5 * alpha)
        marker = {"created": "s", "matched": "o", "predicted": "x"}[record.state]
        axes.scatter(record.x, record.y, marker=marker, s=90, color=color, alpha=alpha)
        if record.vel_x or record.vel_y:
            axes.arrow(record.x, record.y, record.vel_x * 1.2, record.vel_y * 1.2,
                       head_width=3, length_includes_head=True, color=color, alpha=0.7 * alpha)
        axes.annotate(f"#{record.track_id} {record.track_status} {record.state}", (record.x, record.y),
                      xytext=(4, 5), textcoords="offset points", fontsize=8)
    if records:
        xs = [r.x for r in records] + [r.pred_x for r in records]
        ys = [r.y for r in records] + [r.pred_y for r in records]
        axes.set_xlim(min(xs) - 20, max(xs) + 20)
        axes.set_ylim(min(ys) - 20, max(ys) + 20)
    else:
        axes.set_xlim(0, 1)
        axes.set_ylim(0, 1)
    if not current:
        axes.text(0.5, 0.5, "No exported track states", transform=axes.transAxes, ha="center")
    axes.set(title=f"Tracker state | Frame {frame_number}\n{label}", xlabel="X position", ylabel="Y position")
    axes.set_aspect("equal", adjustable="box")
    axes.grid(True)
    handles = [Line2D([], [], marker=marker, color="black", linestyle="None", label=state)
               for state, marker in [("Created", "s"), ("Matched", "o"), ("Predicted", "x")]]
    handles += [Line2D([], [], marker="o", color="black", linestyle="None", alpha=alpha, label=status)
                for status, alpha in [("Tentative", 0.4), ("Confirmed", 1.0)]]
    axes.legend(handles=handles)
    finish(plt, figure, save_path, show)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--tracker", action="store_true")
    mode.add_argument("--list-frames", action="store_true")
    parser.add_argument("--frame", type=int, default=10)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="Completed experiment directory")
    parser.add_argument("--save-dir", type=Path, help="Defaults to the experiment directory")
    parser.add_argument("--show", action="store_true", help="Also open an interactive plot window")
    args = parser.parse_args()
    if args.frame < 0:
        parser.error("--frame must be nonnegative")
    try:
        output = args.output.resolve()
        label = experiment_label(output)
        if args.list_frames:
            list_available_frames(load_frame_data(output / "frame_data.csv"))
            return 0
        save_dir = args.save_dir.resolve() if args.save_dir else output
        if args.tracker:
            save_path = save_dir / f"tracker_frame_{args.frame:02d}.png"
            plot_tracker_frame(load_frame_data(output / "frame_data.csv"), args.frame, save_path, label, args.show)
        else:
            save_path = save_dir / "trajectory_plot.png"
            plot_tracks(load_tracks(output), save_path, label, args.show)
        print(f"Saved plot to: {save_path}")
        return 0
    except (OSError, ValueError, RuntimeError) as error:
        print(f"Visualization failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
