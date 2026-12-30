"""Lesson 07: Modern DeepStream in Pure Python (`pyservicemaker`)!

Simple Gujarati summary:
  Lesson 01-06 ma apde C/C++ ma GStreamer code lakhyo hato (~200-300 lines!).
  Have `pyservicemaker` thi e j GPU DeepStream pipeline **khali ~60 lines Python** ma bani jay 6!
  Aa script:
    1) `Pipeline` + `nvinfer` + `nvtracker` + `nvosdbin` + `filesink` Python ma banave 6.
    2) `BatchMetadataOperator` probe thi car/person count kare 6 ane JSONL save kare 6.
    3) Frame upar live HUD text (`osd.Text()`) GPU par draw kare 6.
"""

import json
import sys
from pathlib import Path

from pyservicemaker import BatchMetadataOperator, Pipeline, Probe, osd

LAB_DIR = Path("/workspace/deepstream-practical/lessons/07_pyservicemaker_opencv")
PGIE_CFG = "/workspace/deepstream-practical/lab/pgie_config.txt"
TRACKER_LIB = "/opt/nvidia/deepstream/deepstream/lib/libnvds_nvmultiobjecttracker.so"
TRACKER_CFG = "/opt/nvidia/deepstream/deepstream/samples/configs/deepstream-app/config_tracker_NvDCF_perf.yml"
INPUT_URI = "file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"
OUT_MP4 = str(LAB_DIR / "out_lesson07_py.mp4")
OUT_JSONL = LAB_DIR / "detections_lesson07.jsonl"


class DetectionLoggerProbe(BatchMetadataOperator):
    """Python equivalent of Lesson 01's C `osd_sink_pad_buffer_probe`!"""

    def __init__(self, jsonl_path: Path):
        super().__init__()                      # Base class initialize karo (mandatory!)
        self.fp = open(jsonl_path, "w", encoding="utf-8")  # JSONL log file kholo
        self.frames = 0                         # Total processed frames counter

    def handle_metadata(self, batch_meta):
        # Darek batch ma aaveli frames upar loop (C karta ketlu clean 6!)
        for frame_meta in batch_meta.frame_items:
            cars = 0
            persons = 0
            objs = []
            # Darek detected object (car, person, bicycle...) upar loop
            for obj in frame_meta.object_items:
                if obj.class_id == 0:
                    cars += 1
                elif obj.class_id == 2:
                    persons += 1
                r = obj.rect_params             # Bounding box coordinates
                objs.append({
                    "track_id": int(obj.object_id),
                    "class_id": int(obj.class_id),
                    "conf": round(float(obj.confidence), 4),
                    "bbox": [round(r.left, 1), round(r.top, 1),
                             round(r.left + r.width, 1), round(r.top + r.height, 1)],
                })

            # JSONL ma ek frame ni ek line save karo (pachi OpenCV privacy blur ma vaparshu!)
            self.fp.write(json.dumps({
                "frame": int(frame_meta.frame_number),
                "cars": cars,
                "persons": persons,
                "objects": objs,
            }) + "\n")

            # GPU par OSD live text banner draw karo
            disp = batch_meta.acquire_display_meta()
            txt = osd.Text()
            txt.display_text = f"PyServiceMaker | F={frame_meta.frame_number} | V={cars} P={persons}".encode("ascii")
            txt.x_offset = 16
            txt.y_offset = 16
            txt.font.name = osd.FontFamily.Serif
            txt.font.size = 16
            txt.font.color = osd.Color(1.0, 1.0, 1.0, 1.0)
            txt.set_bg_color = True
            txt.bg_color = osd.Color(0.0, 0.0, 0.0, 0.75)
            disp.add_text(txt)
            frame_meta.append(disp)

            if self.frames % 150 == 0:
                print(f"[Lesson 07 Py] Frame {frame_meta.frame_number:4d} | V={cars} P={persons}", flush=True)
            self.frames += 1

    def close(self):
        self.fp.close()


def main() -> int:
    probe_op = DetectionLoggerProbe(OUT_JSONL)
    try:
        # 1. Pipeline banavo + elements add karo
        p = Pipeline("lesson07-pyservicemaker")
        p.add("nvurisrcbin", "src", {"uri": INPUT_URI})
        p.add("nvstreammux", "mux", {
            "batch-size": 1, "width": 1280, "height": 720, "batched-push-timeout": 40000
        })
        p.add("nvinfer", "pgie", {"config-file-path": PGIE_CFG})
        p.add("nvtracker", "tracker", {"ll-lib-file": TRACKER_LIB, "ll-config-file": TRACKER_CFG})
        p.add("nvvideoconvert", "conv1")
        p.add("nvdsosd", "osd")
        p.add("nvvideoconvert", "conv2")
        p.add("capsfilter", "caps", {"caps": "video/x-raw(memory:NVMM),format=NV12"})
        p.add("nvv4l2h264enc", "enc", {"bitrate": 3000000})
        p.add("h264parse", "parse")
        p.add("qtmux", "qtmux")
        p.add("filesink", "sink", {"location": OUT_MP4, "sync": 0})

        # 2. Request pad linking (`src` -> `mux.sink_0`) + downstream chain link
        p.link(("src", "mux"), ("", "sink_%u"))
        p.link("mux", "pgie", "tracker", "conv1", "osd", "conv2", "caps", "enc", "parse", "qtmux", "sink")

        # 3. Python metadata probe attach karo `osd` par
        p.attach("osd", Probe("logger", probe_op))

        print("=== Lesson 07: Starting pyservicemaker GPU pipeline ===")
        p.start().wait()  # EOS sudhi wait karo
    finally:
        probe_op.close()

    print(f"=== Finished: {probe_op.frames} frames logged to {OUT_JSONL} ===")
    return 0


if __name__ == "__main__":
    sys.exit(main())
