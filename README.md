# Computer Vision Learning Workspace

Start here: **[Installation](setup/INSTALLATION.md)** ? **[OpenCV basics](notebooks/opencv/playground.ipynb)** ? projects or DeepStream.

## Folder structure

```text
OpenCV/
??? README.md
??? setup/                    # Installation and base Python dependencies
??? notebooks/
?   ??? opencv/               # Image, video, contours and segmentation practicals
?   ??? deep-learning/        # PyTorch and TensorFlow basics
??? projects/
?   ??? roi-extraction/       # Dataset ROI project and CPU/GPU comparison
??? deepstream-practical/     # DeepStream setup, 13 notebooks, code and runners
??? assets/
?   ??? images/               # Input photos
?   ??? videos/               # Input sample video
?   ??? references/           # Screenshot references
??? datasets/                 # Local datasets (not committed)
??? outputs/                  # Generated OpenCV files (not committed)
??? third_party/
?   ??? DeepStream/           # Existing NVIDIA checkout and its local files
??? docs/                     # Migration and workspace notes
```

## Choose a practical

| Practical | What to learn | Start |
|---|---|---|
| OpenCV playground | Images, drawing, video, ROI, thresholds, contours, segmentation | [Notebook](notebooks/opencv/playground.ipynb) |
| ROI extraction | ImageNet-mini sampling, crops, CPU vs GPU | [Project guide](projects/roi-extraction/README.md) |
| CCTV person activity | Native DeepStream PeopleNet, NvDCF, BodyPose3DNet and activity analysis | [Notebook](projects/cctv-person-activity/cctv_person_activity.ipynb) |
| Tensor fundamentals | PyTorch and TensorFlow tensors, devices, gradients, simple training | [Notebook](notebooks/deep-learning/pytorch_tensorflow_basics.ipynb) |
| DeepStream | GPU video detection, tracking, multi-stream analytics | [Project guide](deepstream-practical/README.md) |

## Daily use

Run from this OpenCV folder after installation:

```powershell
.\.venv\Scripts\python.exe -m jupyterlab .
```

Open a notebook and select the **OpenCV Practical** kernel. Run its workspace setup
cell first; it finds this root even when the notebook was opened from a subfolder.
General OpenCV notebooks write to `outputs/opencv/`. DeepStream results remain next
to their lesson code, as described in its project guide.

Input images live in `assets/images/`, videos in `assets/videos/`, and screenshots
in `assets/references/`. Put large datasets in `datasets/` and generated files in
`outputs/`. Keep new notebooks under the relevant topic and projects in their own folders.

The NVIDIA checkout is separate from our practical code. Its existing untracked
`lessons/`, `setup/` and `shared/` files were preserved inside that checkout.

[Old ? new file locations](docs/MIGRATION.md) ? [Dataset instructions](datasets/README.md) ? [Output locations](outputs/README.md)
