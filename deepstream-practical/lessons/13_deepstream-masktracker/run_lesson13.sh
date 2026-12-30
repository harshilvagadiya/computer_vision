#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-masktracker"
SAM2_TOOL="/workspace/third_party/DeepStream/tools/sam2-onnx-tensorrt"
OUT="/workspace/deepstream-practical/lessons/13_deepstream-masktracker"
DS_ROOT="/opt/nvidia/deepstream/deepstream"

case "$MODE" in
  check)
    echo "=== [Lesson 13] MaskTracker (SAM2) Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    [[ -d "$SAM2_TOOL" ]] && echo "[OK] SAM2 tool: $SAM2_TOOL" || echo "[MISSING] $SAM2_TOOL"
    ;;
  setup)
    echo "=== [Lesson 13] Installing additional deps + downloading PeopleNet v2.6.3 ==="
    cd "$DS_ROOT" && bash user_additional_install.sh
    mkdir -p "$OUT/models/PeopleNet"
    cd "$OUT/models/PeopleNet"
    wget --content-disposition "https://api.ngc.nvidia.com/v2/models/nvidia/tao/peoplenet/versions/deployable_quantized_onnx_v2.6.3/zip" -O peoplenet_v2.6.3.zip
    unzip -o peoplenet_v2.6.3.zip
    echo "=== Converting SAM2 ONNX -> TensorRT engine ==="
    cp -r "$SAM2_TOOL" "$DS_ROOT/sources/tracker_ReID/"
    export TRACKER_MODEL_DIR="$DS_ROOT/samples/models/Tracker"
    mkdir -p "$TRACKER_MODEL_DIR"
    cd "$DS_ROOT/sources/tracker_ReID/sam2-onnx-tensorrt"
    bash run.sh
    ;;
  build)
    echo "[INFO] MaskTracker runs via prebuilt deepstream-app + config (no custom C compile required)."
    ;;
  run)
    mkdir -p "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/streams"
    cp -r "$REF"/* "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/" 2>/dev/null || true
    mkdir -p "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/models"
    cp -r "$OUT/models"/* "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/models/"
    cp "$REF/../deepstream-bodypose-3d/streams/bodypose.mp4" "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/streams/" 2>/dev/null || true
    cp "$REF/../deepstream-tracker-3d/streams/Retail02_short.mp4" "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/streams/" 2>/dev/null || true
    cd "$DS_ROOT/sources/apps/sample_apps/deepstream-masktracker/configs"
    mkdir -p track_results
    # Headless safe: switch EGL sink type=2 -> fakesink type=1 (keeps sink1 MP4 file output!)
    sed -E 's/^type=2$/type=1/' deepstream_app_source1.txt > deepstream_app_headless.txt
    deepstream-app -c deepstream_app_headless.txt
    cp -f out.mp4 "$OUT/out_masktracker.mp4" 2>/dev/null || true
    cp -rf track_results "$OUT/" 2>/dev/null || true
    ls -lh "$OUT/"
    ;;
  *) echo "Usage: bash run_lesson13.sh {check|setup|build|run}"; exit 1 ;;
esac
