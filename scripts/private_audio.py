#!/usr/bin/env python3
"""Private hardware-free PipeWire/Pulse server and recorded null-sink monitor.

with PrivateAudio(run_directory) as audio:
    subprocess.run(game_command, env=audio.env, check=True)
# audio.summary and run_directory/audio-summary.json now describe captured PCM.

Only owned process groups are terminated. No command addresses the user's
audio server. --smoke exercises SDL Pulse playback with synthetic stereo PCM.
"""
from __future__ import annotations
import argparse
import array
import contextlib
import ctypes
import json
import math
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time

RATE = 44100
CHANNELS = 2
SINK = 'silent-test'


def pcm_summary(path: Path) -> dict:
    samples = nonzero = peak = 0
    channel_peak = [0, 0]
    channel_nonzero = [0, 0]
    trailing = b''
    with path.open('rb') as stream:
        while chunk := stream.read(1024 * 1024):
            chunk = trailing + chunk
            usable = len(chunk) // 4 * 4
            trailing = chunk[usable:]
            values = array.array('h')
            values.frombytes(chunk[:usable])
            if sys.byteorder != 'little':
                values.byteswap()
            samples += len(values)
            for ch in range(CHANNELS):
                lane = values[ch::CHANNELS]
                if lane:
                    channel_peak[ch] = max(channel_peak[ch], abs(min(lane)), abs(max(lane)))
                    channel_nonzero[ch] += sum(value != 0 for value in lane)
    nonzero = sum(channel_nonzero)
    peak = max(channel_peak)
    return dict(format='s16le', sample_rate=RATE, channels=CHANNELS,
                byte_count=path.stat().st_size, sample_count=samples,
                frame_count=samples // CHANNELS, seconds=samples / CHANNELS / RATE,
                nonzero_samples=nonzero, peak_abs=peak,
                channel_nonzero_samples=channel_nonzero, channel_peak_abs=channel_peak,
                trailing_bytes=len(trailing), pcm_file=str(path))


class PrivateAudio:
    """One isolated server/capture lifetime; artifact names must not exist yet.

    ``env`` is a copy of the caller's environment with private runtime/config/
    state paths and explicit Pulse socket/sink. Merge DISPLAY/XAUTHORITY changes
    into that returned copy as needed. The caller owns its game process and
    must finish it before leaving this context. Server, policy and recorder
    process groups are owned and cleaned by this class, including on failure.
    """
    def __init__(self, output: str | Path, startup_timeout: float = 8.0):
        self.output = Path(output).resolve()
        self.startup_timeout = startup_timeout
        self.summary = None
        self._processes = []
        self._streams = []
        self._runtime = None
        self._capture = None
        self._capture_stream = None
        self._active = False
        self._env = None

    @property
    def env(self) -> dict:
        if not self._active:
            raise RuntimeError('Private audio context is not ready')
        self._check_alive()
        return dict(self._env)

    def _check_alive(self):
        for name, process in self._processes:
            if name != 'monitor' and process.poll() is not None:
                raise RuntimeError(f'Private audio {name} exited: {process.returncode}')

    def _spawn(self, name: str, command: list[str], stdout=None):
        log = (self.output / f'audio-{name}.log').open('xb')
        self._streams.append(log)
        process = subprocess.Popen(command, env=self._env, stdin=subprocess.DEVNULL,
                                   stdout=log if stdout is None else stdout, stderr=log,
                                   start_new_session=True)
        self._processes.append((name, process))
        return process

    def _pactl(self, *arguments: str):
        return subprocess.run(['pactl', '--server=' + self.server, *arguments],
                              env=self._env, capture_output=True, text=True,
                              timeout=3, check=True)

    def _json(self, kind: str):
        return json.loads(self._pactl('--format=json', 'list', kind).stdout)

    @staticmethod
    def _stop_group(process):
        # The PID is the process group created by _spawn(start_new_session=True).
        # Signal the group even if its leader exited, so owned children cannot
        # survive a partial startup. Never use killall/pkill or an external PID.
        with contextlib.suppress(ProcessLookupError):
            os.killpg(process.pid, signal.SIGTERM)
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            with contextlib.suppress(ProcessLookupError):
                os.killpg(process.pid, signal.SIGKILL)
            process.wait(timeout=2)
        # dbus-run-session normally cleans its child; also reap any remaining
        # members of this owned group after the leader has terminated.
        with contextlib.suppress(ProcessLookupError):
            os.killpg(process.pid, signal.SIGKILL)

    def __enter__(self):
        try:
            for tool in ('pipewire', 'wireplumber', 'dbus-run-session', 'pactl', 'parec'):
                if not shutil.which(tool):
                    raise RuntimeError(f'Missing private audio dependency: {tool}')
            self.output.mkdir(parents=True, exist_ok=True)
            for name in ('audio-summary.json', 'audio-topology.json', 'audio-monitor.s16le',
                         'audio-pipewire.log', 'audio-policy.log', 'audio-monitor.log', 'audio-cleanup.json'):
                if (self.output / name).exists():
                    raise FileExistsError(f'Refusing to replace audio artifact: {self.output / name}')
            self._runtime = tempfile.TemporaryDirectory(prefix='gpolice-private-audio-')
            runtime = Path(self._runtime.name)
            for name in ('pulse', 'config', 'cache', 'data', 'state'):
                (runtime / name).mkdir(mode=0o700)
            self.server = 'unix:' + str(runtime / 'pulse/native')
            client = runtime / 'pulse-client.conf'
            client.write_text(f'autospawn = no\ndefault-server = {self.server}\n')
            self._env = dict(os.environ)
            for name in ('DBUS_SESSION_BUS_ADDRESS', 'PULSE_COOKIE', 'PIPEWIRE_CONFIG_DIR',
                         'PIPEWIRE_CONFIG_NAME', 'PIPEWIRE_CONFIG_PREFIX',
                         'WIREPLUMBER_CONFIG_DIR', 'WIREPLUMBER_CONFIG_NAME',
                         'WIREPLUMBER_CONFIG_PREFIX'):
                self._env.pop(name, None)
            self._env.update(XDG_RUNTIME_DIR=str(runtime), PIPEWIRE_RUNTIME_DIR=str(runtime),
                             XDG_CONFIG_HOME=str(runtime / 'config'), XDG_CACHE_HOME=str(runtime / 'cache'),
                             XDG_DATA_HOME=str(runtime / 'data'), XDG_STATE_HOME=str(runtime / 'state'),
                             PIPEWIRE_REMOTE='pipewire-0', PULSE_RUNTIME_PATH=str(runtime / 'pulse'),
                             PULSE_CLIENTCONFIG=str(client), PULSE_SERVER=self.server,
                             PULSE_SINK=SINK, PULSE_SOURCE=SINK + '.monitor',
                             SDL_AUDIODRIVER='pulseaudio',
                             GIO_USE_VFS='local', GSETTINGS_BACKEND='memory',
                             DBUS_SESSION_BUS_ADDRESS='unix:path=' + str(runtime / 'no-session-bus'),
                             DBUS_SYSTEM_BUS_ADDRESS='unix:path=' + str(runtime / 'no-system-bus'))
            config = Path(__file__).with_name('silent-pipewire.conf').resolve()
            self._spawn('pipewire', ['pipewire', '-c', str(config)])
            deadline = time.monotonic() + self.startup_timeout
            while not (runtime / 'pipewire-0').exists():
                self._check_alive()
                if time.monotonic() >= deadline:
                    raise TimeoutError('Private PipeWire socket did not become ready')
                time.sleep(.05)
            help_text = subprocess.check_output(['wireplumber', '--help'], env=self._env, text=True)
            if '--profile' in help_text:
                policy_args = ['--profile', 'policy']
            else:
                # WirePlumber 0.4 splits default-node metadata from its linking policy.
                # Add only those modules to the policy-only configuration.
                policy_args = ['--config-file', 'policy.conf']
                policy_dir = runtime / 'config/wireplumber/policy.lua.d'
                policy_dir.mkdir(parents=True)
                (policy_dir / '85-private-defaults.lua').write_text(
                    'load_module("metadata")\nload_module("default-nodes")\n')
            self._spawn('policy', ['dbus-run-session', '--', 'wireplumber', *policy_args])
            while True:
                self._check_alive()
                try:
                    sinks, sources = self._json('sinks'), self._json('sources')
                    if sinks and sources:
                        break
                except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
                    pass
                if time.monotonic() >= deadline:
                    raise TimeoutError('Private Pulse sink did not become ready')
                time.sleep(.05)
            if [x['name'] for x in sinks] != [SINK] or [x['name'] for x in sources] != [SINK + '.monitor']:
                raise RuntimeError('Private audio topology contains an unexpected sink/source')
            # The null node can appear before WirePlumber has installed its
            # default-device metadata. Wait for that policy startup separately.
            while True:
                self._check_alive()
                try:
                    self._pactl('set-default-sink', SINK)
                    self._pactl('set-default-source', SINK + '.monitor')
                    self._pactl('set-sink-volume', SINK, '100%')
                    self._pactl('set-sink-mute', SINK, '0')
                    break
                except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
                    if time.monotonic() >= deadline:
                        raise
                    time.sleep(.05)
            topology = dict(server=self.server, policy_args=policy_args, sink=SINK, source=SINK + '.monitor',
                            sinks=sinks, sources=sources, info=self._pactl('info').stdout,
                            owned_process_groups=[p.pid for _, p in self._processes])
            (self.output / 'audio-topology.json').write_text(json.dumps(topology, indent=2) + '\n')
            self.pcm_path = self.output / 'audio-monitor.s16le'
            self._capture_stream = self.pcm_path.open('xb')
            self._capture = self._spawn('monitor', ['parec', '--server=' + self.server,
                '--device=' + SINK + '.monitor', '--client-name=gpolice-private-monitor',
                '--stream-name=gpolice-private-monitor', '--raw', '--format=s16le',
                '--rate=' + str(RATE), '--channels=2', '--latency-msec=20'], stdout=self._capture_stream)
            while True:
                self._check_alive()
                if self._capture.poll() is not None:
                    raise RuntimeError('Private monitor recorder exited before capture')
                outputs = self._json('source-outputs')
                if len(outputs) == 1 and outputs[0]['source'] == sources[0]['index']:
                    break
                if time.monotonic() >= deadline:
                    raise TimeoutError('Private sink monitor did not connect')
                time.sleep(.05)
            self._active = True
            return self
        except BaseException:
            self._cleanup()
            raise

    def finish_capture(self) -> dict:
        """Stop recording and return/write final PCM statistics; idempotent."""
        if self.summary is not None:
            return self.summary
        if self._capture is None:
            raise RuntimeError('Private monitor was not started')
        self._stop_group(self._capture)
        self._capture_stream.close()
        self.summary = pcm_summary(self.pcm_path)
        self.summary.update(server=self.server, sink=SINK, monitor=SINK + '.monitor',
                            hardware_free=True, owned_process_groups=[p.pid for _, p in self._processes])
        (self.output / 'audio-summary.json').write_text(json.dumps(self.summary, indent=2) + '\n')
        return self.summary

    def _cleanup(self):
        self._active = False
        errors = []
        for _, process in reversed(self._processes):
            try:
                self._stop_group(process)
            except Exception as error:
                errors.append(str(error))
        for stream in self._streams + ([self._capture_stream] if self._capture_stream else []):
            stream.close()
        if self._runtime is not None:
            runtime = Path(self._runtime.name)
            self._runtime.cleanup()
            remaining = []
            for _, process in self._processes:
                for attempt in range(20):
                    try:
                        os.killpg(process.pid, 0)
                    except ProcessLookupError:
                        break
                    time.sleep(.05)
                else:
                    remaining.append(process.pid)
            cleanup = dict(owned_process_groups=[p.pid for _, p in self._processes],
                           remaining_process_groups=remaining,
                           runtime_removed=not runtime.exists(),
                           passed=not remaining and not runtime.exists() and not errors)
            (self.output / 'audio-cleanup.json').write_text(json.dumps(cleanup, indent=2) + '\n')
            if self.summary is not None:
                self.summary['cleanup'] = cleanup
                (self.output / 'audio-summary.json').write_text(json.dumps(self.summary, indent=2) + '\n')
            if remaining:
                errors.append('owned process groups still present: ' + str(remaining))
        if errors:
            raise RuntimeError('Private audio cleanup failed: ' + '; '.join(errors))

    def __exit__(self, exc_type, exc_value, traceback):
        try:
            if self._capture is not None:
                self.finish_capture()
        finally:
            self._cleanup()
        return False


def _sdl_tone(server: str):
    """Child process: use the same SDL Pulse route the native game will use."""
    if not server.startswith('unix:/') or os.environ.get('PULSE_SERVER') != server or os.environ.get('SDL_AUDIODRIVER') != 'pulseaudio':
        raise RuntimeError('Synthetic playback requires the explicit private Pulse environment')
    class Spec(ctypes.Structure):
        _fields_ = [('freq', ctypes.c_int), ('format', ctypes.c_uint16),
                    ('channels', ctypes.c_uint8), ('silence', ctypes.c_uint8),
                    ('samples', ctypes.c_uint16), ('padding', ctypes.c_uint16),
                    ('size', ctypes.c_uint32), ('callback', ctypes.c_void_p), ('userdata', ctypes.c_void_p)]
    sdl = ctypes.CDLL('libSDL2-2.0.so.0')
    sdl.SDL_GetError.restype = ctypes.c_char_p
    sdl.SDL_GetCurrentAudioDriver.restype = ctypes.c_char_p
    sdl.SDL_OpenAudioDevice.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.POINTER(Spec), ctypes.POINTER(Spec), ctypes.c_int]
    sdl.SDL_OpenAudioDevice.restype = ctypes.c_uint32
    sdl.SDL_QueueAudio.argtypes = [ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32]
    sdl.SDL_GetQueuedAudioSize.restype = ctypes.c_uint32
    if sdl.SDL_InitSubSystem(0x10):
        raise RuntimeError(sdl.SDL_GetError().decode())
    device = 0
    try:
        want = Spec(freq=RATE, format=0x8010, channels=2, samples=512)
        have = Spec()
        device = sdl.SDL_OpenAudioDevice(None, 0, ctypes.byref(want), ctypes.byref(have), 0)
        if not device:
            raise RuntimeError(sdl.SDL_GetError().decode())
        assert sdl.SDL_GetCurrentAudioDriver() == b'pulseaudio'
        pcm = array.array('h')
        for frame in range(RATE):
            pcm.extend((int(6000 * math.sin(2 * math.pi * 440 * frame / RATE)),
                        int(3000 * math.sin(2 * math.pi * 880 * frame / RATE))))
        if sys.byteorder != 'little':
            pcm.byteswap()
        data = ctypes.create_string_buffer(pcm.tobytes())
        if sdl.SDL_QueueAudio(device, data, len(pcm) * 2):
            raise RuntimeError(sdl.SDL_GetError().decode())
        sdl.SDL_PauseAudioDevice(device, 0)
        deadline = time.monotonic() + 5
        while sdl.SDL_GetQueuedAudioSize(device):
            if time.monotonic() > deadline:
                raise TimeoutError('Synthetic SDL audio did not drain')
            sdl.SDL_Delay(10)
        sdl.SDL_Delay(150)
    finally:
        if device:
            sdl.SDL_CloseAudioDevice(device)
        sdl.SDL_QuitSubSystem(0x10)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--smoke', type=Path)
    parser.add_argument('--sdl-tone-server', help=argparse.SUPPRESS)
    args = parser.parse_args()
    if args.sdl_tone_server:
        _sdl_tone(args.sdl_tone_server)
        return
    if not args.smoke:
        parser.error('--smoke OUTPUT_DIRECTORY is required')
    with PrivateAudio(args.smoke) as audio:
        subprocess.run([sys.executable, str(Path(__file__).resolve()), '--sdl-tone-server', audio.server],
                       env=audio.env, check=True, timeout=10)
        time.sleep(.15)
    assert audio.summary['nonzero_samples'] > 40000 and audio.summary['trailing_bytes'] == 0
    assert audio.summary['cleanup']['passed']
    assert 5000 <= audio.summary['channel_peak_abs'][0] <= 7000
    assert 2500 <= audio.summary['channel_peak_abs'][1] <= 3500
    print(json.dumps(audio.summary, indent=2))


if __name__ == '__main__':
    main()
