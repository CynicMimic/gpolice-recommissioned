"""GPed desktop application. All map and player operations use the shared libraries."""

from copy import deepcopy
from pathlib import Path

from PySide6.QtCore import QSignalBlocker
from PySide6.QtGui import QAction, QIcon, QKeySequence
from PySide6.QtWidgets import (
    QApplication,
    QFileDialog,
    QInputDialog,
    QMainWindow,
    QMessageBox,
    QLineEdit,
    QPlainTextEdit,
    QAbstractSpinBox,
)

import graphics, map_library, recovery
from authoring import Authoring, LAYERS, TOOLS, VIEWS
from build import linked_assets
from custom_maps import new_map, require_games, custom_folder
from media import ROOT
from project import load, save, source, validate, entities
from terrain import districts, location
from qt_workspace import Workspace
from qt_panels import Panels
from qt_dialogs import Dialogs, configure
from qt_play import Player


class Studio(Workspace, Panels, Dialogs, Player, Authoring, QMainWindow):
    def __init__(self, p, path=None):
        super().__init__()
        self.graphics = graphics.read()
        self.snap = 2048
        self.visible = dict.fromkeys(LAYERS, True)
        self.locked = dict.fromkeys(LAYERS, False)
        self.include_donors = False
        self.documents = []
        self.current = -1
        self.build_shell()
        self.add_document(p, path)
        self.restore_layout("last")
        self.set_playing(False)
        self.setAcceptDrops(True)

    def dragEnterEvent(self, event):
        if (
            not self.process
            and event.mimeData().hasUrls()
            and all(
                u.isLocalFile() and u.toLocalFile().lower().endswith(".gped")
                for u in event.mimeData().urls()
            )
        ):
            event.acceptProposedAction()

    def dropEvent(self, event):
        if self.process:
            return
        for url in event.mimeData().urls():
            path = Path(url.toLocalFile())
            if url.isLocalFile() and path.suffix.lower() == ".gped":
                self.invoke(lambda: self.add_document(load(path), path))
        event.acceptProposedAction()

    def create_menus(self):
        menus = {
            n: self.menuBar().addMenu("&" + n)
            for n in ("File", "Edit", "View", "Map", "Mission", "Tools", "Window", "Settings", "Help")
        }

        def action(menu, name, fn, key="", bar=False):
            a = QAction(name, self)
            a.setShortcut(QKeySequence(self.prefs.value("shortcuts/" + name, key)))
            a.triggered.connect(lambda checked=False: self.invoke(fn))
            self.commands[name] = a
            menus[menu].addAction(a)
            if bar:
                self.toolbar.addAction(a)
            return a

        action("File", "New", self.new, "Ctrl+N", True)
        action("File", "Open…", self.open_file, "Ctrl+O", True)
        action("File", "Custom maps…", self.library)
        action("File", "Recover…", self.recover)
        action("File", "Save", self.save_map, "Ctrl+S", True)
        action("File", "Save as…", lambda: self.save_map(True), "Ctrl+Shift+S")
        action("File", "Restore retail mission…", self.restore_retail)
        action("File", "Close map", lambda: self.close_document(self.current), "Ctrl+W")
        action("File", "Exit", self.close, "Ctrl+Q")
        self.toolbar.addSeparator()
        self.undo_action = action("Edit", "Undo", lambda: self.history_action(False), "Ctrl+Z", True)
        self.redo_action = action(
            "Edit", "Redo", lambda: self.history_action(True), "Ctrl+Shift+Z", True
        )
        action("Edit", "Duplicate", self.duplicate, "Ctrl+D")
        action("Edit", "Delete", self.delete_selection, "Delete")
        action("Edit", "Command palette…", self.palette, "Ctrl+Shift+P")
        for k, title in VIEWS.items():
            action("View", title, lambda key=k: self.show_views(self.mode, key))
        for mode in ("Single", "Pair", "Four"):
            action("View", mode, lambda m=mode: self.show_views(m, self.active))
        action("View", "Maximise or restore", lambda: self.maximise(self.active), "Space")
        action("View", "Fit active view", self.fit, "Home")
        action("View", "Next viewport", self.next_view, "Ctrl+Tab")
        action("View", "Frame selection", self.focus, "F")
        action("Map", "Domes and gates…", self.domes)
        action("Map", "Orbital sectors…", self.sectors)
        action("Map", "Import placement group…", self.import_group)
        action("Map", "Transfer material…", self.material)
        action("Mission", "Mission settings…", self.mission_settings)
        for tool in TOOLS:
            action("Tools", tool, lambda n=tool: self.set_tool(n))
        self.toolbar.addSeparator()
        for n, d in self.docks.items():
            a = d.toggleViewAction()
            menus["Window"].addAction(a)
            if n in ("Scene", "Layers", "Properties"):
                self.toolbar.addAction(a)
        menus["Assets"] = menus["Window"].addMenu("Assets")
        for name, mode in (("Scenery browser", "SHP"), ("Actor browser", "actor"),
                           ("Terrain blocks", "Block"), ("Materials", "Target")):
            action("Assets", name, lambda m=mode: self.browse(m))
        action("Window", "Hide or restore panels", self.toggle_panels, "F6")
        action("Window", "Save workspace…", lambda: self.preset(True))
        action("Window", "Restore workspace…", lambda: self.preset(False))
        action("Window", "Reset workspace", self.default_layout)
        action("Settings", "Graphics…", self.graphics_settings)
        action("Settings", "Editor display…", self.appearance)
        action("Settings", "Keyboard shortcuts…", self.shortcut_editor)
        action("Settings", "Game libraries…", lambda: configure(self))
        action(
            "Help",
            "Viewport controls",
            lambda: QMessageBox.information(
                self,
                "Viewport controls",
                "Wheel to zoom. Middle or right drag pans. Shift extends the selection. Drag in Side or Front to change altitude. "
                "Drag in 3D to look, WASD to fly, Q/E for altitude. Ctrl-drag to move, Alt-drag for height. "
                "Use the left rail for tools. F5 runs the draft. Ctrl+Esc returns to editing.",
            ),
        )
        self.toolbar.addSeparator()
        action("Mission", "Mission script", self.show_script, "", True)
        action("Mission", "Check", self.check, "F7", True)
        self.play_action = action("Mission", "Play map", self.play, "F5", True)
        action("Mission", "Restart test", self.restart)
        action("Mission", "Stop and edit", self.stop, "Ctrl+Esc")
        action("Mission", "Mission debugger", lambda: self.panel("Debugger"))

    def next_view(self):
        keys = self.visible_keys()
        if len(keys) == 1:
            keys = tuple(VIEWS)
        self.show_views(self.mode, keys[(keys.index(self.active) + 1) % len(keys)])

    def invoke(self, fn):
        try:
            fn()
        except Exception as exc:
            self.error(exc)

    def set_playing(self, running):
        permitted = {
            "Exit",
            "Play map",
            "Stop and edit",
            "Restart test",
            "Mission debugger",
            "Hide or restore panels",
        }
        for name, cmd in self.commands.items():
            cmd.setEnabled(
                name in permitted if running else name not in ("Restart test", "Stop and edit")
            )
        self.play_action.setText("Stop test" if running else "Play map")
        if running:
            self.close_browsers()
        self.tabs.setEnabled(not running)
        for widget in self.full_buttons:
            widget.setEnabled(not running)
        self.rail.setEnabled(not running)
        for name, dock in self.docks.items():
            dock.widget().setEnabled(not running or name == "Debugger")
        for view in self.views.values():
            view.setEnabled(not running)
        if not running:
            self.docks["Mission script"].widget().setEnabled(self.p["logic"] == "custom")
            self.update_commands()
        for title in self.view_titles.values():
            title.setEnabled(not running)

    def update_commands(self):
        self.commands["Restore retail mission…"].setEnabled(bool(map_library.slot(self.path)))
        self.commands["Domes and gates…"].setEnabled(bool(self.regions))
        self.commands["Orbital sectors…"].setEnabled(not self.regions and self.k.game == "gp2")
        self.undo_action.setEnabled(bool(self.history) or self.script.document().isUndoAvailable())
        self.redo_action.setEnabled(bool(self.future) or self.script.document().isRedoAvailable())

    def history_action(self, redo):
        editor = QApplication.focusWidget()
        if isinstance(editor, (QLineEdit, QPlainTextEdit)):
            (editor.redo if redo else editor.undo)()
        elif self.commit_script():
            self.undo(redo)
            self.perspective.apply_graphics()

    def delete_selection(self):
        if not isinstance(QApplication.focusWidget(), (QLineEdit, QPlainTextEdit, QAbstractSpinBox)):
            self.delete()

    def dirty(self):
        return self.p != self.saved or self.script.document().isModified()

    def title_changed(self):
        if self.current < 0:
            return
        title = self.p["title"] + (" •" if self.dirty() else "")
        self.tabs.setTabText(self.current, title)
        self.tabs.setTabToolTip(self.current, str(self.path or title))
        self.setWindowTitle(title + " — GPed")
        if not self.process:
            self.update_commands()

    def remember(self):
        if self.current < 0:
            return
        doc = self.documents[self.current]
        for key in (
            "p",
            "saved",
            "path",
            "history",
            "future",
            "recovery",
            "selection",
            "region_id",
            "debug",
        ):
            doc[key] = getattr(self, key)
        doc["draft"] = self.script.toPlainText() if self.script.document().isModified() else None
        doc["camera"] = (
            self.map.cx,
            self.map.cz,
            self.map.zoom,
            self.perspective.eye.copy(),
            self.perspective.yaw,
            self.perspective.pitch,
            [(v.centre, v.zoom, v.pending_fit) for v in self.elevations.values()],
            self.map.pending_fit,
        )

    def add_document(self, p, path=None):
        if self.process:
            return
        if path:
            path = Path(path).absolute()
            map_library.slot(path)
            for i, doc in enumerate(self.documents):
                if doc["path"] and doc["path"].resolve() == path.resolve():
                    self.tabs.setCurrentIndex(i)
                    return
        validate(p)
        obj = entities(p)["player"]
        where = location(districts(source(p), p), obj["x"], obj["z"])
        self.documents.append(
            dict(
                p=p,
                saved=deepcopy(p),
                path=path,
                history=[],
                future=[],
                recovery=recovery.Recovery(),
                selection=("player",),
                region_id=where[0] if where else 0,
                debug=None,
            )
        )
        with QSignalBlocker(self.tabs):
            i = self.tabs.addTab(p["title"])
            self.tabs.setCurrentIndex(i)
        self.switch_document(i)

    def switch_document(self, index):
        if index < 0 or index == self.current or self.process:
            return
        self.remember()
        self.current = index
        doc = self.documents[index]
        for key in (
            "p",
            "saved",
            "path",
            "history",
            "future",
            "recovery",
            "selection",
            "region_id",
            "debug",
        ):
            setattr(self, key, doc[key])
        self.k = source(self.p)
        self.asset = self.actor = self.actor_ref = None
        self.tool = "Select"
        self.place_y = 2048
        self.brush = self.turn = self.rise = self.medium = self.fine = self.over = self.over_turn = (
            self.over_height
        ) = self.paint_scale = 0
        self.problems.clear()
        self.close_browsers()
        self.donors.setVisible(self.p["version"] == 1)
        self.sync_regions(self.region_id)
        self.set_script(doc.get("draft"))
        self.refresh()
        self.set_tool("Select")
        self.perspective.apply_graphics()
        self.perspective.unfocus()
        self.perspective.pick = []
        self.perspective.markers.update()
        self.map.drag = self.map.hover = None
        if "camera" in doc:
            (
                self.map.cx,
                self.map.cz,
                self.map.zoom,
                self.perspective.eye,
                self.perspective.yaw,
                self.perspective.pitch,
                elev,
                self.map.pending_fit,
            ) = doc["camera"]
            for v, values in zip(self.elevations.values(), elev):
                v.centre, v.zoom, v.pending_fit = values
        else:
            self.map.pending_fit = True
            for view in self.elevations.values():
                view.pending_fit = True
            self.perspective.frame("player")
        self.update_debug()
        self.redraw()
        self.notice("Ready · F5 plays the current draft in 3D")

    def discard(self):
        if not self.dirty():
            return True
        result = QMessageBox.question(
            self,
            "Unsaved map",
            f"Save changes to {self.p['title']}?",
            QMessageBox.Save | QMessageBox.Discard | QMessageBox.Cancel,
            QMessageBox.Cancel,
        )
        return result == QMessageBox.Discard or (result == QMessageBox.Save and self.save_map())

    def close_document(self, index):
        if self.process:
            return
        self.tabs.setCurrentIndex(index)
        if len(self.documents) == 1:
            self.close()
            return
        if not self.discard():
            return
        self.recovery.clear()
        self.documents.pop(index)
        with QSignalBlocker(self.tabs):
            self.tabs.removeTab(index)
        self.current = -1
        self.switch_document(self.tabs.currentIndex())

    def closeEvent(self, event):
        self.retry = False
        self.stop()
        for index in range(len(self.documents)):
            self.tabs.setCurrentIndex(index)
            if not self.discard():
                event.ignore()
                return
        for doc in self.documents:
            doc["recovery"].clear()
        self.save_layout("last")
        self.close_browsers()
        self.perspective.cleanup()
        event.accept()

    def open_file(self):
        from PySide6.QtCore import QUrl

        issues = map_library.prepare()
        if issues:
            self.error(" ".join(issues))
        root = map_library.library_root()
        custom = custom_folder()
        custom.mkdir(parents=True, exist_ok=True)
        directory = custom if self.p["version"] == 2 else root
        dialog = QFileDialog(self, "Open map", str(directory), "GPed maps (*.gped)")
        dialog.setOption(QFileDialog.DontResolveSymlinks)
        dialog.setFileMode(QFileDialog.ExistingFile)
        dialog.setSidebarUrls(
            dialog.sidebarUrls() + [QUrl.fromLocalFile(str(p)) for p in (root, custom) if p.is_dir()]
        )
        if dialog.exec():
            path = Path(dialog.selectedFiles()[0])
            self.add_document(load(path), path)

    def library(self):
        from PySide6.QtWidgets import QDialogButtonBox
        from qt_common import Form, combo, button, label
        from custom_maps import describe

        folder = custom_folder()
        folder.mkdir(parents=True, exist_ok=True)
        examples = ROOT / "examples/gped"
        d = Form(self, "Custom maps", 610, 480)
        maps = d.add("Map", combo([]))
        details = label("")
        paths = []
        d.buttons.button(QDialogButtonBox.Ok).setText("Open")
        play = d.buttons.addButton("Open and play", QDialogButtonBox.ActionRole)
        play.clicked.connect(lambda: d.done(2))

        def inspect(i):
            valid = False
            try:
                if i < 0:
                    return
                p = load(paths[i])
                details.setText(p["title"] + "\n\n" + describe(p))
                valid = True
            except (ValueError, OSError, KeyError, TypeError, IndexError, RuntimeError) as exc:
                details.setText(str(exc))
            finally:
                play.setEnabled(valid)
                d.buttons.button(QDialogButtonBox.Ok).setEnabled(valid)

        def refresh():
            paths[:] = sorted(folder.glob("*.gped")) + [
                examples / n for n in ("relay-shift.gped", "outer-beacon.gped")
            ]
            maps.clear()
            maps.addItems([("Example · " if p.parent == examples else "") + p.stem for p in paths])

        maps.currentIndexChanged.connect(inspect)
        d.add("", button("Refresh", refresh))
        d.add("", details)
        refresh()
        answer = d.exec()
        if answer:
            path = paths[maps.currentIndex()]
            self.add_document(load(path), path)
            if answer == 2:
                self.play()

    def save_map(self, as_new=False):
        if not self.commit_script():
            return False
        path = self.path
        choose = as_new or not path or path.parent == ROOT / "examples/gped"
        try:
            if choose:
                folder = (
                    custom_folder() if self.p["version"] == 2 else map_library.library_root() / "Custom"
                )
                if path and not map_library.slot(path) and path.parent != ROOT / "examples/gped":
                    folder = path.parent
                folder.mkdir(parents=True, exist_ok=True)
                filename, _ = QFileDialog.getSaveFileName(
                    self, "Save map", str(folder / "untitled.gped"), "GPed maps (*.gped)"
                )
                if not filename:
                    return False
                path = Path(filename)
                if not path.suffix:
                    path = path.with_suffix(".gped")
                    if (
                        path.exists()
                        and QMessageBox.question(self, "Replace map?", path.name) != QMessageBox.Yes
                    ):
                        return False
                if any(
                    d["path"] and d["path"].resolve() == path.resolve()
                    for i, d in enumerate(self.documents)
                    if i != self.current
                ):
                    raise ValueError("That map is open in another tab.")
                if map_library.slot(path):
                    raise ValueError("Open the campaign mission and use Save to publish it.")
            if map_library.slot(path):
                map_library.publish(path, self.p, self.saved)
            else:
                save(path, self.p)
        except Exception as exc:
            self.error(exc)
            return False
        self.path = path
        self.documents[self.current]["path"] = path
        self.saved = deepcopy(self.p)
        self.recovery.clear()
        self.title_changed()
        self.notice("Saved " + path.name)
        return True

    def restore_retail(self):
        if (
            map_library.slot(self.path)
            and QMessageBox.question(
                self,
                "Restore retail mission",
                "Replace this installed mission and discard edits?",
                QMessageBox.Yes | QMessageBox.No,
                QMessageBox.No,
            )
            == QMessageBox.Yes
        ):
            p = map_library.publish(self.path, self.p, self.saved, restore=True)
            self.p = p
            self.saved = deepcopy(p)
            self.history.clear()
            self.future.clear()
            self.recovery.clear()
            self.sync_regions(0)
            self.set_script()
            self.refresh()

    def recover(self):
        choices = recovery.available()
        if not choices:
            return self.notice("No interrupted edits to recover.")
        labels = [p.parent.name for p in choices]
        name, ok = QInputDialog.getItem(self, "Recover", "Interrupted edits", labels, 0, False)
        if not ok:
            return
        path = choices[labels.index(name)]
        claim = recovery.Recovery.claim(path)
        try:
            p = load(path)
            self.add_document(p)
            self.saved = None
            self.recovery.write(p)
            self.title_changed()
            claim.clear()
        finally:
            if claim.lock:
                claim.lock.close()

    def sync_regions(self, index):
        self.regions = districts(self.k, self.p)
        self.region_id = min(index, max(0, len(self.regions) - 1))
        with QSignalBlocker(self.regions_box):
            self.regions_box.clear()
            for i, r in enumerate(self.regions):
                name = self.p["districts"][i]["name"] if "districts" in self.p else f"Dome {i + 1}"
                self.regions_box.addItem(f"{name} · {r.columns} × {r.rows}")
            if not self.regions:
                self.regions_box.addItem("Orbital space")
            self.regions_box.setCurrentIndex(self.region_id)

    def set_region(self, index):
        if index < 0:
            return
        self.region_id = index
        self.refresh()
        self.map.fit()
        for view in self.elevations.values():
            view.pending_fit = True

    def refresh(self):
        for view in self.elevations.values():
            if view.drag:
                view.cancel()
        self.rebuild_scene()
        for browser in self.browsers.values():
            if browser.scope.currentText() == "Used in map":
                browser.refresh()
        self.selection = tuple(
            k for k in self.selection if k in self.scene and self.shown(self.scene[k])
        )
        self.selected = self.selection[-1] if self.selection else None
        if not self.script.document().isModified() and (
            self.script.toPlainText() != self.p["script"]
            or self.script.isReadOnly() != (self.p["logic"] == "original")
        ):
            self.set_script()
        self.refresh_list()
        self.inspector()
        self.title_changed()
        self.redraw()

    def select(self, key):
        self.select_many([key] if key else [])

    def select_many(self, keys):
        self.selection = tuple(dict.fromkeys(k for k in keys if k in self.scene))
        self.selected = self.selection[-1] if self.selection else None
        self.refresh_list()
        self.inspector()
        self.redraw()

    def change(self, fn):
        if self.process:
            return False
        if self.script.document().isModified() and not self.commit_script():
            return False
        old = self.p
        result = super().change(fn)
        if old.get("textures") != self.p.get("textures"):
            self.perspective.apply_graphics()
        return result

    def check(self):
        self.problems.clear()
        if not self.commit_script():
            return False
        try:
            require_games(editor=True)
            validate(self.p)
            bank = linked_assets(self.p)
            self.notice(f"Check passed · {len(bank.changed)} linked resources")
            return True
        except Exception as exc:
            self.error(exc)
            return False


def main(options, path):
    app = QApplication.instance() or QApplication(["GPed"])
    app.setApplicationName("GPed")
    app.setDesktopFileName("gpolice-editor")
    icon = ROOT / "assets/icons/gped.png"
    if icon.is_file():
        app.setWindowIcon(QIcon(str(icon)))
    if options.libraries:
        configure(None)
        return
    try:
        require_games(editor=True)
        window = Studio(load(path) if path else new_map(), path)
    except (ValueError, OSError, KeyError) as exc:
        if not path and isinstance(exc, FileNotFoundError):
            configure(None, exc)
        else:
            QMessageBox.critical(None, "GPed", str(exc))
        return
    window.show()
    app.exec()
