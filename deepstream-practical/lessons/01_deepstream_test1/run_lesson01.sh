#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/01_deepstream_test1"
INPUT_H264="/opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.h264"
PGIE_CFG="/workspace/deepstream-practical/lab/pgie_config.txt"
OUT_MP4="$DIR/out_test1_c.mp4"
OUT_JSONL="$DIR/detections_test1.jsonl"

cd "$DIR"

build_app() {
  echo "=== [Lesson 01] Compiling lesson01_test1.c (CUDA 13.2 / DeepStream 9.2) ==="
  make clean
  make CUDA_VER=13.2
  ls -lh "$DIR/lesson01_test1"
}

run_app() {
  if [[ ! -x "$DIR/lesson01_test1" ]]; then
    build_app
  fi
  rm -f "$OUT_MP4" "$OUT_JSONL"
  echo "=== [Lesson 01] Running ./lesson01_test1 ==="
  ./lesson01_test1 "$INPUT_H264" "$PGIE_CFG" "$OUT_MP4" "$OUT_JSONL"
  # Cache newly serialized TensorRT engine inside /workspace so future `--rm` containers
  # skip the ~2-minute rebuild for GTX 1650 (sm_75).
  BUILT_ENGINE="/opt/nvidia/deepstream/deepstream-9.2/samples/models/Primary_Detector/resnet18_trafficcamnet_pruned.onnx_b1_gpu0_fp16.engine"
  CACHED_ENGINE="/workspace/deepstream-practical/lab/resnet18_trafficcamnet_b1_fp16.engine"
  if [[ ! -f "$CACHED_ENGINE" && -f "$BUILT_ENGINE" ]]; then
    cp "$BUILT_ENGINE" "$CACHED_ENGINE"
    echo "[CACHE] Saved TensorRT engine -> $CACHED_ENGINE"
  fi
  echo
  echo "=== Outputs ==="
  ls -lh "$OUT_MP4" "$OUT_JSONL"
  echo "JSONL lines (frames): $(wc -l < "$OUT_JSONL")"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *)
    echo "Usage: bash run_lesson01.sh {build|run|all}"
    exit 1
    ;;
esac
