#!/usr/bin/env bash
set -euo pipefail

DIR="/workspace/deepstream-practical/lessons/07_pyservicemaker_opencv"
OUT_MP4="$DIR/out_lesson07_py.mp4"
OUT_JSONL="$DIR/detections_lesson07.jsonl"

# Check if pyservicemaker wheel is already installed; if not install bundled wheel!
if ! python3 -c "import pyservicemaker" >/dev/null 2>&1; then
  echo "=== [Lesson 07] Installing bundled pyservicemaker wheel + pyyaml ==="
  pip install --break-system-packages \
    /opt/nvidia/deepstream/deepstream-9.2/service-maker/python/pyservicemaker*.whl pyyaml
fi

rm -f "$OUT_MP4" "$OUT_JSONL"
echo "=== [Lesson 07] Running Python pyservicemaker pipeline ==="
python3 "$DIR/lesson07_pyservicemaker.py"
ls -lh "$OUT_MP4" "$OUT_JSONL"
