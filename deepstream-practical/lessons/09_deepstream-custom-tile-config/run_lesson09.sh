#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/09_deepstream-custom-tile-config"
SRC_DIR="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-custom-tile-config"
BIN="$DIR/custom_tile_app"
V1="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"
V2="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_qHD.mp4"
V3="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_office.mp4"
V4="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"

build_app() {
  echo "=== [Lesson 09] Compiling deepstream-custom-tile-config ==="
  cc -O2 -I"$SRC_DIR" -I/usr/local/cuda-13.2/include \
     $(pkg-config --cflags gstreamer-1.0 gstreamer-video-1.0 glib-2.0) \
     "$SRC_DIR/custom_tiler_cfg.c" \
     -o "$BIN" \
     $(pkg-config --libs gstreamer-1.0 gstreamer-video-1.0 glib-2.0) \
     -lm -L/usr/local/cuda-13.2/lib64 -lcudart
  ls -lh "$BIN"
}

run_app() {
  [[ -x "$BIN" ]] || build_app
  rm -f /tmp/tile_out.mp4 "$DIR/out_custom_tile.mp4"
  echo "=== [Lesson 09] Running custom tile PiP layout (--no-display -> MP4) ==="
  "$BIN" -i "$V1" "$V2" "$V3" "$V4" --no-display
  if [[ -f /tmp/tile_out.mp4 ]]; then
    mv /tmp/tile_out.mp4 "$DIR/out_custom_tile.mp4"
  fi
  ls -lh "$DIR/out_custom_tile.mp4"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson09.sh {build|run|all}"; exit 1 ;;
esac
