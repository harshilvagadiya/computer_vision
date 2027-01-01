"""Pure-Python DeepStream person tracking (PeopleNet v2.6.3 -> NvDCF).

Runs inside the DeepStream Docker container via run_native.sh and writes tracks.csv directly.
No C++, no Makefile, no BodyPose3DNet.
"""

import csv
import sys
from pathlib import Path
from urllib.parse import unquote, urlparse

from pyservicemaker import BatchMetadataOperator, Pipeline, Probe

CONFIG_FILE = "/workspace/projects/cctv-person-activity/config_peoplenet.txt"
TRACKER_LIB = "/opt/nvidia/deepstream/deepstream/lib/libnvds_nvmultiobjecttracker.so"
TRACKER_CONFIG = "/opt/nvidia/deepstream/deepstream/samples/configs/deepstream-app/config_tracker_NvDCF_perf.yml"
INVALID_ID = (1 << 64) - 1

CSV_COLUMNS = ["video", "frame", "time_s", "track_id", "confidence", "x1", "y1", "x2", "y2"]


class TrackCsvWriter(BatchMetadataOperator):
    def __init__(self, csv_path, video_name, fps, width, height):
        super().__init__()
        self.video_name = video_name
        self.fps = fps
        self.width = width
        self.height = height
        self.rows = 0
        self.file = open(csv_path, "w", newline="", encoding="utf-8")
        self.writer = csv.DictWriter(self.file, fieldnames=CSV_COLUMNS)
        self.writer.writeheader()

    def handle_metadata(self, batch_meta):
        for frame_meta in batch_meta.frame_items:
            frame_num = int(frame_meta.frame_number)
            time_s = round(frame_num / self.fps, 4)

            for obj in frame_meta.object_items:
                track_id = int(obj.object_id)
                if track_id == INVALID_ID or int(obj.class_id) != 0:
                    continue

                # Clamp boxes inside frame bounds
                box = obj.rect_params
                x1 = max(0.0, float(box.left))
                y1 = max(0.0, float(box.top))
                x2 = min(float(self.width), float(box.left + box.width))
                y2 = min(float(self.height), float(box.top + box.height))
                if x2 <= x1 or y2 <= y1:
                    continue

                self.writer.writerow({
                    "video": self.video_name,
                    "frame": frame_num,
                    "time_s": time_s,
                    "track_id": str(track_id),
                    "confidence": round(float(obj.confidence), 4),
                    "x1": round(x1, 2),
                    "y1": round(y1, 2),
                    "x2": round(x2, 2),
                    "y2": round(y2, 2),
                })
                self.rows += 1

    def close(self):
        self.file.close()


def main():
    if len(sys.argv) != 6:
        print("Usage: track_deepstream.py <uri> <out_csv> <fps> <width> <height>")
        return 2

    uri = sys.argv[1]
    out_csv = sys.argv[2]
    fps = float(sys.argv[3])
    width = int(sys.argv[4])
    height = int(sys.argv[5])
    video_name = unquote(Path(urlparse(uri).path).name)

    Path(out_csv).parent.mkdir(parents=True, exist_ok=True)
    logger = TrackCsvWriter(out_csv, video_name, fps, width, height)

    try:
        pipeline = Pipeline("cctv-tracking-python")
        pipeline.add("nvurisrcbin", "src", {"uri": uri})
        pipeline.add("nvstreammux", "mux", {
            "batch-size": 1,
            "width": width,
            "height": height,
            "batched-push-timeout": 40000,
        })
        pipeline.add("nvinfer", "pgie", {"config-file-path": CONFIG_FILE})
        pipeline.add("nvtracker", "tracker", {
            "ll-lib-file": TRACKER_LIB,
            "ll-config-file": TRACKER_CONFIG,
        })
        pipeline.add("fakesink", "sink", {"sync": 0})

        pipeline.link(("src", "mux"), ("", "sink_%u"))
        pipeline.link("mux", "pgie", "tracker", "sink")
        pipeline.attach("tracker", Probe("track_csv", logger))

        print(f"Tracking {video_name} ({width}x{height} @ {fps} fps)...")
        pipeline.start().wait()
    finally:
        logger.close()

    print(f"Done: wrote {logger.rows} detections to {out_csv}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
