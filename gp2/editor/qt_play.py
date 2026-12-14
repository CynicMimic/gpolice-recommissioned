"""An owned player and its private run directory. The 3D pane stays in its splitter."""

import json
from pathlib import Path
import sys
import tempfile
import time

from PySide6.QtCore import Qt, QProcess, QProcessEnvironment, QTimer, QRect
from PySide6.QtGui import QImage, QPainter
from PySide6.QtWidgets import QApplication, QWidget

from media import ROOT
from project import save, validate
from play_debug import PlayDebug


class GameSurface(QWidget):
    def __init__(self, host):
        super().__init__()
        self.host = host
        self.connection = self.window_id = self.bridge = self.frame = None
        self.held = set()
        self.setFocusPolicy(Qt.StrongFocus)
        self.setMouseTracking(True)
        self.setMinimumSize(48, 44)

    def prepare(self, env):
        if QApplication.platformName() not in ("xcb", "wayland", "wayland-egl"):
            raise RuntimeError("No embedded game backend on this platform")
        from Xlib import display

        if QApplication.platformName() == "xcb":
            self.connection = display.Display()
            env.insert("SDL_VIDEODRIVER", "x11")
        else:
            from private_display import PrivateDisplay

            self.bridge = PrivateDisplay()
            self.bridge.temp = tempfile.TemporaryDirectory(prefix="gped-display-")
            self.bridge.server = None
            self.bridge.connect_display()
            self.connection = self.bridge.display
            for key, value in self.bridge.env.items():
                env.insert(key, value)

    def attach(self, pid):
        if not self.connection or not pid:
            return
        from Xlib import X, XK, error

        if self.window_id:
            if self.bridge:
                self.capture()
            else:
                while self.connection.pending_events():
                    if self.connection.next_event().type == X.KeyPress:
                        self.host.stop()
                        break
            return
        # Only adopt a mapped client with the PID of the session worker after exec.
        root = self.connection.screen().root
        atom = self.connection.intern_atom("_NET_WM_PID")
        pending = [(root, 0)]
        while pending:
            parent, depth = pending.pop()
            try:
                children = parent.query_tree().children
            except error.XError:
                continue
            for win in children:
                try:
                    prop = win.get_full_property(atom, X.AnyPropertyType)
                    if (
                        prop is not None
                        and list(prop.value) == [pid]
                        and win.get_attributes().map_state == X.IsViewable
                    ):
                        size = win.get_geometry()
                        if size.width < 200 or size.height < 150:
                            continue
                        self.window_id = win
                        self.host.game_stack.setCurrentWidget(self)
                        if self.bridge:
                            win.configure(x=0, y=0, width=1024, height=768)
                        else:
                            container = self.connection.create_resource_object(
                                "window", int(self.winId())
                            )
                            win.change_save_set(X.SetModeInsert)
                            win.reparent(container, 0, 0)
                            win.map()
                            self.fit_client()
                            key = self.connection.keysym_to_keycode(XK.string_to_keysym("Escape"))
                            for locks in (0, X.LockMask, X.Mod2Mask, X.LockMask | X.Mod2Mask):
                                win.grab_key(
                                    key, X.ControlMask | locks, False, X.GrabModeAsync, X.GrabModeAsync
                                )
                        self.connection.sync()
                        self.setFocus()
                        if self.bridge or self.host.isActiveWindow():
                            win.set_input_focus(X.RevertToParent, X.CurrentTime)
                        self.connection.flush()
                        self.host.notice("Native playtest in 3D · Ctrl+Esc returns to editing")
                        return
                    if depth < 1:
                        pending.append((win, depth + 1))
                except error.XError:
                    continue

    def fit_client(self):
        if self.window_id and not self.bridge:
            scale = self.devicePixelRatioF()
            self.window_id.configure(
                width=max(1, round(self.width() * scale)), height=max(1, round(self.height() * scale))
            )
            self.connection.flush()

    def resizeEvent(self, event):
        self.fit_client()

    def capture(self):
        from Xlib import X, error

        try:
            geo = self.window_id.get_geometry()
            data = self.window_id.get_image(0, 0, geo.width, geo.height, X.ZPixmap, 0xFFFFFF)
            if data and len(data.data) == 4 * geo.width * geo.height:
                self.frame = QImage(
                    data.data, geo.width, geo.height, 4 * geo.width, QImage.Format_RGB32
                ).copy()
                self.update()
        except error.XError:
            pass

    def target(self):
        size = self.frame.size().scaled(self.size(), Qt.KeepAspectRatio)
        return QRect(
            (self.width() - size.width()) // 2,
            (self.height() - size.height()) // 2,
            size.width(),
            size.height(),
        )

    def paintEvent(self, event):
        with QPainter(self) as painter:
            painter.fillRect(self.rect(), Qt.black)
            if self.frame:
                painter.drawImage(self.target(), self.frame)

    def key(self, event, down):
        if self.bridge and self.window_id:
            from Xlib import X
            from Xlib.ext import xtest

            code = event.nativeScanCode() or self.connection.keysym_to_keycode(event.nativeVirtualKey())
            if 8 <= code <= 255 and not event.isAutoRepeat():
                xtest.fake_input(self.connection, X.KeyPress if down else X.KeyRelease, code)
                (self.held.add if down else self.held.discard)(code)
                self.connection.flush()

    def keyPressEvent(self, event):
        self.key(event, True)

    def keyReleaseEvent(self, event):
        self.key(event, False)

    def focusOutEvent(self, event):
        if self.held and self.connection:
            from Xlib import X
            from Xlib.ext import xtest

            for code in self.held:
                xtest.fake_input(self.connection, X.KeyRelease, code)
            self.connection.flush()
        self.held.clear()

    def mouseMoveEvent(self, event):
        if not self.frame:
            return
        from Xlib import X
        from Xlib.ext import xtest

        target = self.target()

        def axis(pos, start, length, limit):
            return max(0, min(limit - 1, int((pos - start) * limit / max(length, 1))))

        xtest.fake_input(
            self.connection,
            X.MotionNotify,
            x=axis(event.position().x(), target.x(), target.width(), self.frame.width()),
            y=axis(event.position().y(), target.y(), target.height(), self.frame.height()),
        )
        self.connection.flush()

    def button(self, event, down, code=None):
        if not self.frame:
            return
        from Xlib import X
        from Xlib.ext import xtest

        self.mouseMoveEvent(event)
        if not code:
            code = {Qt.LeftButton: 1, Qt.MiddleButton: 2, Qt.RightButton: 3}.get(event.button())
        if code:
            xtest.fake_input(self.connection, X.ButtonPress if down else X.ButtonRelease, code)
            self.connection.flush()

    def mousePressEvent(self, event):
        self.button(event, True)

    def mouseReleaseEvent(self, event):
        self.button(event, False)

    def wheelEvent(self, event):
        for down in (True, False):
            self.button(event, down, 4 if event.angleDelta().y() > 0 else 5)

    def detach(self):
        self.window_id = self.frame = None
        self.held.clear()
        if self.connection:
            self.connection.close()
            self.connection = None
        if self.bridge:
            self.bridge.stop_server()
            self.bridge.temp.cleanup()
            self.bridge = None


class Player:
    def init_player(self):
        self.process = self.session = self.debug = None
        self.surface = GameSurface(self)
        self.game_stack.addWidget(self.surface)
        self.poller = QTimer(self)
        self.poller.timeout.connect(self.poll)
        self.retry = self.stopping = False

    def play(self):
        if self.process:
            self.stop()
            return
        if not self.commit_script():
            return
        try:
            validate(self.p)
            from custom_maps import require_games

            require_games(editor=True)
            self.session = tempfile.TemporaryDirectory(prefix="gped-play-")
            self.run_dir = folder = Path(self.session.name).resolve()
            save(folder / "snapshot.gped", self.p, private=True)
            (folder / "graphics.json").write_text(json.dumps(self.graphics), encoding="utf-8")
            self.debug = PlayDebug(self.p)
            env = QProcessEnvironment.systemEnvironment()
            env.insert("GPED_PLAYTEST_STATE", str(folder / "mission-state.json"))
            self.before_play = self.layout_spec()
            self.perspective.unfocus()
            self.external = self.graphics["Editor.Window"] != "embedded"
            if not self.external:
                try:
                    self.surface.prepare(env)
                except (ImportError, OSError, RuntimeError) as err:
                    raise RuntimeError(
                        f"Embedded preview unavailable ({err}). Check python-xlib and Xvfb or choose Windowed under Graphics."
                    ) from err
                self.show_views(self.mode if "3d" in self.visible_keys() else "Single", "3d")
            self.timeout_noted = False
            self.logfile = folder / "play.log"
            proc = self.process = QProcess(self)
            proc.setProcessEnvironment(env)
            proc.setProcessChannelMode(QProcess.MergedChannels)
            proc.setStandardOutputFile(str(self.logfile))
            proc.finished.connect(self.finished)
            proc.errorOccurred.connect(self.process_error)
            self.run_started = time.monotonic()
            self.set_playing(True)
            self.notice("Building a private playtest…")
            proc.start(sys.executable, [str(ROOT / "GPed"), "--session", str(folder / "snapshot.gped")])
            self.poller.start(50 if self.surface.bridge else 150)
        except Exception as exc:
            self.finish_session()
            self.error(exc)

    def process_error(self, error):
        if self.process and error == QProcess.FailedToStart:
            message = self.process.errorString()
            self.finish_session()
            self.error(message)

    def poll(self):
        if not self.process:
            return
        pid = self.process.processId()
        if not pid:
            return
        self.debug.sample(pid, self.run_dir)
        self.update_debug()
        if not self.external:
            try:
                self.surface.attach(pid)
                if (
                    not self.surface.window_id
                    and time.monotonic() - self.run_started > 45
                    and not self.timeout_noted
                ):
                    self.timeout_noted = True
                    self.notice("Waiting for the native player window. F5 stops the build or playtest.")
            except Exception as exc:
                self.stop()
                self.error(f"Could not embed the player · {exc}")

    def stop(self):
        proc = self.process
        if proc:
            self.stopping = True
            proc.terminate()
            if not proc.waitForFinished(1800) and self.process is proc:
                proc.kill()
                proc.waitForFinished(2000)

    def restart(self):
        if self.process:
            self.retry = True
            self.stop()

    def finished(self, code, status):
        if self.debug and self.debug.game == "gp2":
            self.debug.sample(0, self.run_dir)
        problem = ""
        if not self.stopping and (code or status == QProcess.CrashExit):
            if self.logfile.exists():
                with self.logfile.open("rb") as stream:
                    stream.seek(max(0, self.logfile.stat().st_size - 4096))
                    problem = stream.read().decode(errors="replace").strip()
            problem = problem or f"Player exited with code {code}"
        self.update_debug()
        self.finish_session()
        if problem:
            self.error(problem)
        elif self.debug and self.debug.data.get("result") == 1 and self.p["version"] == 2:
            self.notice("Mission complete · " + self.p["debrief"])
        else:
            self.notice("Playtest ended · Ready to edit")
        if self.retry:
            self.retry = False
            QTimer.singleShot(0, self.play)

    def finish_session(self):
        self.poller.stop()
        self.game_stack.setCurrentWidget(self.perspective)
        self.surface.detach()
        if self.debug:
            self.debug.close()
        if self.process:
            self.process.deleteLater()
            self.process = None
        self.stopping = False
        if self.session:
            self.session.cleanup()
            self.session = None
        self.set_playing(False)
        if hasattr(self, "before_play"):
            self.apply_spec(self.before_play)
            del self.before_play
        self.views[self.active].setFocus()
