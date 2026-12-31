# DeepStream Practical ? start here

Pehla **installation**, pachhi **00 detection lab**, pachhi **01?12 lessons**.
Setup kya chhe, code kya chhe ane output kya male ? badhu aa project ma chhe.

## Start in this order

1. **[Run the installation notebook](notebooks/00_installation.ipynb)** to install Python packages, pull the Docker image and verify GPU/plugins. System prerequisites are explained inside.
   [Installation and environment setup](setup/INSTALLATION.md) ? Windows, Docker, GPU, Python kernel, image and verification.
2. [00: Detection lab](notebooks/00_detection_lab.ipynb) ? verify the runtime, run inference and inspect results.
3. Follow the numbered notebooks below. Read the code, run the pipeline, then inspect its results.

## Folder guide

| Folder / file | Purpose |
|---|---|
| `setup/` | Installation guide and notebook dependencies |
| `notebooks/` | Explained practicals, Gujarati + English, with existing saved outputs |
| `lab/` | Shared detector config, base runner, cached engines and detection results |
| `lessons/01_...` through `12_...` | Each lesson's implementation, configs, runner and generated results |
| `run.py` | One command to launch the existing Docker runners |
| `docs/` | Troubleshooting, folder structure and old-to-new path map |

## Run from PowerShell

Open a terminal in this folder after completing installation:

```powershell
python run.py verify
python run.py detect
python run.py 01
python run.py 02 build
python run.py 02 run
python run.py 01 --dry-run
```

`01` through `12` select a lesson. C/C++ lessons support `all` (default), `build`
and `run`. Lessons **05, 07 and 11** run directly without a mode argument.
Use `python run.py --help` for the command interface.

For your own video, supply its path relative to the parent OpenCV folder:

```powershell
python run.py custom assets/videos/my_h264_video.mp4
```

The launcher uses the configured DeepStream 9.2 image and mounts the parent OpenCV
folder so the NVIDIA source checkout in third_party/ is also accessible. You can invoke
`run.py` by its absolute path from any directory. No Docker installation or image
pull is performed by `--dry-run`.

## Learning order

| Order | Notebook / topic | Implementation |
|---|---|---|
| 00 | [Base detection lab: verify, detect, inspect](notebooks/00_detection_lab.ipynb) | [Shared lab](lab/) |
| 01 | [Single-stream C detection and metadata](notebooks/01_deepstream_test1.ipynb) | [Lesson code](lessons/01_deepstream_test1/) |
| 02 | [Tracking and secondary classifiers](notebooks/02_deepstream_test2.ipynb) | [Lesson code](lessons/02_deepstream_test2/) |
| 03 | [Multi-stream batching and tiling](notebooks/03_deepstream_test3.ipynb) | [Lesson code](lessons/03_deepstream_test3/) |
| 04 | [Event metadata and message conversion](notebooks/04_deepstream_test4.ipynb) | [Lesson code](lessons/04_deepstream_test4/) |
| 05 | [Config-driven test5 application](notebooks/05_deepstream_test5.ipynb) | [Lesson code](lessons/05_deepstream_test5/) |
| 06 | [ROI, line crossing and analytics](notebooks/06_nvdsanalytics.ipynb) | [Lesson code](lessons/06_nvdsanalytics/) |
| 07 | [Python Service Maker and OpenCV](notebooks/07_pyservicemaker_opencv.ipynb) | [Lesson code](lessons/07_pyservicemaker_opencv/) |
| 08 | [Runtime source add/delete](notebooks/08_runtime_source_add_delete.ipynb) | [Lesson code](lessons/08_runtime_source_add_delete/) |
| 09 | [Custom tile layout](notebooks/09_deepstream-custom-tile-config.ipynb) | [Lesson code](lessons/09_deepstream-custom-tile-config/) |
| 10 | [Optical flow and direction](notebooks/10_anomaly.ipynb) | [Lesson code](lessons/10_anomaly/) |
| 11 | [Python Service Maker Flow API](notebooks/11_pyservicemaker_sample_apps.ipynb) | [Lesson code](lessons/11_pyservicemaker_sample_apps/) |
| 12 | [Custom multi-camera tracker](notebooks/12_custom_multisource_tracker.ipynb) | [Lesson code](lessons/12_custom_multisource_tracker/) |

### Higher-GPU Reference Apps (`13–19`, run on 8–40 GB+ GPU machine)

| Order | Notebook / topic | Upstream reference app | Recommended VRAM |
|---|---|---|---|
| 13 | [MaskTracker (SAM2 segmentation + tracking)](notebooks/13_deepstream-masktracker.ipynb) | `deepstream-masktracker` | 16–24 GB+ |
| 14 | [3D Body Pose (KAMA, 34 keypoints)](notebooks/14_deepstream-bodypose-3d.ipynb) | `deepstream-bodypose-3d` | 12–16 GB+ |
| 15 | [Single-View 3D Tracking (SV3DT)](notebooks/15_deepstream-tracker-3d.ipynb) | `deepstream-tracker-3d` | 12–16 GB+ |
| 16 | [Multi-View 3D Tracking + Fused BEV (MV3DT)](notebooks/16_deepstream-tracker-3d-multi-view.ipynb) | `deepstream-tracker-3d-multi-view` | 16–24 GB+ |
| 17 | [Parallel Multi-Model Inference (`nvdsmetamux`)](notebooks/17_deepstream_parallel_inference_app.ipynb) | `deepstream_parallel_inference_app` | 16–24 GB+ |
| 18 | [IPC Zero-Copy Sharing + Super-Resolution](notebooks/18_deepstream-ipc-test-sr.ipynb) | `deepstream-ipc-test-sr` | 8–16 GB+ |
| 19 | [vLLM Video-Language Model (`Cosmos-Reason2-8B`)](notebooks/19_deepstream-vllm-plugin.ipynb) | `deepstream-vllm-plugin` | **40 GB+** |

## Where are the results?

- Base detection: `lab/output_detected.mp4`, `lab/kitti_labels/`, `lab/preview_grid.png`.
- Each numbered practical: its matching `lessons/<number>_<name>/` folder.
- Engine caches: `lab/*.engine` and paths specified in each lesson's configs.
- Lesson 12 inputs: `lessons/12_custom_multisource_tracker/videos/` (at least two; four for the full exercise).

Rerunning a practical replaces its generated result files. Existing notebook outputs
are retained as examples from prior runs. Check new logs and files for current results.

[Full structure and migration map](docs/STRUCTURE.md) ? [Troubleshooting](docs/TROUBLESHOOTING.md)
