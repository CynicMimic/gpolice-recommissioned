#!/usr/bin/env python3
"""Register GPed and the standalone sequel in the current user's Applications menu."""
import argparse
import os
from pathlib import Path
import shutil
import sys
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def quoted_exec(path):
    text = str(path).replace("%", "%%")
    for c in ("\\", '"', "`", "$"):
        text = text.replace(c, "\\" + c)
    return '"' + text.replace("\\", "\\\\") + '"'


def install(data_home, app):
    editor = app == "gped"
    maps = app == "maps"
    if editor or maps:
        sys.path[:0] = [str(ROOT/"editor"),str(ROOT)]
        from custom_maps import require_games
        try:
            require_games(editor=editor)
        except (ValueError,OSError) as exc:
            raise SystemExit(str(exc)) from None
    app_id = "gped" if editor else "gpolice-maps" if maps else "gpolice-woj"
    launcher = ROOT / ("GPed" if editor or maps else "play")
    if not editor and not maps and not (ROOT / "build/woj-native-mission").is_file():
        raise SystemExit("Build the native sequel first: ./build.sh --native (or select --app gped)")
    if not launcher.is_file():
        raise SystemExit(f"Missing launcher: {launcher}")
    icon = ROOT / "assets/icons" / ("gped.png" if maps else f"{app_id}.png")
    if not icon.is_file():
        raise SystemExit(f"Missing icon: {icon}")
    apps = data_home / "applications"
    icons = data_home / "icons/hicolor/256x256/apps"
    apps.mkdir(parents=True, exist_ok=True)
    icons.mkdir(parents=True, exist_ok=True)
    name = "GPed" if editor else "G-Police Custom Maps" if maps else "G-Police 2: Weapons of Justice"
    comment = ("Create and playtest G-Police and Weapons of Justice maps" if editor
               else "Play custom G-Police maps" if maps else "Play the standalone native Weapons of Justice sequel")
    icon_field = str(icons / icon.name).replace("\\", "\\\\") if editor or maps else app_id
    entry = "\n".join([
        "[Desktop Entry]", "Type=Application", "Version=1.0", f"Name={name}",
        *(["GenericName=G-Police Map Editor"] if editor else []), f"Comment={comment}",
        f"Exec=/usr/bin/python3 {quoted_exec(launcher)} " + ("%f" if editor else "--maps %f" if maps else "--native"),
        "TryExec=/usr/bin/python3", f"Icon={icon_field}", "Terminal=false",
        "StartupNotify=false", f"StartupWMClass={app_id}",
        "Categories=Game;" if editor else "Categories=Game;Simulation;",
        "Keywords=G-Police;Weapons of Justice;Map Editor;Level Editor;" if editor
        else "Keywords=G-Police;GP2;Weapons of Justice;Recommissioned;", "",
    ])
    destination = apps / f"{app_id}.desktop"
    with tempfile.TemporaryDirectory(dir=apps) as staging:
        candidate = Path(staging) / destination.name
        candidate.write_text(entry, encoding="utf-8")
        if shutil.which("desktop-file-validate"):
            subprocess.run(["desktop-file-validate", str(candidate)], check=True)
        with tempfile.TemporaryDirectory(dir=icons) as icon_staging:
            candidate_icon = Path(icon_staging) / icon.name
            shutil.copyfile(icon, candidate_icon)
            candidate_icon.replace(icons / icon.name)
        candidate.replace(destination)
    print(destination)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-home", type=Path,
                        default=Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share"))
    parser.add_argument("--app", choices=("all", "game", "gped", "maps"), default="all")
    args = parser.parse_args()
    if not args.data_home.is_absolute():
        parser.error("--data-home / XDG_DATA_HOME must be absolute")
    for app in (("game", "maps", "gped") if args.app == "all" else (args.app,)):
        install(args.data_home, app)
    if shutil.which("update-desktop-database"):
        subprocess.run(["update-desktop-database", str(args.data_home / "applications")], check=True)


if __name__ == "__main__":
    main()
