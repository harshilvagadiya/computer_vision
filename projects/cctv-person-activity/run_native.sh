#!/usr/bin/env bash
set -euo pipefail
# Model download/build and execution happen in one container; weights and engines
# are cached in the mounted workspace. No dependency on a previous /tmp build.
MODE="${1:?mode required}"
BUILD=/workspace/.cache/cctv-native/bodypose
CUDA_VER=$(nvcc --version | sed -n 's/.*release \([0-9]*\.[0-9]*\).*/\1/p')
test -n "$CUDA_VER"
if [[ "$MODE" == check ]]; then
  nvidia-smi --query-gpu=name,memory.total --format=csv,noheader
  gst-inspect-1.0 nvinfer >/dev/null
  gst-inspect-1.0 nvtracker >/dev/null
  echo "DeepStream inference/tracking plugins available; CUDA $CUDA_VER"
  exit 0
fi
if [[ ! -d /usr/include/eigen3/Eigen ]]; then
  apt-get update -qq
  apt-get install -y --no-install-recommends libeigen3-dev
fi
download() {
  local url="$1" target="$2"
  if [[ ! -s "$target" ]]; then
    mkdir -p "$(dirname "$target")"
    curl --fail --location --retry 3 "$url" -o "$target.part"
    mv "$target.part" "$target"
  fi
}
BASE=https://api.ngc.nvidia.com/v2/models/org/nvidia/team/tao
download "$BASE/peoplenet/deployable_quantized_onnx_v2.6.3/files?redirect=true&path=resnet34_peoplenet.onnx" "$BUILD/models/peoplenet_v263/resnet34_peoplenet.onnx"
download "$BASE/peoplenet/deployable_quantized_onnx_v2.6.3/files?redirect=true&path=labels.txt" "$BUILD/models/peoplenet_v263/labels.txt"
download "$BASE/bodypose3dnet/deployable_performance_onnx_v1.0/files?redirect=true&path=bodypose3dnet_performance.onnx" "$BUILD/models/bodypose3dnet/bodypose3dnet_performance.onnx"
make -C "$BUILD/sources/nvdsinfer_custom_impl_BodyPose3DNet" CUDA_VER="$CUDA_VER"
make -C "$BUILD/sources" CUDA_VER="$CUDA_VER"
if [[ "$MODE" == setup ]]; then exit 0; fi
[[ "$MODE" == run ]] || { echo "Unknown mode: $MODE"; exit 2; }
URI="${2:?input URI required}"
OUT="${3:?output directory required}"
WIDTH="${4:?width required}"
HEIGHT="${5:?height required}"
cd "$BUILD/sources"
./deepstream-pose-estimation-app --input "$URI" --output "$OUT/native_pose.mp4" \
  --save-pose "$OUT/native_pose.json" --width "$WIDTH" --height "$HEIGHT" --tracker perf --fps
