"""Headless end-to-end image and GIF validation using a real pipeline run."""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(command, cwd, success=True):
    result = subprocess.run(list(map(str, command)), cwd=cwd, capture_output=True,
                            text=True, timeout=40, env={**os.environ, "MPLBACKEND": "Agg"})
    require((result.returncode == 0) == success,
            f"Unexpected exit {result.returncode}: {command}\n{result.stdout}{result.stderr}")
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--pipeline", type=Path, required=True)
    args = parser.parse_args()
    from PIL import Image
    with tempfile.TemporaryDirectory(prefix="autonomy-render-") as temporary:
        root = Path(temporary)
        frames = root / "custom input"
        frames.mkdir()
        for frame, content in enumerate(["0 0\n", "10 0\n", "", "30 0\n"], 1):
            (frames / f"frame_{frame:02d}.txt").write_text(content)
        (frames / "ground_truth_tracks.csv").write_text("object_id,frame,x,y\n" +
            "".join(f"0,{frame},{(frame-1)*10},0\n" for frame in range(1, 5)))
        output = root / "completed result"
        save = root / "rendered images"
        run([args.pipeline, frames, "greedy", output], root)
        visualizer = ROOT / "tools/visualize_tracks.py"
        generator = ROOT / "tools/generate_tracking_demo.py"
        run([sys.executable, visualizer, "--output", output, "--save-dir", save], root)
        run([sys.executable, visualizer, "--tracker", "--frame", 3, "--output", output, "--save-dir", save], root)
        # All-empty state tables must render without min()/max() failures.
        empty = root / "empty"
        empty.mkdir()
        (empty / "benchmark_report.csv").write_text("Dataset,Method\nempty,Greedy\n")
        with (output / "frame_data.csv").open() as stream:
            header = stream.readline()
        (empty / "frame_data.csv").write_text(header)
        run([sys.executable, visualizer, "--tracker", "--output", empty], root)
        run([sys.executable, generator, "--output", output, "--save-dir", save, "--duration-ms", 200], root)
        with Image.open(save / "tracking_demo.gif") as image:
            require(image.n_frames == 4, "GIF must contain all four exported frames")
            require(image.info.get("loop") == 0 and image.info.get("duration") == 200,
                    "GIF must loop with the requested millisecond duration")
            require(image.width > 100 and image.height > 100, "GIF is unexpectedly small")
        for name in ["trajectory_plot.png", "tracker_frame_03.png"]:
            with Image.open(save / name) as image:
                image.verify()
        # Regenerating a smaller range must not leave obsolete frame PNGs.
        run([sys.executable, generator, "--output", output, "--save-dir", save,
             "--first-frame", 2, "--last-frame", 3], root)
        require({path.name for path in save.glob("tracker_frame_*.png")} ==
                {"tracker_frame_02.png", "tracker_frame_03.png"}, "Obsolete rendered frames survived GIF rerun")
        run([sys.executable, generator, "--output", output, "--first-frame", 4, "--last-frame", 2], root, success=False)
        require(not list(save.glob(".tracking-demo-*")), "GIF staging directories leaked")
        print("Headless trajectories, predicted/empty states, GIF timing/frame count, and reruns passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
