#!/usr/bin/env bash
set -euo pipefail

MODE="${1:-all}"
DIR="/workspace/deepstream-practical/lessons/08_runtime_source_add_delete"
SRC_DIR="/workspace/third_party/DeepStream/src/apps/reference_apps/runtime_source_add_delete"
LAB="/workspace/deepstream-practical/lab"
BIN="$DIR/rt_src_add_del"
URI="file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_720p.mp4"

build_app() {
  echo "=== [Lesson 08] Compiling runtime_source_add_delete ==="
  mkdir -p /tmp/build_l08
  cp "$SRC_DIR/deepstream_test_rt_src_add_del.c" /tmp/build_l08/
  # Adjust mux/tiler resolution to 1280x720 for 4 GB GTX 1650 smoothness
  sed -i 's/MUXER_OUTPUT_WIDTH 1920/MUXER_OUTPUT_WIDTH 1280/' /tmp/build_l08/deepstream_test_rt_src_add_del.c
  sed -i 's/MUXER_OUTPUT_HEIGHT 1080/MUXER_OUTPUT_HEIGHT 720/' /tmp/build_l08/deepstream_test_rt_src_add_del.c
  cc -O2 -I/opt/nvidia/deepstream/deepstream-9.2/sources/includes \
     -I/workspace/third_party/DeepStream/includes \
     -I/usr/local/cuda-13.2/include \
     $(pkg-config --cflags gstreamer-1.0) \
     /tmp/build_l08/deepstream_test_rt_src_add_del.c \
     -o "$BIN" \
     $(pkg-config --libs gstreamer-1.0) \
     -L/opt/nvidia/deepstream/deepstream-9.2/lib -lnvdsgst_helper -lnvdsgst_meta -lnvds_meta -lm \
     -L/usr/local/cuda-13.2/lib64 -lcudart -lcuda \
     -Wl,-rpath,/opt/nvidia/deepstream/deepstream-9.2/lib
  ls -lh "$BIN"
}

run_app() {
  [[ -x "$BIN" ]] || build_app
  cd "$DIR"
  # Copy SGIE/tracker configs expected in CWD by NVIDIA's reference app
  cp -n "$SRC_DIR/dstest_sgie1_config.txt" "$DIR/" || true
  cp -n "$SRC_DIR/dstest_sgie2_config.txt" "$DIR/" || true
  cp -n "$SRC_DIR/dstest_tracker_config.txt" "$DIR/" || true
  cp -n "$SRC_DIR/tracker_config.yml" "$DIR/" || true
  rm -f "$DIR/test.mkv"
  echo "=== [Lesson 08] Running runtime source add/delete (up to 4 streams) ==="
  "$BIN" "$URI" 0 filesink 0
  # Cache b4 engine inside /workspace for faster reruns
  BUILT_B4="/opt/nvidia/deepstream/deepstream-9.2/samples/models/Primary_Detector/resnet18_trafficcamnet_pruned.onnx_b4_gpu0_fp16.engine"
  CACHED_B4="$LAB/resnet18_trafficcamnet_b4_fp16.engine"
  [[ ! -f "$CACHED_B4" && -f "$BUILT_B4" ]] && cp "$BUILT_B4" "$CACHED_B4" && echo "[CACHE] Saved b4 engine"
  ls -lh "$DIR/test.mkv"
}

case "$MODE" in
  build) build_app ;;
  run)   run_app ;;
  all)   build_app && run_app ;;
  *) echo "Usage: bash run_lesson08.sh {build|run|all}"; exit 1 ;;
esac
