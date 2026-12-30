# Troubleshooting

| Symptom | Check / next step |
|---|---|
| `dockerDesktopLinuxEngine` pipe not found | Start Docker Desktop, enable its WSL 2 engine and wait until `docker info` succeeds. |
| Docker command not found | Install Docker Desktop and reopen the terminal. |
| GPU unavailable in container | Check host `nvidia-smi`, WSL status and Docker's GPU setup guide linked in installation. |
| Image pull fails / manifest unknown | Check registry access and the exact project image tag. Do not change only the tag while leaving SDK paths unchanged. |
| `[MISSING]` plugin | Inspect the plugin in the selected container. Some pipelines need additional codecs or hardware capabilities. |
| `x264enc` absent | The base detection runner tries the NVIDIA encoder. If both encoders are absent, follow the image's additional-install instructions. Changes in a `--rm` container disappear when it exits. |
| Notebook cannot locate workspace | Launch Jupyter from OpenCV or `deepstream-practical`; restart the kernel and run its setup cell. |
| `cv2` / matplotlib missing | Select the installed notebook kernel and install `setup/requirements-notebooks.txt` into that interpreter. |
| Source file missing in lesson 08–10 | Check `OpenCV/third_party/DeepStream/src`; the source checkout is separate and ignored by Git. |
| No output MP4 / JSONL | Read the first pipeline error and exit code. Check the corresponding `lessons/<number>.../` directory. |
| First inference is slow | TensorRT may be building the GPU-specific engine. Watch logs and allow it to complete. |
| Engine fails after SDK/GPU change | Regenerate the affected `.engine` cache for that runtime/GPU; preserve source models and configs. |
| Custom video does not decode | Check the actual codec, not just `.mp4`; the lesson's hardware decoder path expects a supported codec. |
| Lesson 12 has no input | Add at least two videos to its `videos/` directory. Use four for the full exercise. |

Use `python run.py 01 --dry-run` to inspect mount and runner paths without Docker.
The lesson runners overwrite their own generated results when rerun. Notebook
embedded outputs are historical examples, not evidence that the current runtime passed.
