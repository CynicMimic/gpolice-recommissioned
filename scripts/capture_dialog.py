#!/usr/bin/env python3
"""Capture the OEM native startup dialog on an owned Xvfb display and click Exit.

Requires an existing Xvfb binary, ImageMagick import, libX11 and libXtst.
Never connects to the user's desktop. All saves and evidence go under --output.
"""
import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import select
import shutil
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT_SHA256 = '26102bf8b21a4cea8b9a8bbe197543568d135b45aa051d421e01116b2903eb64'


def click_exit(display):
    x = ctypes.CDLL('libX11.so.6')
    xt = ctypes.CDLL('libXtst.so.6')
    x.XOpenDisplay.argtypes = [ctypes.c_char_p]
    x.XOpenDisplay.restype = ctypes.c_void_p
    x.XFlush.argtypes = [ctypes.c_void_p]
    x.XCloseDisplay.argtypes = [ctypes.c_void_p]
    xt.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
    xt.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
    connection = x.XOpenDisplay(display.encode())
    if not connection:
        raise RuntimeError('Unable to connect to the owned private display')
    try:
        # Original control 103 in the 640x480 guest picture at 2x SDL scale.
        xt.XTestFakeMotionEvent(connection, 0, 1027, 590, 0)
        x.XFlush(connection)
        time.sleep(.15)
        xt.XTestFakeButtonEvent(connection, 1, 1, 0)
        x.XFlush(connection)
        time.sleep(.15)
        xt.XTestFakeButtonEvent(connection, 1, 0, 0)
        x.XFlush(connection)
    finally:
        x.XCloseDisplay(connection)


def stop_owned(process):
    if process is not None and process.poll() is None:
        process.terminate()
        try:
            process.wait(3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('snapshot', type=Path)
    ap.add_argument('game_data', type=Path)
    ap.add_argument('--xvfb', required=True, type=Path)
    ap.add_argument('--output', required=True, type=Path, help='New directory; existing evidence is never overwritten')
    args = ap.parse_args()
    snapshot, data, xvfb, output = [p.resolve() for p in (args.snapshot, args.game_data, args.xvfb, args.output)]
    if hashlib.sha256(snapshot.read_bytes()).hexdigest() != SNAPSHOT_SHA256:
        ap.error('Snapshot does not match the preserved OEM input')
    if not data.is_dir() or not xvfb.is_file() or not os.access(xvfb, os.X_OK):
        ap.error('Game data and executable Xvfb must exist')
    importer = shutil.which('import')
    if not importer:
        ap.error('ImageMagick import is required')
    output.mkdir(parents=True, exist_ok=False)
    (output/'saves').mkdir()
    read_fd, write_fd = os.pipe()
    game = server = None
    report = {'scope': 'Original startup resource 101, classic host controls and Exit only; no gameplay, audio fidelity or host desktop acceptance',
              'backend': 'Private Xvfb X11; SDL software renderer; SDL dummy audio',
              'snapshot_sha256': SNAPSHOT_SHA256}
    try:
        with (output/'run.log').open('w') as log:
            server = subprocess.Popen([str(xvfb), '-displayfd', str(write_fd), '-screen', '0', '1280x960x24', '-nolisten', 'tcp'],
                                      pass_fds=(write_fd,), stdout=log, stderr=log)
            os.close(write_fd)
            write_fd = None
            if not select.select([read_fd], [], [], 10)[0]:
                raise RuntimeError('Private Xvfb display did not become ready')
            number = os.read(read_fd, 100).decode().strip()
            if not number.isdigit() or server.poll() is not None:
                raise RuntimeError('No valid display returned by owned Xvfb')
            display = ':' + number
            report['private_display'] = display
            env = dict(os.environ, DISPLAY=display, SDL_VIDEODRIVER='x11', SDL_RENDER_DRIVER='software',
                       SDL_AUDIODRIVER='dummy', HLE_MSGTRACE='1')
            for key in ('GP_HEADLESS', 'GP_AUTOPLAY', 'GP_TRACE'):
                env.pop(key, None)
            binary = ROOT/'build/gpolice-native'
            report['binary_sha256'] = hashlib.sha256(binary.read_bytes()).hexdigest()
            game = subprocess.Popen([str(binary), str(snapshot), str(data), str(output/'saves')],
                                    env=env, stdout=log, stderr=log)
            time.sleep(4)
            if game.poll() is not None:
                raise RuntimeError('Native program exited before the startup capture')
            subprocess.run([importer, '-display', display, '-window', 'root', str(output/'startup.png')],
                           env=env, check=True, timeout=10)
            click_exit(display)
            report['exit_status_after_click'] = game.wait(4)
            log.flush()
            trace = (output/'run.log').read_text()
            report['original_dialog_created'] = 'Original dialog resource 101 created' in trace
            report['exit_control_received_release'] = 'Button#103 <- 0202' in trace
            report['original_exit_command_received'] = bool(re.search(r'#32770#0 <- 0111 00000067 ', trace))
            assert report['exit_status_after_click'] == 0, 'Native program did not exit normally'
            assert report['original_dialog_created'] and report['exit_control_received_release'] and report['original_exit_command_received'], 'Original Exit input path not observed'
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        stop_owned(game)
        stop_owned(server)
        os.close(read_fd)
        if write_fd is not None:
            os.close(write_fd)
        (output/'result.json').write_text(json.dumps(report, indent=2) + '\n')
    print(output/'startup.png')
    print(output/'result.json')


if __name__ == '__main__':
    main()
