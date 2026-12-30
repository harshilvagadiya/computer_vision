#!/usr/bin/env bash
set -euo pipefail

DIR="/workspace/deepstream-practical/lessons/05_deepstream_test5"
CFG="$DIR/test5_config.txt"
LAB="/workspace/deepstream-practical/lab"

mkdir -p "$DIR/kitti_labels"
rm -f "$DIR/kitti_labels"/*.txt "$DIR/out_test5.mp4"

echo "=== [Lesson 05] Running prebuilt deepstream-test5-app with config ==="
echo "Config: $CFG"
deepstream-test5-app -c "$CFG"

# Cache b2 engine if built fresh
BUILT_B2="/opt/nvidia/deepstream/deepstream-9.2/samples/models/Primary_Detector/resnet18_trafficcamnet_pruned.onnx_b2_gpu0_fp16.engine"
CACHED_B2="$LAB/resnet18_trafficcamnet_b2_fp16.engine"
if [[ ! -f "$CACHED_B2" && -f "$BUILT_B2" ]]; then
  cp "$BUILT_B2" "$CACHED_B2"
  echo "[CACHE] Saved b2 engine -> $CACHED_B2"
fi

echo
echo "=== Outputs ==="
ls -lh "$DIR/out_test5.mp4"
echo "KITTI track/label files: $(ls -1 "$DIR/kitti_labels"/*.txt 2>/dev/null | wc -l)"
