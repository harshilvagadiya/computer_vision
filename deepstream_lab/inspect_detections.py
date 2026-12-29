"""Inspect DeepStream detection output video and KITTI label files from Windows."""

from collections import Counter
from pathlib import Path
import sys

import cv2
import numpy as np


LAB_DIR = Path(__file__).resolve().parent
DEFAULT_VIDEO = LAB_DIR / "output_detected.mp4"
DEFAULT_LABELS = LAB_DIR / "kitti_labels"


def inspect_video(video_path: Path) -> list[np.ndarray]:
    if not video_path.exists():
        print(f"[NOT FOUND] {video_path}")
        print("Run Step 4 (`run_deepstream.sh detect`) first.")
        return []

    cap = cv2.VideoCapture(str(video_path))
    if not cap.isOpened():
        print(f"[ERROR] Could not open {video_path}")
        return []

    width = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))
    height = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
    fps = cap.get(cv2.CAP_PROP_FPS)
    total = int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
    print(f"Video: {video_path}")
    print(f"  Resolution : {width}x{height}")
    print(f"  FPS        : {fps:.2f}")
    print(f"  Frames     : {total}")
    print(f"  File size  : {video_path.stat().st_size / (1024 * 1024):.2f} MB")

    # Grab 4 evenly spaced frames for a quick preview grid
    indices = sorted(set(np.linspace(0, max(total - 1, 0), min(4, max(total, 1)), dtype=int)))
    frames = []
    for idx in indices:
        cap.set(cv2.CAP_PROP_POS_FRAMES, int(idx))
        ok, frame = cap.read()
        if ok:
            frames.append(frame)
    cap.release()
    return frames


def save_preview_grid(frames: list[np.ndarray], out_path: Path) -> None:
    if not frames:
        return
    resized = [cv2.resize(f, (640, 360)) for f in frames]
    while len(resized) < 4:
        resized.append(np.zeros_like(resized[0]))
    top = np.hstack(resized[:2])
    bottom = np.hstack(resized[2:4])
    grid = np.vstack([top, bottom])
    cv2.imwrite(str(out_path), grid)
    print(f"Saved preview grid: {out_path}")


def inspect_kitti_labels(labels_dir: Path) -> None:
    if not labels_dir.exists():
        print(f"[INFO] No labels folder yet: {labels_dir}")
        return

    files = sorted(labels_dir.glob("*.txt"))
    print(f"\nKITTI label files: {len(files)} in {labels_dir}")
    if not files:
        return

    counts: Counter[str] = Counter()
    sample_lines: list[str] = []
    for f in files:
        for line in f.read_text(encoding="utf-8", errors="ignore").splitlines():
            parts = line.split()
            if len(parts) < 8:
                continue
            cls_name = parts[0]
            counts[cls_name] += 1
            if len(sample_lines) < 5:
                sample_lines.append(f"  {f.name}: {line}")

    print("Detected object counts across all frames:")
    for cls_name, n in counts.most_common():
        print(f"  {cls_name:12s}: {n}")

    if sample_lines:
        print("\nSample raw KITTI lines (class trunc occ alpha x1 y1 x2 y2 ... conf):")
        for s in sample_lines:
            print(s)


def main() -> None:
    video_path = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_VIDEO
    labels_dir = Path(sys.argv[2]) if len(sys.argv) > 2 else DEFAULT_LABELS
    frames = inspect_video(video_path)
    if frames:
        save_preview_grid(frames, LAB_DIR / "preview_grid.png")
    inspect_kitti_labels(labels_dir)


if __name__ == "__main__":
    main()
