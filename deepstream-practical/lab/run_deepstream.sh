#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-verify}"
LAB_DIR="/workspace/deepstream-practical/lab"
SAMPLE_VIDEO="/opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"

check_plugin() {
  local p="$1"
  if gst-inspect-1.0 "$p" >/dev/null 2>&1; then
    echo "  [OK] $p"
  else
    echo "  [MISSING] $p"
  fi
}

case "$MODE" in
  verify)
    echo "=== GPU inside container ==="
    nvidia-smi --query-gpu=name,driver_version,memory.total,compute_cap --format=csv,noheader
    echo
    echo "=== DeepStream versions ==="
    deepstream-app --version-all
    echo
    echo "=== Key GStreamer plugins ==="
    for p in nvv4l2decoder nvstreammux nvinfer nvdsosd nvv4l2h264enc x264enc qtmux; do
      check_plugin "$p"
    done
    echo
    echo "=== Sample streams ==="
    ls -lh /opt/nvidia/deepstream/deepstream/samples/streams/
    ;;

  detect)
    mkdir -p "$LAB_DIR/kitti_labels"
    rm -f "$LAB_DIR/kitti_labels"/*.txt "$LAB_DIR/output_detected.mp4"

    CFG="$LAB_DIR/ds_detect_config.txt"
    if ! gst-inspect-1.0 x264enc >/dev/null 2>&1; then
      if gst-inspect-1.0 nvv4l2h264enc >/dev/null 2>&1; then
        echo "[INFO] x264enc not installed; switching temp config to enc-type=0 (nvv4l2h264enc)."
        CFG="/tmp/ds_detect_hw.txt"
        sed 's/^enc-type=1$/enc-type=0/' "$LAB_DIR/ds_detect_config.txt" > "$CFG"
      else
        echo "[ERROR] Neither x264enc nor nvv4l2h264enc is available."
        echo "Run inside the container: /opt/nvidia/deepstream/deepstream/user_additional_install.sh"
        exit 1
      fi
    fi

    echo "=== Running deepstream-app detection ==="
    echo "Note: First run builds the TensorRT .engine file (~1-3 min on GTX 1650)."
    deepstream-app -c "$CFG"

    echo
    echo "=== Done ==="
    ls -lh "$LAB_DIR/output_detected.mp4"
    echo "KITTI label files: $(ls -1 "$LAB_DIR/kitti_labels"/*.txt 2>/dev/null | wc -l)"
    ;;

  gst)
    OUT="$LAB_DIR/output_gst.mp4"
    rm -f "$OUT"
    if gst-inspect-1.0 nvv4l2h264enc >/dev/null 2>&1; then
      ENC="nvv4l2h264enc bitrate=2500000"
      ENC_CAPS="video/x-raw(memory:NVMM),format=NV12"
    elif gst-inspect-1.0 x264enc >/dev/null 2>&1; then
      ENC="x264enc bitrate=2500 speed-preset=ultrafast"
      ENC_CAPS="video/x-raw,format=I420"
    else
      echo "[ERROR] Neither nvv4l2h264enc nor x264enc is available."
      exit 1
    fi

    echo "=== Running raw GStreamer pipeline (encoder: $ENC) ==="
    gst-launch-1.0 -e \
      filesrc location="$SAMPLE_VIDEO" \
      ! qtdemux ! h264parse ! nvv4l2decoder ! queue ! mux.sink_0 \
      nvstreammux name=mux batch-size=1 width=1280 height=720 batched-push-timeout=40000 \
      ! nvinfer config-file-path="$LAB_DIR/pgie_config.txt" \
      ! nvvideoconvert ! nvdsosd \
      ! nvvideoconvert ! "$ENC_CAPS" \
      ! $ENC ! h264parse ! qtmux \
      ! filesink location="$OUT"

    ls -lh "$OUT"
    ;;

  custom)
    REL_VIDEO="${2:-outputs/opencv/encoded_sample.mp4}"
    SRC_VIDEO="/workspace/$REL_VIDEO"
    if [[ ! -f "$SRC_VIDEO" ]]; then
      echo "[ERROR] Video not found: $SRC_VIDEO"
      exit 1
    fi
    mkdir -p "$LAB_DIR/kitti_labels_custom"
    rm -f "$LAB_DIR/kitti_labels_custom"/*.txt "$LAB_DIR/output_custom.mp4"

    CFG="/tmp/ds_detect_custom.txt"
    cp "$LAB_DIR/ds_detect_config.txt" "$CFG"
    sed -i "s|^uri=.*|uri=file://$SRC_VIDEO|" "$CFG"
    sed -i "s|^output-file=.*|output-file=$LAB_DIR/output_custom.mp4|" "$CFG"
    sed -i "s|^gie-kitti-output-dir=.*|gie-kitti-output-dir=$LAB_DIR/kitti_labels_custom|" "$CFG"
    if ! gst-inspect-1.0 x264enc >/dev/null 2>&1 && gst-inspect-1.0 nvv4l2h264enc >/dev/null 2>&1; then
      sed -i 's/^enc-type=1$/enc-type=0/' "$CFG"
    fi

    echo "=== Running detection on $SRC_VIDEO ==="
    deepstream-app -c "$CFG"
    ls -lh "$LAB_DIR/output_custom.mp4"
    ;;

  *)
    echo "Usage: bash /workspace/deepstream-practical/lab/run_deepstream.sh {verify|detect|gst|custom [relative_video_path]}"
    exit 1
    ;;
esac
