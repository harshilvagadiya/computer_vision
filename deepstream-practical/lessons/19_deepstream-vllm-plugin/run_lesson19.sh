#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-vllm-plugin"

case "$MODE" in
  check)
    echo "=== [Lesson 19] DeepStream VLLM Plugin (Cosmos-Reason2-8B) Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    echo "Required: 40 GB+ VRAM, Python 3.12+, VLLM 0.21.0, PyTorch 2.11.0, HF_TOKEN env var"
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    [[ -n "${HF_TOKEN:-}" ]] && echo "[OK] HF_TOKEN is set" || echo "[INFO] Set HF_TOKEN in env before running"
    ;;
  setup)
    cd "$REF" && chmod +x install.sh && ./install.sh
    ;;
  build)
    echo "[INFO] Python plugin — dependencies installed via ./install.sh (setup mode)."
    ;;
  run)
    if [[ -z "${HF_TOKEN:-}" ]]; then
      echo "[ERROR] Export HF_TOKEN in your shell before running (accept NVIDIA license on Hugging Face)."
      exit 1
    fi
    cd "$REF"
    python3 vllm_ds_app_kafka_publish.py       /opt/nvidia/deepstream/deepstream/samples/streams/sample_1080p_h264.mp4       --dry-run
    ;;
  *) echo "Usage: bash run_lesson19.sh {check|setup|build|run}"; exit 1 ;;
esac
