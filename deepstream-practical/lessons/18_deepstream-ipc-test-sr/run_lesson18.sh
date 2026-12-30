#!/usr/bin/env bash
set -euo pipefail
MODE="${1:-check}"
REF="/workspace/third_party/DeepStream/src/apps/reference_apps/deepstream-ipc-test-sr"
BUILD="/tmp/build_ipc_sr"

case "$MODE" in
  check)
    echo "=== [Lesson 18] IPC Zero-Copy Buffer Sharing + Super Resolution Preflight ==="
    nvidia-smi --query-gpu=name,memory.total,driver_version --format=csv,noheader
    [[ -d "$REF" ]] && echo "[OK] REF: $REF" || echo "[MISSING] $REF"
    gst-inspect-1.0 nvunixfdsink >/dev/null 2>&1 && echo "[OK] nvunixfdsink" || echo "[MISSING] nvunixfdsink"
    gst-inspect-1.0 nvunixfdsrc >/dev/null 2>&1 && echo "[OK] nvunixfdsrc" || echo "[MISSING] nvunixfdsrc"
    ;;
  setup)
    echo "Generate super_resolution.onnx (PyTorch tutorial, opset_version=18):"
    echo "  pip install onnx onnxruntime torch torchvision onnxscript"
    echo "  Follow: $REF/README.md ('Generate super resolution model')"
    echo "  Copy super_resolution.onnx* into: $REF/"
    ;;
  build)
    mkdir -p "$BUILD"
    cp -r "$REF"/* "$BUILD/"
    cd "$BUILD" && make CUDA_VER=13.2
    ls -lh "$BUILD/deepstream-ipc-test-app"
    ;;
  run)
    APP="$BUILD/deepstream-ipc-test-app"
    [[ -x "$APP" ]] || { echo "Run build first."; exit 1; }
    echo "Run server & client in TWO terminals inside the same container/IPC namespace:"
    echo "  Terminal 1 (server): IPC_SR_PERF_MODE=1 $APP server file:///opt/nvidia/deepstream/deepstream/samples/streams/sample_1080p_h264.mp4 /tmp/test1"
    echo "  Terminal 2 (client): IPC_SR_PERF_MODE=1 $APP client /tmp/test1 | grep -E 'FPS|latency'"
    ;;
  *) echo "Usage: bash run_lesson18.sh {check|setup|build|run}"; exit 1 ;;
esac
