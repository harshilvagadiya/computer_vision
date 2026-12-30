#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-tracker-3d-multi-view"

case "$MODE" in
  check)
    echo "=== [Lesson 16] Multi-View 3D Tracking (MV3DT + Fused BEV!) Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    ls "$REF/scripts/" 2>/dev/null || true
    ;;
  setup|run)
    echo "[NOTE] MV3DT orchestrates Kafka + MQTT + Docker container + BEV X11 viewer from the HOST machine."
    echo "Run these on your Ubuntu 24.04 higher-GPU HOST (not inside this container):"
    echo "  cd $REF"
    echo "  sudo apt install -y git-lfs && git lfs install && git lfs pull"
    echo "  ./scripts/setup_prerequisites.sh"
    echo "  xhost +"
    echo "  ./scripts/test_4cam_ds.sh"
    echo "  # Or 12-camera: ./scripts/test_12cam_ds.sh"
    echo "  # Or RT-DETR detector: DETECTOR_MODEL=RTDETR ./scripts/test_4cam_ds.sh"
    ;;
  build)
    echo "[INFO] MV3DT auto-configures deepstream-test5-app and builds TRT engines on first run (~15 min)."
    ;;
  *) echo "Usage: bash run_lesson16.sh {check|setup|build|run}"; exit 1 ;;
esac
