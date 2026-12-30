#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-bodypose-3d"
OUT="/workspace/deepstream-practical/lessons/14_deepstream-bodypose-3d"
BUILD="/tmp/build_bodypose3d"

case "$MODE" in
  check)
    echo "=== [Lesson 14] BodyPose 3D (KAMA) Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    dpkg -s libeigen3-dev >/dev/null 2>&1 && echo "[OK] libeigen3-dev" || echo "[MISSING] libeigen3-dev (installed during setup)"
    ;;
  setup)
    apt-get update && apt-get install -y libeigen3-dev
    ln -sf /usr/include/eigen3/Eigen /usr/include/Eigen
    mkdir -p "$BUILD"
    cp -r "$REF"/* "$BUILD/"
    cd "$BUILD" && bash ./download_models.sh
    mkdir -p "$OUT/models" && cp -r "$BUILD/models"/* "$OUT/models/" 2>/dev/null || true
    ;;
  build)
    apt-get update && apt-get install -y libeigen3-dev >/dev/null 2>&1 || true
    ln -sf /usr/include/eigen3/Eigen /usr/include/Eigen
    mkdir -p "$BUILD"
    cp -r "$REF"/* "$BUILD/"
    cd "$BUILD/sources/nvdsinfer_custom_impl_BodyPose3DNet" && make
    cd "$BUILD/sources" && make
    ls -lh "$BUILD/sources/deepstream-pose-estimation-app"            "$BUILD/sources/nvdsinfer_custom_impl_BodyPose3DNet/libnvdsinfer_custom_impl_BodyPose3DNet.so"
    ;;
  run)
    mkdir -p "$OUT"
    APP="$BUILD/sources/deepstream-pose-estimation-app"
    [[ -x "$APP" ]] || { echo "Run setup + build first (inside persistent container or same run)."; exit 1; }
    cd "$BUILD"
    "$APP"       --input "file://$BUILD/streams/bodypose.mp4"       --output "$OUT/bodypose_3dbp.mp4"       --save-pose "$OUT/bodypose_3dbp.json"       --focal 800.0 --width 1280 --height 720 --fps
    ls -lh "$OUT/"
    ;;
  *) echo "Usage: bash run_lesson14.sh {check|setup|build|run}"; exit 1 ;;
esac
