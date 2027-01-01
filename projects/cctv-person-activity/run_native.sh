#!/usr/bin/env bash
set -euo pipefail

MODE="${1:?mode required (check|run)}"
MODEL_DIR="/workspace/.cache/cctv-native/bodypose/models/peoplenet_v263"

if [[ "$MODE" == "check" ]]; then
  nvidia-smi --query-gpu=name,memory.total --format=csv,noheader
  gst-inspect-1.0 nvinfer >/dev/null
  gst-inspect-1.0 nvtracker >/dev/null
  echo "DeepStream ready (pure Python mode, no C++ needed)."
  exit 0
fi

# Install bundled pyservicemaker wheel if not already present
if ! python3 -c "import pyservicemaker" >/dev/null 2>&1; then
  pip install --break-system-packages -q \
    /opt/nvidia/deepstream/deepstream-9.2/service-maker/python/pyservicemaker*.whl pyyaml
fi

# Download PeopleNet v2.6.3 only if missing
download() {
  local url="$1" target="$2"
  if [[ ! -s "$target" ]]; then
    mkdir -p "$(dirname "$target")"
    curl --fail --location --retry 3 "$url" -o "$target.part"
    mv "$target.part" "$target"
  fi
}
BASE="https://api.ngc.nvidia.com/v2/models/org/nvidia/team/tao/peoplenet/deployable_quantized_onnx_v2.6.3/files?redirect=true&path="
download "${BASE}resnet34_peoplenet.onnx" "$MODEL_DIR/resnet34_peoplenet.onnx"
download "${BASE}labels.txt" "$MODEL_DIR/labels.txt"

[[ "$MODE" == "run" ]] || { echo "Unknown mode: $MODE"; exit 2; }
URI="${2:?input URI required}"
OUT_CSV="${3:?output CSV path required}"
FPS="${4:?fps required}"
WIDTH="${5:?width required}"
HEIGHT="${6:?height required}"

python3 /workspace/projects/cctv-person-activity/track_deepstream.py \
  "$URI" "$OUT_CSV" "$FPS" "$WIDTH" "$HEIGHT"
