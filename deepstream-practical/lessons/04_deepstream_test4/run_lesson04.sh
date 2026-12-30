#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/04_deepstream_test4"
LAB="/workspace/deepstream-practical/lab"
INPUT_H264="/opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.h264"
PGIE_CFG="$LAB/pgie_config.txt"
MSG_CFG="$DIR/msgconv_config.txt"
OUT_MP4="$DIR/out_test4.mp4"
PAYLOAD_DIR="$DIR/payloads"

cd "$DIR"

build_app() {
  echo "=== [Lesson 04] Compiling lesson04_test4.c ==="
  make clean && make CUDA_VER=13.2
  ls -lh "$DIR/lesson04_test4"
}

run_app() {
  [[ -x "$DIR/lesson04_test4" ]] || build_app
  mkdir -p "$PAYLOAD_DIR"
  rm -f "$OUT_MP4" "$PAYLOAD_DIR"/*
  echo "=== [Lesson 04] Running ./lesson04_test4 (tee -> MP4 + nvmsgconv JSON payloads) ==="
  ./lesson04_test4 "$INPUT_H264" "$PGIE_CFG" "$MSG_CFG" "$OUT_MP4" "$PAYLOAD_DIR"
  echo
  echo "=== Outputs ==="
  ls -lh "$OUT_MP4"
  echo "Cloud payload files saved: $(ls -1 "$PAYLOAD_DIR" | wc -l)"
  ls -1 "$PAYLOAD_DIR" | head -n 5
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson04.sh {build|run|all}"; exit 1 ;;
esac
