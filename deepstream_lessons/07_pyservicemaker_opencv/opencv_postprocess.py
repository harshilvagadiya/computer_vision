"""Lesson 07 (Part B — Windows OpenCV Bridge): Privacy Blur on DeepStream Detections!

Simple Gujarati summary:
  `gst-dsexample` ma OpenCV deprecated thai gayu 6 (DeepStream 9.2 README pramane).
  Etle real-world best approach:
    1) Heavy AI detection + tracking GPU par `pyservicemaker` thi fast chalavo -> JSONL + MP4!
    2) Custom OpenCV kaam (eg. person privacy blur, custom drawing) Python OpenCV thi karo!
"""

import json
from pathlib import Path
import cv2

LAB_DIR = Path(__file__).resolve().parent
IN_MP4 = LAB_DIR / "out_lesson07_py.mp4"
IN_JSONL = LAB_DIR / "detections_lesson07.jsonl"
OUT_PNG = LAB_DIR / "opencv_privacy_blur_preview.png"


def main() -> None:
    if not IN_MP4.exists() or not IN_JSONL.exists():
        print("Run Lesson 07 Part A (`run_lesson07.sh`) first.")
        return

    # JSONL mathi frame #200 na detected persons (class_id == 2) shodo
    target_frame = 200
    target_objs = []
    for line in IN_JSONL.read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        row = json.loads(line)
        if row["frame"] == target_frame:
            target_objs = row["objects"]
            break

    cap = cv2.VideoCapture(str(IN_MP4))
    cap.set(cv2.CAP_PROP_POS_FRAMES, target_frame)
    ok, frame = cap.read()
    cap.release()
    if not ok:
        print(f"Could not read frame {target_frame}")
        return

    before = frame.copy()     # Original DeepStream frame
    after = frame.copy()      # OpenCV privacy-blurred frame
    h, w = after.shape[:2]
    blurred_count = 0

    for obj in target_objs:
        if obj["class_id"] != 2:   # Khali `person` (class_id=2) ne blur karo!
            continue
        x1, y1, x2, y2 = [int(v) for v in obj["bbox"]]
        x1, y1 = max(0, x1), max(0, y1)
        x2, y2 = min(w, x2), min(h, y2)
        if x2 <= x1 or y2 <= y1:
            continue
        # Crop ROI -> Gaussian blur -> pachu frame ma paste!
        roi = after[y1:y2, x1:x2]
        after[y1:y2, x1:x2] = cv2.GaussianBlur(roi, (35, 35), 0)
        blurred_count += 1

    cv2.putText(before, "BEFORE (DeepStream GPU OSD)", (16, h - 20),
                cv2.FONT_HERSHEY_SIMPLEX, 0.8, (0, 255, 255), 2)
    cv2.putText(after, f"AFTER (OpenCV Blur: {blurred_count} persons)", (16, h - 20),
                cv2.FONT_HERSHEY_SIMPLEX, 0.8, (0, 255, 0), 2)

    side_by_side = cv2.hconcat([cv2.resize(before, (640, 360)), cv2.resize(after, (640, 360))])
    cv2.imwrite(str(OUT_PNG), side_by_side)
    print(f"Saved {OUT_PNG} (blurred {blurred_count} persons in frame {target_frame})")


if __name__ == "__main__":
    main()
