#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/02_deepstream_test2"
LAB="/workspace/deepstream-practical/lab"
INPUT_H264="/opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.h264"
PGIE_CFG="$LAB/pgie_config.txt"
SGIE1_CFG="$DIR/sgie1_vehiclemake.txt"
SGIE2_CFG="$DIR/sgie2_vehicletypes.txt"
OUT_MP4="$DIR/out_test2.mp4"
OUT_JSONL="$DIR/detections_test2.jsonl"

cd "$DIR"

build_app() {
  echo "=== [Lesson 02] Compiling lesson02_test2.c ==="
  make clean && make CUDA_VER=13.2
  ls -lh "$DIR/lesson02_test2"
}

cache_engine() {
  local built="$1" cached="$2"
  if [[ ! -f "$cached" && -f "$built" ]]; then
    cp "$built" "$cached"
    echo "[CACHE] Saved engine -> $cached"
  fi
}

run_app() {
  [[ -x "$DIR/lesson02_test2" ]] || build_app
  rm -f "$OUT_MP4" "$OUT_JSONL"
  echo "=== [Lesson 02] Running ./lesson02_test2 (PGIE + NvDCF Tracker + SGIE1 Make + SGIE2 Type) ==="
  ./lesson02_test2 "$INPUT_H264" "$PGIE_CFG" "$SGIE1_CFG" "$SGIE2_CFG" "$OUT_MP4" "$OUT_JSONL"
  # Cache newly built SGIE engines inside /workspace so future runs are fast!
  cache_engine "/opt/nvidia/deepstream/deepstream-9.2/samples/models/Primary_Detector/resnet18_trafficcamnet_pruned.onnx_b1_gpu0_fp16.engine" \
               "$LAB/resnet18_trafficcamnet_b1_fp16.engine"
  cache_engine "/opt/nvidia/deepstream/deepstream-9.2/samples/models/Secondary_VehicleMake/resnet18_vehiclemakenet_pruned.onnx_b16_gpu0_fp16.engine" \
               "$LAB/sgie1_vehiclemake_b16_fp16.engine"
  cache_engine "/opt/nvidia/deepstream/deepstream-9.2/samples/models/Secondary_VehicleTypes/resnet18_vehicletypenet_pruned.onnx_b16_gpu0_fp16.engine" \
               "$LAB/sgie2_vehicletypes_b16_fp16.engine"
  ls -lh "$OUT_MP4" "$OUT_JSONL"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson02.sh {build|run|all}"; exit 1 ;;
esac
