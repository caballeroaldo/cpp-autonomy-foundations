"""Headless end-to-end image and GIF validation using a real pipeline run."""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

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
        for frame, content in enumerate(["0 0\n", "10 0\n", "20 0\n", "", "40 0\n"], 1):
            (frames / f"frame_{frame:02d}.txt").write_text(content)
        (frames / "ground_truth_tracks.csv").write_text("object_id,frame,x,y\n" +
            "".join(f"0,{frame},{(frame-1)*10},0\n" for frame in range(1, 6)))
        output = root / "completed result"
        save = root / "rendered images"
        run([args.pipeline, frames, "greedy", output], root)
        visualizer = ROOT / "tools/visualize_tracks.py"
        generator = ROOT / "tools/generate_tracking_demo.py"
        run([sys.executable, visualizer, "--output", output, "--save-dir", save], root)
        run([sys.executable, visualizer, "--tracker", "--frame", 4, "--output", output, "--save-dir", save], root)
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
            require(image.n_frames == 5, "GIF must contain all five exported frames")
            require(image.info.get("loop") == 0 and image.info.get("duration") == 200,
                    "GIF must loop with the requested millisecond duration")
            require(image.width > 100 and image.height > 100, "GIF is unexpectedly small")
        for name in ["trajectory_plot.png", "tracker_frame_04.png"]:
            with Image.open(save / name) as image:
                image.verify()
        # Regenerating a smaller range must not leave obsolete frame PNGs.
        run([sys.executable, generator, "--output", output, "--save-dir", save,
             "--first-frame", 2, "--last-frame", 3], root)
        require({path.name for path in save.glob("tracker_frame_*.png")} ==
                {"tracker_frame_02.png", "tracker_frame_03.png"}, "Obsolete rendered frames survived GIF rerun")
        run([sys.executable, generator, "--output", output, "--first-frame", 4, "--last-frame", 2], root, success=False)
        require(not list(save.glob(".tracking-demo-*")), "GIF staging directories leaked")

        # An unconfirmed-only run is complete and renders without trajectory files.
        tentative_frames = root / 'tentative input'
        tentative_frames.mkdir()
        (tentative_frames / 'frame_1.txt').write_text('0 0\n')
        (tentative_frames / 'frame_2.txt').write_text('')
        (tentative_frames / 'ground_truth_tracks.csv').write_text('object_id,frame,x,y\n0,1,0,0\n0,2,0,0\n')
        tentative_output = root / 'tentative result'
        run([args.pipeline, tentative_frames, 'greedy', tentative_output], root)
        require(not list(tentative_output.glob('track_*.csv')), 'Candidates must not publish trajectories')
        run([sys.executable, visualizer, '--output', tentative_output], root)
        run([sys.executable, generator, '--output', tentative_output, '--duration-ms', 200], root)
        with Image.open(tentative_output / 'trajectory_plot.png') as image:
            image.verify()
        with Image.open(tentative_output / 'tracking_demo.gif') as image:
            require(image.n_frames == 2, 'Tentative diagnostic frames must remain renderable')

        # Inspect rendered labels/styles without relying on platform-specific pixels.
        sys.path.insert(0, str(ROOT))
        from tools import visualize_tracks as visualization
        import matplotlib.pyplot as plt
        mixed = [visualization.FrameRecord(1, 0, 0, 0, 1, 1, 0, 0, 0, 'matched', 'tentative'),
                 visualization.FrameRecord(1, 1, 5, 5, 6, 6, 0, 0, 0, 'matched', 'confirmed')]
        with patch.object(visualization, 'finish') as finish:
            visualization.plot_tracker_frame(mixed, 1, root / 'unused.png', 'status check')
            figure = finish.call_args.args[1]
            axes = figure.axes[0]
            labels = {text.get_text() for text in axes.texts}
            require('#0 tentative matched' in labels and '#1 confirmed matched' in labels, 'Status annotations')
            require({collection.get_alpha() for collection in axes.collections} == {0.4, 1.0}, 'Status opacity distinction')
            legend = {text.get_text() for text in axes.get_legend().get_texts()}
            require({'Tentative', 'Confirmed', 'Created', 'Matched', 'Predicted'} <= legend, 'Independent status/state legend')
            plt.close(figure)
        with patch.object(visualization, 'finish') as finish:
            visualization.plot_tracks({}, root / 'unused.png', 'empty publication')
            figure = finish.call_args.args[1]
            require(any(text.get_text() == 'No confirmed trajectories' for text in figure.axes[0].texts), 'Empty publication explanation')
            plt.close(figure)
        print("Headless trajectories, predicted/empty states, GIF timing/frame count, and reruns passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
