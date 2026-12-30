#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/12_custom_multisource_tracker"
LAB="/workspace/deepstream-practical/lab"
PGIE_CFG="$DIR/pgie_b4_config.txt"
VID_DIR="$DIR/videos"
OUT_MP4="$DIR/out_multisource_grid.mp4"
OUT_JSONL="$DIR/multisource_tracks.jsonl"

cd "$DIR"

build_app() {
  echo "=== [Lesson 12] Compiling lesson12_multisource.c ==="
  make clean && make CUDA_VER=13.2
  ls -lh "$DIR/lesson12_multisource"
}

run_app() {
  [[ -x "$DIR/lesson12_multisource" ]] || build_app
  mapfile -t URIS < <(find "$VID_DIR" -maxdepth 1 -type f \( -name '*.mp4' -o -name '*.mkv' -o -name '*.mov' \) | sort | sed 's|^|file://|' | head -n 4)
  if [[ "${#URIS[@]}" -lt 2 ]]; then
    echo "[ERROR] Put at least 2 videos inside $VID_DIR/"
    exit 1
  fi

  rm -f "$OUT_MP4" "$OUT_JSONL"
  echo "=== [Lesson 12] Running ${#URIS[@]} camera streams ==="
  ./lesson12_multisource "$PGIE_CFG" "$OUT_MP4" "$OUT_JSONL" "${URIS[@]}"

  BUILT_B4="/opt/nvidia/deepstream/deepstream-9.2/samples/models/Primary_Detector/resnet18_trafficcamnet_pruned.onnx_b4_gpu0_fp16.engine"
  CACHED_B4="$LAB/resnet18_trafficcamnet_b4_fp16.engine"
  if [[ ! -f "$CACHED_B4" && -f "$BUILT_B4" ]]; then
    cp "$BUILT_B4" "$CACHED_B4"
    echo "[CACHE] Saved b4 engine -> $CACHED_B4"
  fi
  ls -lh "$OUT_MP4" "$OUT_JSONL"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson12.sh {build|run|all}"; exit 1 ;;
esac
