#!/usr/bin/env bash
set -euo pipefail

DIR="/workspace/deepstream-practical/lessons/11_pyservicemaker_sample_apps"
if ! python3 -c "import pyservicemaker" >/dev/null 2>&1; then
  pip install --break-system-packages \
    /opt/nvidia/deepstream/deepstream-9.2/service-maker/python/pyservicemaker*.whl pyyaml
fi

rm -f "$DIR/out_lesson11_flow.mp4" "$DIR/flow_analytics.jsonl"
python3 "$DIR/lesson11_flow_api.py"
ls -lh "$DIR/flow_analytics.jsonl" "$DIR/out_lesson11_flow.mp4" 2>/dev/null || true
