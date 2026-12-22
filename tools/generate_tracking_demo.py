#!/usr/bin/env python3
"""Generate a headless GIF from a completed experiment using the current interpreter."""
from __future__ import annotations

import argparse
from pathlib import Path
import sys
import tempfile

if __package__:
    from .visualize_tracks import DEFAULT_OUTPUT, experiment_label, load_frame_data, plot_tracker_frame
else:
    from visualize_tracks import DEFAULT_OUTPUT, experiment_label, load_frame_data, plot_tracker_frame


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="Completed experiment directory")
    parser.add_argument("--save-dir", type=Path, help="Defaults to the experiment directory")
    parser.add_argument("--first-frame", type=int)
    parser.add_argument("--last-frame", type=int)
    parser.add_argument("--duration-ms", type=int, default=1000, help="Display duration of each frame, in milliseconds")
    args = parser.parse_args()
    if args.duration_ms <= 0:
        parser.error("--duration-ms must be positive")
    try:
        output = args.output.resolve()
        label = experiment_label(output)
        records = load_frame_data(output / "frame_data.csv")
        available = sorted({record.frame for record in records})
        if (args.first_frame is None) != (args.last_frame is None):
            parser.error("Provide both --first-frame and --last-frame")
        if args.first_frame is not None:
            if args.first_frame < 0 or args.last_frame < args.first_frame:
                parser.error("Frame range must be nonnegative and ordered")
            frames = list(range(args.first_frame, args.last_frame + 1))
        else:
            frames = available
        if not frames:
            raise ValueError("No exported frames; provide an explicit range to render empty states")
        try:
            import imageio.v3 as imageio
        except ImportError as error:
            raise RuntimeError("Install GIF dependencies: python -m pip install -r requirements.txt") from error
        save_dir = args.save_dir.resolve() if args.save_dir else output
        save_dir.mkdir(parents=True, exist_ok=True)
        gif_path = save_dir / "tracking_demo.gif"
        gif_path.unlink(missing_ok=True)
        with tempfile.TemporaryDirectory(prefix=".tracking-demo-", dir=save_dir) as temporary:
            staging = Path(temporary)
            images = []
            for frame in frames:
                path = staging / f"tracker_frame_{frame:02d}.png"
                plot_tracker_frame(records, frame, path, label)
                images.append(imageio.imread(path))
            imageio.imwrite(staging / gif_path.name, images, extension=".gif", duration=args.duration_ms, loop=0)
            for old in save_dir.glob("tracker_frame_*.png"):
                if old.stem[14:].isdigit():
                    old.unlink()
            for path in staging.glob("*.png"):
                path.replace(save_dir / path.name)
            (staging / gif_path.name).replace(gif_path)
        print(f"Saved {len(frames)} frames to: {gif_path}")
        return 0
    except (OSError, ValueError, RuntimeError) as error:
        print(f"Demo generation failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
