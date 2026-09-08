#!/usr/bin/env python3

from pathlib import Path
import subprocess
import imageio.v2 as imageio

DATASET = "crossing_demo"
ASSOCIATION = "hungarian"

FIRST_FRAME = 2
LAST_FRAME = 10

INPUT_DIRECTORY = Path("output/crossing_demo/hungarian")

OUTPUT_DIRECTORY = Path("docs/images/tracking_demo")

OUTPUT_DIRECTORY.mkdir(
    parents=True,
    exist_ok=True
)

for frame in range(FIRST_FRAME, LAST_FRAME + 1):
    print(f"Generating tracker visualization for frame {frame}...")
    command = [
        "python3", 
        "tools/visualize_tracks.py",
        "--tracker",
        "--frame",
        str(frame),
        "--output",
        str(INPUT_DIRECTORY),
        "--save-dir",
        str(OUTPUT_DIRECTORY)
    ]
    subprocess.run(command, check=True)

print("Creating animated GIF...")

frames = []

for frame in range(FIRST_FRAME, LAST_FRAME + 1):
    image_path = (
        OUTPUT_DIRECTORY / f"tracker_frame_{frame:02d}.png"
    )

    frames.append(imageio.imread(image_path))

gif_path = OUTPUT_DIRECTORY / "tracking_demo_crossing.gif"


imageio.mimsave(
    gif_path,
    frames,
    duration=1.0,
    loop=0
)

print(f"Saved GIF to: {gif_path}")