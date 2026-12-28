"""Run the disc-free check-native target with private settings and saves."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]


def check_launcher(env, scratch):
    ini = Path(env["WOJ_CONFIG"])
    original = ini.read_bytes()
    missing = scratch / "missing.ini"

    def play(*args, status=0, config=ini):
        result = subprocess.run(
            [sys.executable, "-B", ROOT / "play", *args], cwd=scratch,
            env=dict(env, WOJ_CONFIG=str(config)), capture_output=True, text=True, timeout=30)
        if result.returncode != status:
            raise RuntimeError(f"play {args} returned {result.returncode}, expected {status}\n"
                               f"{result.stdout}{result.stderr}")
        return result

    play("--check-config")
    play("--check-config", config=missing, status=2)
    play("--config", missing, "--check-config", status=2)
    play("--config", ini, "--check-config", config=missing)
    play("--config", scratch, "--check-config", status=2)
    play("--display-modes", config=missing, status=1)
    play("--reference", "--set-display", "--windowed", status=2)
    play("--legacy", "--set-display", "--windowed", status=2)
    for distance in ("1048575", "8388609", "invalid"):
        error = play("--set-display", "--unlocked-distance-units", distance, status=2).stderr
        if "1048576 to 8388608" not in error or len(error) > 8192:
            raise RuntimeError("Expected a compact range error for --unlocked-distance-units")
    if missing.exists() or ini.read_bytes() != original:
        raise RuntimeError("A check or rejected command wrote a configuration file")

    other = scratch / "alternative settings.ini"
    other.write_bytes(original)
    play("--config", other, "--set-display", "--windowed", "--resolution", "800x600",
         "--shadows", "0", "--phosphor-intensity", "0", "--unlocked-distance-units", "1048576")
    saved = other.read_text().splitlines()
    for line in ("Fullscreen = false", "Width = 800", "Height = 600", "Setting = 0",
                 "PhosphorIntensity = 0", "UnlockedDistanceUnits = 1048576"):
        if line not in saved:
            raise RuntimeError(f"Missing saved setting {line}")
    play("--check-config", config=other)
    if ini.read_bytes() != original or (Path(env["XDG_CONFIG_HOME"]) / "gpolice-woj").exists():
        raise RuntimeError("Settings escaped the selected file")
    print("Launcher and configuration checks passed")


def main(player, checks):
    with TemporaryDirectory(prefix="woj-check-") as temp:
        scratch = Path(temp).resolve()
        env = {key: os.environ[key] for key in ("PATH", "LD_LIBRARY_PATH") if key in os.environ}
        for key in ("HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME",
                    "XDG_STATE_HOME", "XDG_RUNTIME_DIR", "WOJ_SAVE_DIR", "TMPDIR"):
            path = scratch / key
            path.mkdir(mode=0o700)
            env[key] = str(path)
        ini = scratch / "GPoliceWOJ.ini"
        ini.write_bytes((ROOT / "config/GPoliceWOJ.ini").read_bytes())
        env.update(WOJ_NATIVE_BINARY=str(player), WOJ_CONFIG=str(ini),
                   SDL_VIDEODRIVER="offscreen", SDL_AUDIODRIVER="dummy", LIBGL_ALWAYS_SOFTWARE="1")
        args = {
            "woj-display-check": [scratch / "display"],
            "woj-presentation-check": [scratch / "presentation"],
            "woj-surface-marks-check": ["--golden", ROOT.parent / "shared/marks-golden.txt"],
        }
        for check in checks:
            subprocess.run([player.with_name(check), *args.get(check, [])],
                           env=env, cwd=scratch, timeout=90, check=True)
        check_launcher(env, scratch)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit("Use cmake --build BUILD_DIR --target check-native")
    main(Path(sys.argv[1]).resolve(), sys.argv[2:])
