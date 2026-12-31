# Installation — pehla aa steps karo

**Notebook setup:** open [00_installation.ipynb](../notebooks/00_installation.ipynb) and use Run All after preparing the Windows prerequisites below. It installs packages into the selected kernel, pulls the configured image and checks the runtime.

This guide organizes the existing Windows + Docker workflow. The project uses
`ghcr.io/nvidia/deepstream:9.2-triton-multiarch`; its C builds target CUDA 13.2.
Keep the existing version combination together. This is the project's configured
image, not a claim that the tag is currently downloadable or compatible with every GPU.

## 1. Understand what is installed where

| Location | What belongs here |
|---|---|
| Windows host | NVIDIA driver, Docker Desktop, Python, notebook editor |
| Docker Linux image | DeepStream SDK, CUDA userspace libraries, TensorRT, GStreamer, build tools |
| `OpenCV/third_party/DeepStream/` | Existing NVIDIA source checkout, used by lessons 08–10; cloning this does not install the SDK |
| `deepstream-practical/.venv/` | Python packages for notebooks, plots and result inspection |
| `lab/` and `lessons/` | Our configs, practical code, cached engines and generated results |

Aa project ma DeepStream container ni andar chale chhe. Windows Python notebook
Docker ne command aape chhe ane pachhi saved results read kare chhe.

## 2. Prepare Windows and Docker

Install an NVIDIA Windows driver with WSL GPU support and Docker Desktop. Enable
Docker Desktop's **WSL 2 based engine**, use Linux containers, and start Docker Desktop.
If WSL is absent, run `wsl --install` in administrator PowerShell and restart when requested.
For an existing WSL installation, run `wsl --update`.

Check in PowerShell:

```powershell
nvidia-smi
wsl --status
docker version
docker info --format '{{.OSType}}'
```

Expected: GPU information, a working Docker server, and `linux` from the last command.
Docker's [official GPU setup guide](https://docs.docker.com/desktop/features/gpu/)
documents the WSL 2 backend and NVIDIA driver requirements.

## 3. Install notebook packages on the host

Open PowerShell in `OpenCV/deepstream-practical` (the folder containing `run.py`).
Use Python 3.10 or newer for the host-side lesson code.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r setup/requirements-notebooks.txt
.\.venv\Scripts\python.exe -m ipykernel install --user --name deepstream-practical --display-name "DeepStream Practical"
```

In VS Code choose **DeepStream Practical** as the notebook kernel. These packages
support the notebook UI and plots; they do not install DeepStream or `pyservicemaker` on Windows.

## 4. Pull the project's container image

```powershell
docker pull ghcr.io/nvidia/deepstream:9.2-triton-multiarch
docker image inspect ghcr.io/nvidia/deepstream:9.2-triton-multiarch
```

Allow sufficient disk space for the image and engine caches. If the tag is unavailable,
check the upstream release documentation before changing it: configs and Makefiles
also contain version-specific SDK/CUDA paths.

## 5. Verify before running a lesson

```powershell
python run.py verify
```

Read the GPU, SDK version and plugin output. The existing verification script prints
`[MISSING]` for absent plugins; a zero exit code alone does not prove every plugin is present.
You need the inference/decoder/mux/OSD plugins and a usable encoder for the selected pipeline.

## 6. First practical

```powershell
python run.py detect
.\.venv\Scripts\python.exe lab/inspect_detections.py
.\.venv\Scripts\python.exe -m jupyterlab notebooks
```

Open `00_detection_lab.ipynb`, then lessons 01–12. Run notebook cells from top to bottom.
First inference can take longer while TensorRT builds an engine. Results from `detect`
appear in `lab/output_detected.mp4`, `lab/kitti_labels/` and `lab/preview_grid.png`.

## 7. Extra requirements for later lessons

- **07 and 11:** their runners install the SDK-bundled `pyservicemaker` wheel and
  PyYAML inside the temporary Linux container if needed. This may repeat with `--rm`.
- **08–10:** require the existing `OpenCV/third_party/DeepStream/` checkout. If setting up a fresh
  clone of this practical, obtain the matching NVIDIA DeepStream source release from
  `https://github.com/NVIDIA/DeepStream` into that third_party/DeepStream folder. Use the source version
  matching this project's 9.2 SDK, not an arbitrary newer default branch.
- **10:** additionally checks `nvof`, `nvofvisual` and the built `dsdirection` plugin;
  optical-flow support depends on the GPU/runtime.
- **12:** put at least two supported videos in `lessons/12_custom_multisource_tracker/videos/`.
  The runner uses up to four sorted MP4/MKV/MOV files; the notebook explains the four-camera exercise.

The launcher mounts the parent **OpenCV** folder at `/workspace`. This makes the
existing source checkout and shared videos available alongside the practical.
Notebook setup cells locate that root automatically when opened from OpenCV, this
project, or its notebook folder.

Next: [lesson index and commands](../README.md) · [troubleshooting](../docs/TROUBLESHOOTING.md).
