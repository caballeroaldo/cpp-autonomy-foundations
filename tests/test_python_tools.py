"""Standard-library tests for dataset generation and CSV tooling."""
import csv
import io
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import generate_traffic_frames as generator
from tools import generate_tracking_demo as demo
from tools import visualize_tracks as visualization


class PythonToolsTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="autonomy-python-")
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)

    def generate(self, *arguments):
        return subprocess.run([sys.executable, str(ROOT / "tools/generate_traffic_frames.py"),
                               "--output", str(self.root / "frames"), *map(str, arguments)],
                              cwd=self.root, capture_output=True, text=True, timeout=10)

    def test_annotation_bounds_and_occlusion(self):
        for count in (1, 3, 10, 12):
            folder = self.root / str(count)
            folder.mkdir()
            scenario = generator.occlusion_scenario()
            generator.write_ground_truth_tracks(scenario, folder, count)
            with (folder / "ground_truth_tracks.csv").open() as stream:
                truth = list(csv.DictReader(stream))
            self.assertTrue(all(1 <= int(row["frame"]) <= min(count, 10) for row in truth))
            self.assertEqual(len(truth), 4 * min(count, 10))
            if count >= 6:
                self.assertTrue(any(row["object_id"] == "0" and row["frame"] == "5" for row in truth))
                self.assertEqual(len(generator.generate_points_for_frame(5, scenario, 0)), 3)

    def test_repeatable_noise(self):
        first = generator.generate_points_for_frame(4, generator.prediction_scenario(), 7.0)
        second = generator.generate_points_for_frame(4, generator.prediction_scenario(), 7.0)
        self.assertEqual(first, second)
        self.assertNotEqual(first, generator.generate_points_for_frame(4, generator.prediction_scenario(), 0.0))

    def test_generator_invalid_values(self):
        for arguments in (("--frames", "0"), ("--frames", "-1"), ("--noise", "-1"),
                          ("--noise", "nan"), ("--noise", "inf")):
            result = self.generate(*arguments)
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertFalse((self.root / "frames").exists())

    def test_clear_removes_obsolete_frames_and_preserves_notes(self):
        self.assertEqual(self.generate("--frames", 10).returncode, 0)
        folder = self.root / "frames"
        (folder / "notes.md").write_text("keep")
        before = (folder / "ground_truth_tracks.csv").read_bytes()
        self.assertNotEqual(self.generate("--frames", 3).returncode, 0)
        self.assertEqual((folder / "ground_truth_tracks.csv").read_bytes(), before)
        self.assertEqual(self.generate("--frames", 3, "--clear").returncode, 0)
        self.assertEqual(len(list(folder.glob("frame_*.txt"))), 3)
        self.assertEqual((folder / "notes.md").read_text(), "keep")

    def test_frame_reader_legacy_states_and_invalid_data(self):
        path = self.root / "frame_data.csv"
        header = "frame,track_id,pred_x,pred_y,x,y,vel_x,vel_y,prediction_error"
        path.write_text(header + "\n1,2,0,0,1,1,0,0,1.4\n")
        self.assertEqual(visualization.load_frame_data(path)[0].state, "matched")
        self.assertEqual(visualization.load_frame_data(path)[0].track_status, "confirmed")
        for state in ("created", "matched", "predicted"):
            path.write_text(header + ",state\n1,2,0,0,1,1,0,0,0," + state + "\n")
            self.assertEqual(visualization.load_frame_data(path)[0].state, state)
        for body in ("1,2\n", "1,2,nan,0,0,0,0,0,0\n", "1,2,0,0,0,0,0,0,0\n" * 2):
            path.write_text(header + "\n" + body)
            with self.assertRaises(ValueError):
                visualization.load_frame_data(path)

    def test_numeric_track_labels(self):
        for number in (10, 2):
            (self.root / f"track_{number}.csv").write_text("frame,x,y\n1,0,0\n")
        self.assertEqual(list(visualization.load_tracks(self.root)), ["track_2", "track_10"])

    def test_confirmation_status_reader(self):
        path = self.root / 'frame_data.csv'
        header = 'frame,track_id,pred_x,pred_y,x,y,vel_x,vel_y,prediction_error,state,track_status\n'
        for status in ('tentative', 'confirmed'):
            path.write_text(header + '1,0,0,0,0,0,0,0,0,matched,' + status + '\n')
            self.assertEqual(visualization.load_frame_data(path)[0].track_status, status)
        for status in ('', 'deleted', 'Confirmed'):
            path.write_text(header + '1,0,0,0,0,0,0,0,0,matched,' + status + '\n')
            with self.assertRaises(ValueError):
                visualization.load_frame_data(path)

    def test_zero_confirmed_trajectories_and_missing_outputs(self):
        report = self.root / 'benchmark_report.csv'
        header = 'Dataset,Method,PublicationPolicy,TracksConfirmed\n'
        report.write_text(header + 'tentative,Greedy,confirmed_from_confirmation,0\n')
        self.assertEqual(visualization.load_tracks(self.root), {})
        report.write_text(header + 'missing,Greedy,confirmed_from_confirmation,1\n')
        with self.assertRaises(ValueError):
            visualization.load_tracks(self.root)
        report.write_text(header + 'stale,Greedy,confirmed_from_confirmation,0\n')
        (self.root / 'track_0.csv').write_text('frame,x,y\n1,0,0\n')
        with self.assertRaises(ValueError):
            visualization.load_tracks(self.root)
        for count in ('-1', '', 'invalid'):
            report.write_text(header + 'invalid,Greedy,confirmed_from_confirmation,' + count + '\n')
            with self.assertRaises(ValueError):
                visualization.load_tracks(self.root)

    def test_completion_marker_and_metadata(self):
        with self.assertRaises(ValueError):
            visualization.experiment_label(self.root)
        report = self.root / "benchmark_report.csv"
        report.write_text("Dataset,Method\ncurved_demo,Greedy\n")
        label = visualization.experiment_label(self.root)
        self.assertIn("curved_demo", label)
        self.assertIn("Greedy", label)
        self.assertNotIn("Hungarian", label)
        report.write_text("Dataset,Method\n")
        with self.assertRaises(ValueError):
            visualization.experiment_label(self.root)

    def test_module_defaults_are_source_relative_and_imports_are_quiet(self):
        self.assertEqual(visualization.DEFAULT_OUTPUT, ROOT / "build/output/crossing_demo/hungarian")
        self.assertEqual(demo.DEFAULT_OUTPUT, visualization.DEFAULT_OUTPUT)
        self.assertEqual(list(self.root.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
