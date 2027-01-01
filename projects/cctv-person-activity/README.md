# CCTV multi-camera person tracking (pure-Python DeepStream)

Open [cctv_person_activity.ipynb](cctv_person_activity.ipynb) and select the **CCTV Practical** kernel (or the workspace `.venv` interpreter).

This project runs **PeopleNet v2.6.3 → NvDCF** in **pure-Python NVIDIA DeepStream (`pyservicemaker`)** inside Docker. There is no C++ code, no `Makefile`, no `BodyPose3DNet`, and no YOLO/Ultralytics/ByteTrack/PyTorch dependency.

Overlays show **bounding boxes and IDs only** (no motion/posture labels, trails, or anchor dots).

## Files

| File | Purpose |
|---|---|
| `cctv_person_activity.ipynb` | Main notebook: setup, single-clip review, Global ID matching, and 2×2 tiled H.264 output |
| `track_deepstream.py` | Pure-Python `pyservicemaker` pipeline (`nvurisrcbin → nvstreammux → nvinfer → nvtracker → fakesink`) writing `tracks.csv` |
| `config_peoplenet.txt` | PeopleNet v2.6.3 config (`person` class only, `pre-cluster-threshold=0.08`, cached FP16 TensorRT engine) |
| `run_native.sh` | Docker entrypoint: checks GPU/plugins, installs bundled `pyservicemaker` wheel if needed, downloads model if missing, runs `track_deepstream.py` |
| `requirements.txt` | Local Python packages for the notebook |

## Run

With Docker Desktop's Linux engine running (`docker info --format '{{.OSType}}'` → `linux`):

```powershell
# Check GPU and DeepStream plugins
docker run --rm --gpus all -e NVIDIA_DRIVER_CAPABILITIES=compute,utility,video `
  -v c:/Harshil_HQ/02_Code/Notebooks/computer-vision-lab:/workspace `
  ghcr.io/nvidia/deepstream:9.2-triton-multiarch `
  bash /workspace/projects/cctv-person-activity/run_native.sh check
```

In `cctv_person_activity.ipynb`:
- Default toggles (`RUN_INFERENCE = False`, `RUN_ALL = False`, `RUN_MULTICAM = False`) display the latest completed outputs immediately.
- Set `CHECK_RUNTIME = True` and `RUN_INFERENCE = True` (or `RUN_ALL = True`) to generate fresh DeepStream runs under `outputs/cctv-person-activity/native/<timestamp>/`.
- Set `RUN_MULTICAM = True` to re-render the synced 2×2 H.264 video (`outputs/cctv-person-activity/multi_camera/<timestamp>/final_tiled_activity.mp4`).

Models and TensorRT engines persist under `.cache/cctv-native/bodypose/models/peoplenet_v263/` and are reused automatically.

## Notes

- Track IDs from NvDCF change between runs; clear `MANUAL_ID_OVERRIDES = {}` after any fresh DeepStream run and re-check `global_id_gallery.png`.
- `observed_person_seconds` counts observed detection frames only; gaps indicate occlusion or missed detections.
- One heavily occluded person in a blue plaid shirt (back-right desk in `CAM_01`/`CAM_03`, facing directly into a monitor) remains below PeopleNet v2.6.3's `0.08` threshold.
- `third_party/DeepStream/` is never modified.
