# Installation and notebook setup

Run the following in PowerShell from the OpenCV workspace root:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r setup/requirements.txt
.\.venv\Scripts\python.exe -m ipykernel install --user --name opencv-practical --display-name "OpenCV Practical"
.\.venv\Scripts\python.exe -m jupyterlab .
```

In VS Code or Jupyter, select **OpenCV Practical**. Run the workspace setup cell at
the top of each general notebook before running the lesson cells. It changes the
kernel working directory to the workspace root, so asset and output paths stay consistent.

## What each practical needs

| Practical | Additional requirements |
|---|---|
| OpenCV playground | Base requirements above; desktop display for `imshow`, trackbars and `selectROI` |
| ROI extraction, CPU sections | ImageNet-mini dataset under `datasets/imagenet-mini/train/` |
| ROI extraction, GPU sections | A compatible CuPy installation and GPU runtime; skip these sections for CPU-only study |
| PyTorch/TensorFlow basics | Install the framework for the sections you want to run in this same kernel; GPU builds depend on platform/runtime |
| DeepStream | Docker, NVIDIA GPU access and the project's SDK image; follow its separate guide below |

For optional frameworks, follow the vendors' platform-specific installation
instructions instead of installing an arbitrary CUDA build. The base requirements
intentionally contain only the packages needed for the OpenCV practicals.

## Where to start

- [OpenCV playground](../notebooks/opencv/playground.ipynb)
- [ROI project and dataset setup](../projects/roi-extraction/README.md)
- [DeepStream installation](../deepstream-practical/setup/INSTALLATION.md)

OpenCV GUI cells open desktop windows and may wait for a keypress or ROI selection.
Run these locally with a display. Existing embedded notebook results are historical
outputs, not proof that packages or GPU support are installed on the current machine.

If an import fails, check the selected kernel and install into its interpreter.
If an asset is missing, rerun the workspace setup cell and inspect `assets/`.
