#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-tracker-3d"
OUT="/workspace/deepstream-practical/lessons/15_deepstream-tracker-3d"
DS_ROOT="/opt/nvidia/deepstream/deepstream"

case "$MODE" in
  check)
    echo "=== [Lesson 15] Single-View 3D Tracking (SV3DT) Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    ;;
  setup)
    cd "$DS_ROOT" && bash user_additional_install.sh
    mkdir -p "$OUT/models/PeopleNet" "$DS_ROOT/samples/models/Tracker"
    cd "$OUT/models/PeopleNet"
    wget --content-disposition "https://api.ngc.nvidia.com/v2/models/nvidia/tao/peoplenet/versions/deployable_quantized_onnx_v2.6.3/zip" -O peoplenet_v2.6.3.zip
    unzip -o peoplenet_v2.6.3.zip
    wget "https://api.ngc.nvidia.com/v2/models/nvidia/tao/reidentificationnet/versions/deployable_v1.0/files/resnet50_market1501.etlt" -P "$DS_ROOT/samples/models/Tracker"
    wget "https://api.ngc.nvidia.com/v2/models/nvidia/tao/bodypose3dnet/versions/deployable_accuracy_onnx_1.0/files/bodypose3dnet_accuracy.onnx" -P "$DS_ROOT/samples/models/Tracker"
    ;;
  build)
    echo "[INFO] SV3DT runs via prebuilt deepstream-app + config (no custom C compile required)."
    ;;
  run)
    APP_DIR="$DS_ROOT/sources/apps/sample_apps/deepstream-tracker-3d"
    mkdir -p "$APP_DIR/models"
    cp -r "$REF"/* "$APP_DIR/" 2>/dev/null || true
    cp -r "$OUT/models"/* "$APP_DIR/models/"
    cd "$APP_DIR/configs"
    mkdir -p track_results
    # Headless safe: switch EGL sink type=2 -> fakesink type=1
    sed -E 's/^type=2$/type=1/' deepstream_app_source1_3d_tracking.txt > deepstream_app_3d_headless.txt
    deepstream-app -c deepstream_app_3d_headless.txt
    cp -f out.mp4 "$OUT/out_sv3dt.mp4" 2>/dev/null || true
    cp -f track_dump_0.txt "$OUT/" 2>/dev/null || true
    cp -rf track_results "$OUT/" 2>/dev/null || true
    ls -lh "$OUT/"
    ;;
  *) echo "Usage: bash run_lesson15.sh {check|setup|build|run}"; exit 1 ;;
esac
