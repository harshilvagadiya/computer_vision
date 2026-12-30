"""Run the existing DeepStream practicals from any working directory."""
import argparse
from pathlib import Path
import shlex
import subprocess

PROJECT = Path(__file__).resolve().parent
WORKSPACE = PROJECT.parent
IMAGE = "ghcr.io/nvidia/deepstream:9.2-triton-multiarch"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["verify", "detect", "gst", "custom", *[f"{n:02}" for n in range(1, 20)]])
    parser.add_argument("argument", nargs="?", help="Lesson mode: all/build/run (or check/setup/build/run for 13-19); custom: video path relative to OpenCV")
    parser.add_argument("--dry-run", action="store_true", help="Print command without starting Docker")
    args = parser.parse_args()
    if args.target.isdigit():
        lesson = next((PROJECT / "lessons").glob(f"{args.target}_*"))
        script = lesson / f"run_lesson{args.target}.sh"
        if args.target in {"05", "07", "11"}:
            if args.argument is not None:
                parser.error("This Python/config lesson runs directly; omit the mode argument.")
            extra = []
        elif args.target in {f"{n:02}" for n in range(13, 20)}:
            mode = args.argument or "check"
            if mode not in {"check", "setup", "build", "run"}:
                parser.error("Higher-GPU lesson mode must be check, setup, build, or run.")
            extra = [mode]
        else:
            mode = args.argument or "all"
            if mode not in {"all", "build", "run"}:
                parser.error("Lesson mode must be all, build, or run.")
            extra = [mode]
        if args.target in {"08", "09", "10", *[f"{n:02}" for n in range(13, 20)]} and not (WORKSPACE / "third_party" / "DeepStream" / "src").is_dir():
            parser.error("This lesson needs the OpenCV/third_party/DeepStream source checkout. See setup/INSTALLATION.md.")
    else:
        script = PROJECT / "lab" / "run_deepstream.sh"
        extra = [args.target]
        if args.target == "custom":
            if not args.argument:
                parser.error("custom requires a video path relative to the OpenCV folder.")
            video = (WORKSPACE / args.argument).resolve()
            if not video.is_relative_to(WORKSPACE) or not video.is_file():
                parser.error("Video must be an existing file inside the OpenCV workspace.")
            extra.append(video.relative_to(WORKSPACE).as_posix())
        elif args.argument:
            parser.error("This target does not accept an extra argument.")
    cmd = ["docker", "run", "--rm", "--gpus", "all", "-e",
           "NVIDIA_DRIVER_CAPABILITIES=compute,utility,video", "-v",
           f"{WORKSPACE.as_posix()}:/workspace", IMAGE, "bash",
           "/workspace/" + script.relative_to(WORKSPACE).as_posix(), *extra]
    print(shlex.join(cmd), flush=True)
    if args.dry_run:
        return 0
    try:
        return subprocess.run(cmd, check=False).returncode
    except FileNotFoundError:
        parser.exit(1, "Docker CLI was not found. Follow setup/INSTALLATION.md.\n")


if __name__ == "__main__":
    raise SystemExit(main())
