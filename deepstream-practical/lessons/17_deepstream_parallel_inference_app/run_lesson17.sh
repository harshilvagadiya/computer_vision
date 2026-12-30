#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream_parallel_inference_app"
DS_ROOT="/opt/nvidia/deepstream/deepstream"

case "$MODE" in
  check)
    echo "=== [Lesson 17] Parallel Multiple Models (nvdsmetamux) Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    ls "$REF/tritonclient/sample/configs/apps/" 2>/dev/null || true
    ;;
  setup)
    cd "$DS_ROOT" && bash user_additional_install.sh
    echo "Ensure git-lfs models are pulled in $REF before building engines!"
    cd "$REF/tritonserver" && ./build_engine.sh
    ;;
  build)
    cd "$REF/tritonclient/sample" && source build.sh
    ;;
  run)
    cd "$REF/tritonclient/sample"
    export NVDS_ENABLE_COMPONENT_LATENCY_MEASUREMENT=1
    export NVDS_ENABLE_LATENCY_MEASUREMENT=1
    ./apps/deepstream-parallel-infer/deepstream-parallel-infer       -c configs/apps/bodypose_yolo_lpr/source4_1080p_dec_parallel_infer.yml
    ;;
  *) echo "Usage: bash run_lesson17.sh {check|setup|build|run}"; exit 1 ;;
esac
