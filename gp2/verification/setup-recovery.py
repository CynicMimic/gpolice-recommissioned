#!/usr/bin/env python3
"""Exercise shared Linux setup activation in a private tree without discs or compilation."""
import argparse
import contextlib
import errno
import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import sys
import tempfile
from unittest.mock import patch


def sha(data):
    return hashlib.sha256(data).hexdigest()


def run(source, work, fixtures):
    game = Path.cwd()
    config = work / "config/gpolice-woj/GPoliceWOJ.ini"
    data = work / "data"
    root = data / "gpolice-recommissioned"
    ini = root / "GPoliceNative.ini"
    env = {"HOME": work / "home", "XDG_DATA_HOME": data, "XDG_CONFIG_HOME": work / "config",
           "WOJ_CONFIG": config, "XDG_CACHE_HOME": work / "cache", "WOJ_CARD": work / "card",
           "SDL_AUDIODRIVER": "dummy", "SDL_VIDEODRIVER": "dummy"}
    os.environ.update({name: str(path) for name, path in env.items()})
    sys.path[:0] = [str(game), str(game.parent / "gp1/scripts"), str(game / "tools/beta2"),
                    str(game.parent / ".local/history/Beta publishing/installer"),
                    str(game.parent / "gp1/packaging")]
    spec = importlib.util.spec_from_file_location("private_setup", source)
    setup = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(setup)
    generations_pattern = f"beta{getattr(setup, 'BETA', 2)}-*"
    template = (game.parent / "gp1/config/GPoliceNative.ini").read_bytes()
    woj = (game / "config/GPoliceWOJ.ini").read_bytes()
    report = {"setup_sha256": sha(source.read_bytes()), "template_sha256": sha(template)}
    checks = report["checks"] = {}

    def prepare(version, folder, pc, pal, jobs, editor):
        target = version / "gp1/config/GPoliceNative.ini"
        target.parent.mkdir(parents=True)
        target.write_bytes(template)
        (version / "installed.json").write_text(json.dumps({"gp1": True, "gp2": bool(pal), "editor": editor}))

    def activate(both=False, fail=False):
        with patch.object(setup, "identify", return_value=(True, both)), \
             patch.object(setup, "prepare", side_effect=OSError(errno.ENOSPC, "Full") if fail else prepare), \
             patch.object(sys, "argv", ["setup.py", str(work), "--without-editor"]), \
             contextlib.redirect_stdout(io.StringIO()):
            setup.main()

    def partial(src, dest):
        Path(dest).write_bytes(Path(src).read_bytes()[:7])
        raise OSError(errno.ENOSPC, "Full")

    current = root / "current"
    with patch.object(setup.shutil, "copyfile", partial):
        try:
            activate()
        except OSError as error:
            checks["injected_enospc"] = error.errno == errno.ENOSPC
        else:
            checks["injected_enospc"] = False
    report["ini_size_after_failure"] = ini.stat().st_size if ini.exists() else None
    checks["no_partial_ini"] = not ini.exists()
    checks["no_partial_generation"] = not current.is_symlink() and not list(root.glob(generations_pattern))
    unavailable = OSError(errno.EOPNOTSUPP, "No hard links")
    other = work / "no-links"
    alternate = other / root.name
    with patch.dict(os.environ, XDG_DATA_HOME=str(other)), patch.object(setup.os, "link", side_effect=unavailable):
        try:
            activate()
        except ValueError as error:
            checks["blocked_link_explained"] = "hard links" in str(error)
        else:
            checks["blocked_link_explained"] = False
    checks["blocked_link_clean"] = not ((alternate / ini.name).exists() or
                                        (alternate / "current").is_symlink() or list(alternate.glob(generations_pattern)))
    activate()
    first = current.resolve(strict=True)
    checks["fresh_has_no_backup"] = not (first / "previous-settings").exists()
    checks["first_pc_only"] = not json.loads((first / "installed.json").read_text())["gp2"]
    report["ini_size_after_retry"] = ini.stat().st_size
    checks["retry_complete"] = ini.read_bytes() == template

    pc_save = root / "saves/sentinel"
    slots = data / "gpolice-woj/saves"
    slots.mkdir(parents=True)
    config.parent.mkdir(parents=True)
    preserved = {
        ini: template.replace(b"Fullscreen = true", b"Fullscreen = false").replace(b"Fire = KEY_F", b"Fire = KEY_T"),
        config: woj.replace(b"Fullscreen = true", b"Fullscreen = false").replace(b"Fire = KEY_F", b"Fire = KEY_T"),
        pc_save: b"PC sentinel", slots / "campaign-1.wojsave": b"GP2 sentinel",
        slots / "campaign-1.wojsave.bak": b"GP2 backup sentinel",
    }
    if fixtures:
        for file in preserved:
            if file != pc_save:
                preserved[file] = (fixtures / file.name).read_bytes()
    report["preserved_sha256"] = {file.name: sha(content) for file, content in preserved.items()}
    for file, content in preserved.items():
        file.write_bytes(content)

    def intact():
        return all(path.read_bytes() == content for path, content in preserved.items())

    try:
        activate(both=True, fail=True)
    except OSError as error:
        checks["failed_build"] = error.errno == errno.ENOSPC
    else:
        checks["failed_build"] = False
    checks["failed_upgrade_kept_previous"] = current.resolve() == first and list(root.glob(generations_pattern)) == [first]
    checks["failed_upgrade_preserved_data"] = intact()
    with patch.object(setup.shutil, "copyfile", partial):
        try:
            activate(both=True)
        except OSError as error:
            checks["blocked_snapshot_refused"] = error.errno == errno.ENOSPC
        else:
            checks["blocked_snapshot_refused"] = False
    checks["blocked_snapshot_kept_current"] = current.resolve() == first and list(root.glob(generations_pattern)) == [first] and intact()
    copy = setup.shutil.copyfile

    def partial_sequel(src, dest):
        if Path(src) == config:
            return partial(src, dest)
        return copy(src, dest)

    with patch.object(setup.shutil, "copyfile", partial_sequel):
        try:
            activate(both=True)
        except OSError as error:
            checks["blocked_sequel_snapshot_refused"] = error.errno == errno.ENOSPC
        else:
            checks["blocked_sequel_snapshot_refused"] = False
    checks["blocked_sequel_snapshot_clean"] = (current.resolve() == first and
                                                list(root.glob(generations_pattern)) == [first] and intact())
    with patch.object(setup.os, "link", side_effect=unavailable) as hardlink:
        activate(both=True)
        checks["upgrade_without_hardlinks"] = not hardlink.called
    second = current.resolve(strict=True)
    checks["upgrade_preserved_data"] = intact()
    snapshot = second / "previous-settings" / ini.name
    sequel = snapshot.parent / config.name
    checks["private_snapshot"] = snapshot.is_file() and not (snapshot.parent.stat().st_mode & 0o077)
    checks["sequel_snapshot"] = sequel.is_file() and sequel.read_bytes() == preserved[config]
    ini.write_bytes(preserved[ini].replace(b"[Graphics]\n", b"[Graphics]\nEffects = high\n"))
    checks["snapshot_independent"] = (ini.read_bytes() != preserved[ini] and
                                      snapshot.is_file() and snapshot.read_bytes() == preserved[ini])
    ini.write_bytes(preserved[ini])
    checks["upgraded_both"] = second != first and json.loads((second / "installed.json").read_text())["gp2"]
    link = root / "previous"
    link.symlink_to(first.name)
    link.replace(current)
    checks["rollback_kept_both"] = current.resolve() == first and second.is_dir()
    checks["rollback_preserved_data"] = intact()
    checks["snapshot_survives_rollback"] = (snapshot.is_file() and snapshot.read_bytes() == preserved[ini]
                                            and sequel.is_file() and sequel.read_bytes() == preserved[config])

    # Interrupt an upgrade on each side of the single rename which publishes it.
    replace = Path.replace
    for after in (False, True):
        generations = set(root.glob(generations_pattern))

        def interrupt(path, dest):
            if dest != current:
                return replace(path, dest)
            if after:
                replace(path, dest)
            raise KeyboardInterrupt()

        with patch.object(Path, "replace", interrupt):
            try:
                activate(both=True)
            except KeyboardInterrupt:
                pass
            else:
                raise RuntimeError("Missing activation interruption")
        added = set(root.glob(generations_pattern)) - generations
        if after:
            checks["late_interrupt_active_complete"] = added == {current.resolve(strict=True)} and \
                json.loads((current / "installed.json").read_text())["gp2"]
            checks["late_interrupt_preserved_previous"] = first.is_dir() and second.is_dir() and intact()
        else:
            checks["early_interrupt_preserved_previous"] = current.resolve() == first and not added and intact()

    # Optional desktop registration runs after the atomic generation switch.
    applications = data / "applications"
    applications.rmdir()
    applications.write_bytes(b"Desktop registration unavailable")
    before = current.resolve()
    errors = io.StringIO()
    try:
        with contextlib.redirect_stderr(errors):
            activate(both=True)
    except OSError:
        checks["successful_switch_reported"] = False
    else:
        checks["successful_switch_reported"] = "shortcut" in errors.getvalue().lower()
    checks["desktop_error_kept_active"] = current.resolve() != before and before.is_dir() and intact()
    checks["desktop_obstruction_preserved"] = applications.read_bytes() == b"Desktop registration unavailable"
    applications.unlink()

    # An external editor can finish saving while setup is copying the template.
    user = ini.read_bytes()
    ini.unlink()

    def simultaneous(src, dest):
        ini.write_bytes(user)
        return copy(src, dest)

    with patch.object(setup.shutil, "copyfile", simultaneous):
        activate()
    checks["concurrent_settings_preserved"] = intact()
    redirected = root / "redirected.ini"
    ini.rename(redirected)
    ini.symlink_to(redirected.name)
    activate()
    checks["valid_symlink_preserved"] = ini.is_symlink() and intact()
    ini.unlink()
    ini.symlink_to("missing.ini")
    before = current.resolve()
    try:
        activate()
    except (ValueError, OSError):
        checks["blocked_path"] = True
    else:
        checks["blocked_path"] = False
    checks["dangling_link_preserved"] = ini.is_symlink() and not ini.exists()
    checks["blocked_path_preserved_current"] = current.resolve() == before
    # No PC file is needed to preserve the sequel. A later edit to only
    # the sequel must not reach the previous copy through a hard link.
    ini.unlink()
    with patch.dict(os.environ, WOJ_CONFIG=""):
        activate(both=True)
    previous = current / "previous-settings"
    saved = previous / config.name
    checks["sequel_without_pc_file"] = (not (previous / ini.name).exists() and saved.is_file()
                                         and saved.read_bytes() == preserved[config])
    config.write_bytes(preserved[config] + b"\n; edited after upgrade\n")
    checks["only_sequel_changed"] = saved.is_file() and saved.read_bytes() == preserved[config]
    custom = work / "chosen.ini"
    custom.write_bytes(b"[Config]\nVersion = 1\n; explicit\n")
    with patch.dict(os.environ, WOJ_CONFIG=str(custom)):
        activate(both=True)
    checks["sequel_override"] = saved.is_file() and saved.read_bytes() == custom.read_bytes()
    before = config.read_bytes()
    with patch.dict(os.environ, WOJ_CONFIG=str(work / "missing.ini")):
        activate(both=True)
    checks["missing_override_no_fallback"] = not saved.exists() and config.read_bytes() == before
    fallback = work / "home/.config/gpolice-woj/GPoliceWOJ.ini"
    fallback.parent.mkdir(parents=True)
    fallback.write_bytes(b"[Config]\nVersion = 1\n; home fallback\n")
    with patch.dict(os.environ, WOJ_CONFIG="", XDG_CONFIG_HOME="relative"):
        activate(both=True)
    checks["home_fallback"] = saved.is_file() and saved.read_bytes() == fallback.read_bytes()
    activate()
    checks["pc_only_skips_sequel"] = not saved.exists() and config.read_bytes() == before
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--setup", type=Path, default=Path("tools/beta2/setup.py"))
    parser.add_argument("--fixtures", type=Path, help="private INI pair, campaign-1.wojsave and its .bak")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="setup-recovery-") as directory:
        result = run(args.setup.resolve(), Path(directory).resolve(), args.fixtures)
    print(json.dumps(result, indent=2))
    return 0 if all(result["checks"].values()) else 1


if __name__ == "__main__":
    sys.exit(main())
