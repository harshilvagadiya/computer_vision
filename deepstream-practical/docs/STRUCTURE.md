# Project structure and migration

```text
OpenCV/
├── third_party/DeepStream/                 # Existing upstream source checkout (Git-ignored)
├── deepstream-practical/
│   ├── README.md               # Start here; ordered lesson index
│   ├── run.py                  # Common Docker launcher
│   ├── setup/                  # Installation + host Python requirements
│   ├── notebooks/              # 00 base lab, then lessons 01–12
│   ├── lab/                    # Shared detector configs, base runner, inspection
│   ├── lessons/                # One folder per lesson: code, config, runner, results
│   └── docs/                   # Structure and troubleshooting
├── playground.ipynb            # Existing general OpenCV practicals
└── images/                     # Existing shared media
```

| Previous location relative to OpenCV | New location |
|---|---|
| `deepstream.ipynb` | `deepstream-practical/notebooks/00_detection_lab.ipynb` |
| `01_*.ipynb` … `12_*.ipynb` | `deepstream-practical/notebooks/` (same lesson filenames) |
| `deepstream_lab/` | `deepstream-practical/lab/` |
| `deepstream_lessons/` | `deepstream-practical/lessons/` |

Saved notebook outputs are preserved. Existing lesson files and any generated
artifacts travel with their folders. Runtime paths and ignore rules use the new layout.
Open notebooks at their new locations and restart old kernels before running them.

Each lesson keeps its C/C++/Python implementation, Makefile when applicable,
configuration, runner and generated results together. This matches the code-reading
and result-analysis steps in the notebooks. Shared detector configs and engines are
in `lab/`; lesson-specific outputs stay with their lesson. Generated videos, JSONL,
engines, previews and compiled binaries are ignored by Git.

The container mounts **OpenCV** at `/workspace`, so a local
`deepstream-practical/lessons/...` path becomes
`/workspace/deepstream-practical/lessons/...`. The separate upstream checkout remains
available at `/workspace/third_party/DeepStream`. All shell scripts run inside Linux Docker;
notebook plotting and result inspection run in the host Python environment.
