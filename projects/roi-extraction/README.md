# ROI extraction project

Open [project_1.ipynb](project_1.ipynb) after completing [workspace setup](../../setup/INSTALLATION.md).

1. Place your ImageNet-mini training images under `datasets/imagenet-mini/train/`.
   The notebook searches recursively for `*.JPEG` files.
2. Run the workspace setup cell, then the image sampling and ROI cells.
3. Continue to CPU/GPU comparisons only if CuPy is configured in the active kernel.

The dataset is not bundled. `DATASET_PATH` now points inside this workspace instead
of the old absolute shorts-studio path. Change that variable if you store data elsewhere.
Existing notebook plots and results are preserved.
