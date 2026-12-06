#!/usr/bin/env python3
"""Run this build's registered tests without a desktop display or hardware audio."""
import argparse
from pathlib import Path
import subprocess

from private_audio import PrivateAudio


ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Fresh directory for the test log, XML and private audio")
    parser.add_argument("--egl-vendor", type=Path, help="GLVND vendor JSON for the GPU under test")
    args = parser.parse_args()
    vendor = args.egl_vendor.resolve(strict=True) if args.egl_vendor else None
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    with PrivateAudio(output / "audio") as audio:
        env = audio.env
        for key in ("DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "LIBGL_ALWAYS_SOFTWARE"):
            env.pop(key, None)
        env["SDL_VIDEODRIVER"] = "offscreen"
        if vendor:
            env["__EGL_VENDOR_LIBRARY_FILENAMES"] = str(vendor)
        with (output / "ctest.log").open("x") as log:
            result = subprocess.run(
                ["ctest", "--test-dir", str(ROOT / "build"), "--no-tests=error",
                 "--output-on-failure", "--output-junit", str(output / "results.xml")],
                env=env, stdout=log, stderr=subprocess.STDOUT,
            )
    print(f"CTest exit {result.returncode}. Log at {output / 'ctest.log'}")
    if not audio.summary["cleanup"]["passed"]:
        raise RuntimeError("Private audio cleanup failed")
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
