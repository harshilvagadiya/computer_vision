"""Lesson 11: pyservicemaker Flow API + nvdsanalytics (headless MP4 + JSONL).

Based on NVIDIA `src/apps/reference_apps/pyservicemaker_sample_apps/flow_api/deepstream_nvdsanalytics_test_app/`.
"""

import json
import sys
from pathlib import Path

from pyservicemaker import BatchMetadataOperator, Flow, Pipeline, Probe, osd

OUT_DIR = Path("/workspace/deepstream-practical/lessons/11_pyservicemaker_sample_apps")
PGIE_CFG = "/workspace/deepstream-practical/lab/pgie_config.txt"
ANALYTICS_CFG = "/workspace/deepstream-practical/lessons/06_nvdsanalytics/config_analytics_720p.txt"
TRACKER_LIB = "/opt/nvidia/deepstream/deepstream/lib/libnvds_nvmultiobjecttracker.so"
TRACKER_CFG = "/opt/nvidia/deepstream/deepstream/samples/configs/deepstream-app/config_tracker_NvDCF_perf.yml"
INPUT_URI = "file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"
OUT_JSONL = OUT_DIR / "flow_analytics.jsonl"


class AnalyticsFlowProbe(BatchMetadataOperator):
    """Reads PGIE + tracker + nvdsanalytics metadata in pure Python Flow API."""

    def __init__(self, jsonl_path: Path):
        super().__init__()
        self.fp = open(jsonl_path, "w", encoding="utf-8")
        self.frames = 0

    def handle_metadata(self, batch_meta):
        for frame_meta in batch_meta.frame_items:
            cars = 0
            persons = 0
            roi_cnt = 0
            lc_cum = 0
            oc_alert = False

            for obj in frame_meta.object_items:
                if obj.class_id == 0:
                    cars += 1
                elif obj.class_id == 2:
                    persons += 1

            for um in frame_meta.nvdsanalytics_frame_items:
                info = um.as_nvdsanalytics_frame()
                roi_cnt = sum(info.obj_in_roi_cnt.values()) if info.obj_in_roi_cnt else 0
                lc_cum = sum(info.obj_lc_cum_cnt.values()) if info.obj_lc_cum_cnt else 0
                oc_alert = any(info.oc_status.values()) if info.oc_status else False

            self.fp.write(json.dumps({
                "frame": int(frame_meta.frame_number),
                "cars": cars,
                "persons": persons,
                "roi_count": int(roi_cnt),
                "line_cross_cum": int(lc_cum),
                "overcrowding": bool(oc_alert),
            }) + "\n")

            disp = batch_meta.acquire_display_meta()
            txt = osd.Text()
            txt.display_text = f"FlowAPI | V={cars} P={persons} ROI={roi_cnt} LC={lc_cum}".encode("ascii")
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
                print(f"[Lesson 11 Flow] F={frame_meta.frame_number:4d} V={cars} P={persons} ROI={roi_cnt} LC={lc_cum}", flush=True)
            self.frames += 1

    def close(self):
        self.fp.close()


def main() -> int:
    probe_op = AnalyticsFlowProbe(OUT_JSONL)
    try:
        pipe = Pipeline("lesson11-flow-api")
        flow = Flow(pipe).batch_capture([INPUT_URI]).infer(PGIE_CFG)
        flow = flow.track(ll_config_file=TRACKER_CFG, ll_lib_file=TRACKER_LIB)
        flow = flow.analyze(ANALYTICS_CFG)
        # Headless encode via Flow().encode() or explicit sink fallback
        flow.attach(what=Probe("analytics_logger", probe_op)).encode(
            str(OUT_DIR / "out_lesson11_flow.mp4")
        )()
    finally:
        probe_op.close()
    print(f"=== Done: {probe_op.frames} frames -> {OUT_JSONL} ===")
    return 0


if __name__ == "__main__":
    sys.exit(main())
