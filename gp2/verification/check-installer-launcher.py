#!/usr/bin/env python3
"""Exercise the shared Linux launcher using disposable installation layouts."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def check(wrapper, folder):
    commands = ("gpolice-editor", "gpolice-woj", "gpolice-play")
    for name in commands:
        shutil.copyfile(wrapper, folder / name)
        (folder / name).chmod(0o700)
    env = {"PATH": "/usr/bin:/bin", "HOME": str(folder / "home"), "SDL_AUDIODRIVER": "dummy",
           "SDL_VIDEODRIVER": "offscreen", "WOJ_CONFIG": str(folder / "config" / "test.ini"),
           "WOJ_CARD": str(folder / "cards"), "WOJ_SAVE_DIR": str(folder / "slots")}
    for key in ("CONFIG_HOME", "CACHE_HOME", "DATA_HOME", "RUNTIME_DIR", "STATE_HOME"):
        env["XDG_" + key] = str(folder / key)
    root = Path(env["XDG_DATA_HOME"]) / "gpolice-recommissioned"
    game = root / "test generation"
    marker = game / "installed.json"
    report = folder / "args.json"
    args = ["--check", "Maps/one two.gped"]
    count = 0

    def run(command, *arguments, error=None, expected=None):
        nonlocal count
        result = subprocess.run([folder / command, *arguments], cwd=folder, env=env,
                                timeout=10, capture_output=True, text=True)
        if error is not None:
            assert result.returncode == 1 and error in result.stderr, (command, result)
            assert not result.stdout and not report.exists()
        else:
            assert result.returncode == 0, (command, result)
            assert json.loads(report.read_text()) == (list(arguments) if expected is None else expected)
            report.unlink()
        count += 1

    for command in commands:
        run(command, error="Run gpolice-setup")
    for sub in ("media", "gp1/scripts", "gp2"):
        (game / sub).mkdir(parents=True)
    (root / "current").symlink_to(game.name)
    run("gpolice-woj", error="Run gpolice-setup")
    marker.write_text(json.dumps({"gp1": True, "gp2": False, "editor": False}))
    stub = 'import json, sys\nwith open("args.json", "x") as out:\n    json.dump(sys.argv[1:], out)\n'
    (game / "gp1/scripts/play_native.py").write_text(stub)
    run("gpolice-play", "--check", expected=["--config", str(root / "GPoliceNative.ini"),
                                            "--saves", str(root / "saves"), "--check"])
    for command in commands[:2]:
        run(command, *args, error="European Weapons of Justice raw disc image")
    marker.write_text(json.dumps({"gp1": True, "gp2": True, "editor": False}))
    (game / "media/Weapons of Justice.cue").touch()
    play = game / "gp2/play"
    play.write_text("#!/usr/bin/python3\n" + stub)
    play.chmod(0o700)
    run("gpolice-woj", expected=["--menu"])
    run("gpolice-woj", "--check-config")
    run("gpolice-editor", *args, error="--editor")
    marker.write_text(json.dumps({"gp1": True, "gp2": True, "editor": True}))
    run("gpolice-editor", error="--editor")
    (game / "gp2/GPed").write_text(stub)
    run("gpolice-editor", *args)
    run("gpolice-editor")
    assert not (root / "saves").exists() and not Path(env["WOJ_CONFIG"]).exists()
    print(f"{count} launcher checks passed")


if __name__ == "__main__":
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "tools/beta2/launcher"
    with tempfile.TemporaryDirectory(prefix="installer test ") as scratch:
        check(source, Path(scratch).resolve())
