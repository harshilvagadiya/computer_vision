# External source code

`DeepStream/` is the existing NVIDIA checkout, moved intact with its Git metadata
and local untracked files. Our learning notebooks and runners are maintained in
[deepstream-practical](../deepstream-practical/README.md).

The checkout is ignored by the outer OpenCV Git repository. Cloning source code
is separate from installing the DeepStream SDK image. Lessons 08?10 read this
checkout through `/workspace/third_party/DeepStream` inside Docker.
