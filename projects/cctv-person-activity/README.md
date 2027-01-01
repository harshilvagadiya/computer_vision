# CCTV person activity — native NVIDIA DeepStream

Open [cctv_person_activity.ipynb](cctv_person_activity.ipynb) and select **CCTV Practical** or the workspace `.venv` interpreter.

The project uses **PeopleNet → NvDCF → BodyPose3DNet** inside DeepStream. The notebook is now **self-contained**: all preparation, joint mapping, movement/posture rules, inline tests, review rendering, and orchestration live directly inside notebook cells in execution order, with zero imports from the `.py` helper modules. Only `run_native.sh` is still executed inside the DeepStream Docker container. No YOLO, Ultralytics, ByteTrack or PyTorch imports or dependencies are used.

## Run

From `computer-vision-lab`, with Docker Desktop's Linux engine running:

```powershell
.\.venv\Scripts\python.exe -m pip install -r projects/cctv-person-activity/requirements.txt
.\.venv\Scripts\python.exe projects/cctv-person-activity/native_pose.py --check
.\.venv\Scripts\python.exe projects/cctv-person-activity/native_pose.py "assets/videos/WhatsApp Video 2026-12-26 at 11.44.04.mp4" --seconds 15
.\.venv\Scripts\python.exe -m jupyterlab projects/cctv-person-activity/cctv_person_activity.ipynb
```

Use `--full` for the entire video. `--dry-run` prints the native invocation without starting it. In the notebook, set `RUN_INFERENCE=True` to create a new run, or inspect the latest completed native run with the default settings. `RUN_ALL=True` processes every supplied clip sequentially with separate IDs.

The existing image is `ghcr.io/nvidia/deepstream:9.2-triton-multiarch`. First-run setup installs Eigen inside the temporary container, downloads official NVIDIA model files, compiles the application and builds TensorRT engines. Model files and engines persist in `.cache/cctv-native/`. First-run engine building can take several minutes. The performance pose model uses batch size 1 and FP16 to reduce memory demand on the 4 GB GPU.

## Files

The `.py` files below are optional CLI/legacy equivalents and are no longer imported by `cctv_person_activity.ipynb`. Do **not** run `build_notebook.py`, as it reflects the older module-based layout and would overwrite the self-contained notebook. Keep `run_native.sh` because Docker executes it inside the DeepStream container.

| File | Responsibility |
|---|---|
| `prepare_native.py` | Copy upstream source/configs into the cache; export original tracker boxes and configure the performance pose model |
| `run_native.sh` | Download models, build custom pose library/application and run inference in one container |
| `native_pose.py` | Launch Docker, verify output length, map NVIDIA's 34 joints, create CSV and manifest |
| `activity.py` | Movement, joint angles, temporal persistence and observation-gap handling |
| `pipeline.py` | Silent sample creation, activity overlays, summaries and charts |
| `deepstream_bridge.py` | Compatibility entrypoint to the new native pipeline |
| `test_*.py` | Rule and native metadata checks |
| `build_notebook.py` | Rebuild notebook content; clears embedded outputs |

## Outputs

Every run creates `outputs/cctv-person-activity/native/<timestamp>/` containing:

- `deepstream.log`: setup, compile, TensorRT and pipeline diagnostics.
- `manifest.json`: source, settings and running/failed/complete status.
- `native_pose.mp4` and `native_pose.json`: native skeleton video and joint metadata.
- `tracks.csv`: per-frame track ID, original box, movement and posture candidates.
- `activity.mp4`, previews, `activity_summary.csv`, `activity_chart.png`: review artifacts.

Old prototype artifacts remain in their original folders for provenance; the new notebook never loads them. Other projects' packages and model caches are not uninstalled.

## How to interpret results

IDs are temporary and scoped to one run. Stationary does not mean sitting. Posture uses confident joint geometry and temporal persistence; labels are candidates, not validated facts. Hidden joints may be inferred incorrectly even when the model returns high confidence. Motion is in image-space body heights per second, not meters per second.

The native sample exports pose-bearing observations; missing records do not prove a person left. Person-seconds count observed rows only. Recovered 3D coordinates are not used because these cameras have not been calibrated. Review occlusion, missed detections, ID switches and unknown rate against manually labelled frames before claiming accuracy.

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s projects/cctv-person-activity -p "test_*.py"
```

The NVIDIA source checkout stays unchanged. The generated copy preserves upstream licensing headers. Model download URLs come from its `download_models.sh`.

References: [NVIDIA BodyPose3D reference application](https://github.com/NVIDIA/DeepStream/tree/main/src/apps/reference_apps/deepstream-bodypose-3d), [NVIDIA tracker](https://docs.nvidia.com/deepstream/text/DS_plugin_gst-nvtracker).
