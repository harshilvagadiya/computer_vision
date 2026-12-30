#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/06_nvdsanalytics"
LAB="/workspace/deepstream-practical/lab"
INPUT_H264="/opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.h264"
PGIE_CFG="$LAB/pgie_config.txt"
AN_CFG="$DIR/config_analytics_720p.txt"
OUT_MP4="$DIR/out_analytics.mp4"
OUT_JSONL="$DIR/analytics_log.jsonl"

cd "$DIR"

build_app() {
  echo "=== [Lesson 06] Compiling lesson06_analytics.cpp ==="
  make clean && make CUDA_VER=13.2
  ls -lh "$DIR/lesson06_analytics"
}

run_app() {
  [[ -x "$DIR/lesson06_analytics" ]] || build_app
  rm -f "$OUT_MP4" "$OUT_JSONL"
  echo "=== [Lesson 06] Running ./lesson06_analytics ==="
  ./lesson06_analytics "$INPUT_H264" "$PGIE_CFG" "$AN_CFG" "$OUT_MP4" "$OUT_JSONL"
  ls -lh "$OUT_MP4" "$OUT_JSONL"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson06.sh {build|run|all}"; exit 1 ;;
esac
