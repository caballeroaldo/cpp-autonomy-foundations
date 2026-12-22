"""Headless CLI/artifact regressions; only Python's standard library is used."""

import argparse
import csv
import io
import math
import os
from pathlib import Path
import subprocess
import tempfile


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def run(command, cwd=None, preexec_fn=None):
    return subprocess.run([str(part) for part in command], cwd=cwd, capture_output=True,
                          text=True, timeout=15, check=False, preexec_fn=preexec_fn)


def make_clip(fixture, path, mode="clean"):
    result = run([fixture, path, mode])
    require(result.returncode == 0, f"Fixture failed: {result.stdout}\n{result.stderr}")
    return list(csv.DictReader(io.StringIO(result.stdout))) if mode == "clean" else None


def report_fields(output):
    text = (output / "ingestion_report.md").read_text()
    fields = {}
    for line in text.splitlines():
        if line.startswith("| "):
            cells = [cell.strip() for cell in line.split("|")[1:-1]]
            require(len(cells) == 2, "Report cells must survive path/backend escaping")
            fields[cells[0]] = cells[1]
    require("does not certify clean EOF" in text, "Report must explain decoder stop ambiguity")
    return fields


def verify_success(result, output, expected=None):
    require(result.returncode == 0, f"Ingestion failed: {result.stdout}\n{result.stderr}")
    with (output / "frame_manifest.csv").open(newline="") as stream:
        reader = csv.DictReader(stream)
        require(reader.fieldnames == ["frame_number", "width", "height", "timestamp_seconds"], "Manifest schema")
        rows = list(reader)
    require(rows, "A completed file run must have frames")
    previous = None
    timestamp_count = 0
    for index, row in enumerate(rows):
        require(int(row["frame_number"]) == index, "Consecutive file order")
        require(int(row["width"]) == 64 and int(row["height"]) == 48, "Original dimensions")
        if row["timestamp_seconds"]:
            timestamp = float(row["timestamp_seconds"])
            require(math.isfinite(timestamp) and timestamp >= 0 and
                    (previous is None or timestamp > previous), "Valid, advancing timestamps")
            previous = timestamp
            timestamp_count += 1
    if expected is not None:
        require(rows == expected, "Manifest must preserve decoder frame metadata, including unavailable times")
    fields = report_fields(output)
    require(fields["completion_status"] == "completed", "Completion status")
    require(fields["termination"] == "decoder_stopped", "No verified clean EOF claim")
    require(fields["pixel_format"] == "BGR8", "Image format")
    require(int(fields["decoded_frames"]) == len(rows), "Decoded count must agree with manifest")
    require(int(fields["frames_with_timestamps"]) == timestamp_count, "Timestamp availability count")
    require(fields["backend"], "Backend provenance")
    for key in ("nominal_fps_hint", "reported_frame_count_hint"):
        if fields[key] != "unavailable":
            require(math.isfinite(float(fields[key])) and float(fields[key]) > 0, "Positive finite hints")
    require(not list(output.glob(".artifact-*")), "No staging directories left behind")
    return rows


def verify_failure(result, output):
    require(result.returncode != 0, "Failure must return nonzero")
    require("Video ingestion failed:" in result.stderr, "Failure diagnostic")
    require(not (output / "ingestion_report.md").is_file(), "Failed attempt cannot retain a completion marker")
    if output.is_dir():
        require(not list(output.glob(".artifact-*")), "Failure must clean staging")


def test_case(name, executable, fixture, root):
    clip = root / "clip.avi"
    output = root / "output"
    if name == "arguments":
        for args in ([], [clip], [clip, output, "extra"], ["", output], [clip, ""]):
            result = run([executable, *args], cwd=root)
            require(result.returncode != 0 and "Usage:" in result.stderr, "Reject invalid arguments")
        help_result = run([executable, "--help"], cwd=root)
        require(help_result.returncode == 0 and "Usage:" in help_result.stdout, "Help succeeds")
        require(not output.exists(), "Invalid invocation must not create artifacts")
        return

    if name == "invalid_input":
        output.mkdir()
        for input_path in (root / "missing.avi", root, root / "empty.avi", root / "junk.avi",
                           "https://example.invalid/movie.avi"):
            (root / "empty.avi").touch()
            (root / "junk.avi").write_text("not a video")
            (output / "ingestion_report.md").write_text("stale completion")
            (output / "frame_manifest.csv").write_text("stale manifest")
            result = run([executable, input_path, output])
            verify_failure(result, output)
            require(not (output / "frame_manifest.csv").exists(), "Invalid source must invalidate old manifest")
        return

    expected = make_clip(fixture, clip)
    if name == "success":
        verify_success(run([executable, clip, output]), output, expected)
        require(sorted(path.name for path in output.iterdir()) ==
                ["frame_manifest.csv", "ingestion_report.md"], "Only manifest/report; no image or tracker artifacts")
    elif name == "paths":
        # Exercise shell-significant characters, Markdown delimiters, and newlines
        # without passing any command through a shell.
        moved = root / "camera's | `frames` & <video>\n.avi"
        clip.rename(moved)
        output = root / "output's | folder"
        result = run([executable, moved.name, output.name], cwd=root)
        verify_success(result, output, expected)
        fields = report_fields(output)
        require("&#124;" in fields["source_file"] and "&#10;" in fields["source_file"], "Escape report paths")
    elif name == "rerun":
        verify_success(run([executable, clip, output]), output, expected)
        (output / "notes.txt").write_text("keep me")
        (output / "nested").mkdir()
        (output / "nested" / "notes.txt").write_text("keep nested")
        # A replacement run must not append rows or retain stale report contents.
        (output / "frame_manifest.csv").write_text("stale rows\n" * 20)
        (output / "ingestion_report.md").write_text("stale completion")
        verify_success(run([executable, clip, output]), output, expected)
        # Removing an owned artifact symlink must leave its unrelated target intact.
        for reserved in ("frame_manifest.csv", "ingestion_report.md"):
            (output / reserved).unlink()
            (output / reserved).symlink_to(output / "notes.txt")
        verify_success(run([executable, clip, output]), output, expected)
        require((output / "notes.txt").read_text() == "keep me", "Keep unrelated files")
        require((output / "nested" / "notes.txt").read_text() == "keep nested", "Keep subdirectories")
    elif name == "invalid_output":
        output.write_text("do not replace output file")
        verify_failure(run([executable, clip, output]), output)
        require(output.read_text() == "do not replace output file", "Preserve invalid output path")
    elif name == "collision":
        output.mkdir()
        original = clip.read_bytes()
        for reserved in ("frame_manifest.csv", "ingestion_report.md"):
            target = output / reserved
            # Direct pathname, symlink, and hard-link aliases must preserve input.
            target.write_bytes(original)
            result = run([executable, target, output])
            require(result.returncode != 0 and "collides" in result.stderr, "Reject direct collision")
            require(target.read_bytes() == original, "Do not delete input at reserved name")
            target.unlink()
            for link_kind in ("symlink", "hardlink"):
                if link_kind == "symlink":
                    target.symlink_to(clip)
                else:
                    os.link(clip, target)
                result = run([executable, clip, output])
                require(result.returncode != 0 and "collides" in result.stderr, "Reject aliased collision")
                require(clip.read_bytes() == original and target.read_bytes() == original, "Preserve aliased input")
                target.unlink()
    elif name == "publication_failure":
        import resource
        import signal

        output.mkdir()
        for reserved in ("frame_manifest.csv", "ingestion_report.md"):
            blocker = output / reserved
            blocker.mkdir()
            (blocker / "keep.txt").write_text("keep directory")
            if reserved == "frame_manifest.csv":
                (output / "ingestion_report.md").write_text("stale completion")
            result = run([executable, clip, output])
            verify_failure(result, output)
            require((blocker / "keep.txt").read_text() == "keep directory", "Do not remove blocker contents")
            (blocker / "keep.txt").unlink()
            blocker.rmdir()
        # Linux/macOS per-process file limits exercise real flush failures without
        # permissions assumptions, disk exhaustion, races, or production test hooks.
        for byte_limit in (64, 512):
            def limit_writes():
                signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
                resource.setrlimit(resource.RLIMIT_FSIZE, (byte_limit, byte_limit))

            result = run([executable, clip, output], preexec_fn=limit_writes)
            verify_failure(result, output)
            require("Could not publish" in result.stderr, "Propagate actual artifact write failure")
            if byte_limit == 64:
                require(not (output / "frame_manifest.csv").exists(), "Failed manifest must not be published")
            else:
                # Manifest fits, report does not. No report may label this a completed run.
                with (output / "frame_manifest.csv").open(newline="") as stream:
                    require(list(csv.DictReader(stream)) == expected, "Published manifest survives report failure")
    elif name == "zero_frames":
        make_clip(fixture, clip, "zero_frames")
        output.mkdir()
        (output / "ingestion_report.md").write_text("stale completion")
        result = run([executable, clip, output])
        verify_failure(result, output)
        require(not (output / "frame_manifest.csv").exists(), "Decode failure must not publish staged manifest")
    elif name == "partial_stop":
        make_clip(fixture, clip, "partial_stop")
        result = run([executable, clip, output])
        if result.returncode:
            # Some backends throw or reject damaged files; others return false.
            verify_failure(result, output)
            require(not (output / "frame_manifest.csv").exists(), "Failed decode must not publish prefix")
        else:
            rows = verify_success(result, output)
            require(len(rows) == 1, "Only the valid prefix may be published after ambiguous decoder stop")
    else:
        raise AssertionError(f"Unknown test: {name}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("case")
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--fixture", type=Path, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="video-ingestion-") as directory:
        test_case(args.case, args.executable.resolve(), args.fixture.resolve(), Path(directory))
    print(f"PASSED: {args.case}")


if __name__ == "__main__":
    main()
