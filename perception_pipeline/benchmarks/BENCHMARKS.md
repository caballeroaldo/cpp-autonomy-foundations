# Synthetic benchmark datasets

The runner executes these seven ten-frame datasets under Greedy and Hungarian
association, producing 14 experiments. The generator has six scenario definitions;
the prediction scenario is instantiated with two noise levels.

| Dataset | `--scenario` | `--noise` | Purpose |
| --- | --- | ---: | --- |
| prediction_demo_clean | prediction | 0 | Constant-velocity baseline |
| prediction_demo_noisy | prediction | 5 | Noisy position measurements |
| acceleration_demo | acceleration | 0 | Increasing speed |
| curved_demo | curved | 0 | Changing heading |
| occlusion_demo | occlusion | 0 | Eastbound measurements missing at frames 5 and 6 |
| crossing_demo | crossing | 0 | Nearby crossing trajectories |
| false_detection_demo | false_detection | 0 | Extra detections, a turning vehicle, and a late entrant |

Reproduce a dataset into an ignored build directory:

```bash
.venv/bin/python tools/generate_traffic_frames.py \
  --output build/generated/prediction_demo_noisy \
  --scenario prediction --noise 5 --frames 10 --clear
```

The audit reproduced all seven committed frame sequences using these recipes.
Noise uses a name/frame seed; repeatability is checked within the recorded Python
version. Ground truth uses unnoised positions, retains occluded objects, excludes
false detections, and clips annotations to the requested frame count. Trajectories
end at frame ten, so longer requests can include trailing empty frames.

The additional `prediction_demo/` and `intersection_demo/` folders are earlier
examples and are not registered benchmarks. They lack the ground-truth files
required by the current evaluation pipeline.

See [current results](../../docs/BENCHMARK_RESULTS.md),
[evaluation semantics](../../docs/EVALUATION_METRICS.md), and the
[Developer Guide](../../docs/DEVELOPER_GUIDE.md).
