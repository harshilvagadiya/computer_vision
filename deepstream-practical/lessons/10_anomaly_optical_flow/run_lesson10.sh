#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/10_anomaly_optical_flow"
PLUGIN_SRC="/workspace/third_party/DeepStream/src/apps/reference_apps/anomaly/plugins/gst-dsdirection"
PLUGIN_OUT="$DIR/plugins"
PGIE_CFG="/workspace/deepstream-practical/lab/pgie_config.txt"
SAMPLE_MP4="/opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"
OUT_OF="$DIR/out_optical_flow.mp4"
OUT_DIR="$DIR/out_direction.mp4"

build_plugin() {
  echo "=== [Lesson 10] Compiling custom GStreamer plugin: libnvdsgst_dsdirection.so ==="
  mkdir -p /tmp/build_dsdir "$PLUGIN_OUT"
  rm -rf /tmp/build_dsdir/gst-dsdirection
  cp -r "$PLUGIN_SRC" /tmp/build_dsdir/gst-dsdirection
  cd /tmp/build_dsdir/gst-dsdirection
  make clean || true
  make -C dsdirection_lib clean || true
  make
  cp -f libnvdsgst_dsdirection.so "$PLUGIN_OUT/"
  ls -lh "$PLUGIN_OUT/libnvdsgst_dsdirection.so"
}

run_app() {
  [[ -f "$PLUGIN_OUT/libnvdsgst_dsdirection.so" ]] || build_plugin
  export GST_PLUGIN_PATH="$PLUGIN_OUT:${GST_PLUGIN_PATH:-}"
  rm -f "$OUT_OF" "$OUT_DIR"

  echo "=== [Lesson 10] Verifying plugins: nvof, nvofvisual, dsdirection ==="
  gst-inspect-1.0 dsdirection >/dev/null && echo "  [OK] dsdirection"
  gst-inspect-1.0 nvof >/dev/null && echo "  [OK] nvof"
  gst-inspect-1.0 nvofvisual >/dev/null && echo "  [OK] nvofvisual"

  echo "=== [Lesson 10] Running Optical Flow + dsdirection pipeline (headless -> MP4) ==="
  gst-launch-1.0 -e \
    filesrc location="$SAMPLE_MP4" ! qtdemux ! h264parse ! nvv4l2decoder ! m.sink_0 \
    nvstreammux name=m batch-size=1 width=1280 height=720 batched-push-timeout=40000 \
    ! nvinfer config-file-path="$PGIE_CFG" \
    ! nvof ! tee name=t \
    t. ! queue ! nvofvisual ! nvvideoconvert ! 'video/x-raw(memory:NVMM),format=NV12' \
       ! nvv4l2h264enc bitrate=3000000 ! h264parse ! qtmux ! filesink location="$OUT_OF" sync=0 \
    t. ! queue ! dsdirection ! nvvideoconvert ! nvdsosd ! nvvideoconvert \
       ! 'video/x-raw(memory:NVMM),format=NV12' \
       ! nvv4l2h264enc bitrate=3000000 ! h264parse ! qtmux ! filesink location="$OUT_DIR" sync=0

  ls -lh "$OUT_OF" "$OUT_DIR"
}

case "$MODE" in
  build) build_plugin ;;
  run)   run_app ;;
  all)   build_plugin && run_app ;;
  *) echo "Usage: bash run_lesson10.sh {build|run|all}"; exit 1 ;;
esac
