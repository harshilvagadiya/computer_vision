# Computer Vision (OpenCV Practice)

Beginner-friendly OpenCV practice scripts, notes, and sample media.

## Contents
- `playground.ipynb` — Step-by-step Jupyter notebook covering:
  - **Image basics**: `cv2.imread()`, `cv2.imshow()`, `cv2.imwrite()`, load checks, pixel access/editing (`img[y, x]`), ROI slicing, and `cv2.split()` / `cv2.merge()`
  - **Drawing & video**: `cv2.line()`, `cv2.rectangle()`, `cv2.circle()`, `cv2.putText()`, `cv2.VideoCapture()`, `cv2.VideoWriter()`, and releasing resources
  - **Normalized Coordinates & ROI**: converting `0.0–1.0` coordinates to pixels across resolutions, interactive `cv2.selectROI()` saved to `roi.json`, and pixel intensity normalization (`img / 255.0` vs `cv2.normalize()`)
  - **Encoding & decoding**: `cv2.imencode()` / `cv2.imdecode()`, FourCC codecs, and CPU vs hardware encoding
- `project_1.ipynb` — ROI extraction on `imagenet-mini` + beginner CPU vs GPU (`CuPy`) comparison
- `main.py` — Standalone OpenCV Python practice script
- `images/` — Sample image and video assets used by the notebook and script

## Setup
```bash
pip install opencv-python
```
Run `playground.ipynb` in Jupyter/VS Code (from the repo root) or run:
```bash
python main.py
```
