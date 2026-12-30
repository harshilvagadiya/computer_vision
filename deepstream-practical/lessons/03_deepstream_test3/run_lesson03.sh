#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/03_deepstream_test3"
LAB="/workspace/deepstream-practical/lab"
PGIE_CFG="$DIR/pgie_b2_config.txt"
OUT_MP4="$DIR/out_test3_grid.mp4"
OUT_JSONL="$DIR/detections_test3.jsonl"
URI1="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"
URI2="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_qHD.mp4"

cd "$DIR"

build_app() {
  echo "=== [Lesson 03] Compiling lesson03_test3.c ==="
  make clean && make CUDA_VER=13.2
  ls -lh "$DIR/lesson03_test3"
}

run_app() {
  [[ -x "$DIR/lesson03_test3" ]] || build_app
  rm -f "$OUT_MP4" "$OUT_JSONL"
  echo "=== [Lesson 03] Running ./lesson03_test3 (2 streams -> 1x2 tiled grid) ==="
  ./lesson03_test3 "$PGIE_CFG" "$OUT_MP4" "$OUT_JSONL" "$URI1" "$URI2"
  BUILT_B2="/opt/nvidia/deepstream/deepstream-9.2/samples/models/Primary_Detector/resnet18_trafficcamnet_pruned.onnx_b2_gpu0_fp16.engine"
  CACHED_B2="$LAB/resnet18_trafficcamnet_b2_fp16.engine"
  if [[ ! -f "$CACHED_B2" && -f "$BUILT_B2" ]]; then
    cp "$BUILT_B2" "$CACHED_B2"
    echo "[CACHE] Saved b2 engine -> $CACHED_B2"
  fi
  ls -lh "$OUT_MP4" "$OUT_JSONL"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson03.sh {build|run|all}"; exit 1 ;;
esac
