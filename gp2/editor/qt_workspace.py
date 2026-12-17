"""Retained 3D/plan/side/front panes, the fixed six-tool rail and local Qt dock layouts."""

import json
from pathlib import Path

from PySide6.QtCore import Qt, QSettings, QSize, QByteArray
from PySide6.QtGui import QIcon, QPixmap
from PySide6.QtWidgets import (
    QApplication,
    QDockWidget,
    QHBoxLayout,
    QInputDialog,
    QLabel,
    QLineEdit,
    QListWidget,
    QMainWindow,
    QSplitter,
    QStackedWidget,
    QTabBar,
    QToolBar,
    QToolButton,
    QVBoxLayout,
    QWidget,
    QKeySequenceEdit,
)

from authoring import VIEWS, TOOLS
from libraries import xdg
from qt_common import button, combo, column, scroll, Form
from qt_views import Plan, Elevation, Perspective, raster
from tool_icons import draw_tool
import view_units


class Status(QLabel):
    def set_text(self, value):
        self.setText(value)


class Mode(QToolButton):
    def get_active(self):
        return self.isChecked()


class Workspace:
    def build_shell(self):
        base = xdg("XDG_CONFIG_HOME", ".config") / "gped"
        self.prefs = QSettings(str(base / "qt-workspace.ini"), QSettings.IniFormat)
        self.system_font = QApplication.font()
        self.setMinimumSize(520, 375)
        self.setDockOptions(
            QMainWindow.AllowTabbedDocks | QMainWindow.AllowNestedDocks | QMainWindow.GroupedDragging
        )
        self.docks = {}
        self.commands = {}
        self.hidden_panels = []
        self.active = "plan"
        self.mode = self.previous = "Four"
        self.last_splits = [[500, 500] for _ in range(3)]
        self.axis_modes = dict.fromkeys(VIEWS, 0)
        self.coords = Status()
        self.statusBar().addPermanentWidget(self.coords)
        self.central = QWidget()
        self.setCentralWidget(self.central)
        main = QHBoxLayout(self.central)
        main.setContentsMargins(2, 2, 2, 2)
        main.setSpacing(3)
        rail, buttons = column()
        buttons.setContentsMargins(1, 1, 1, 1)
        self.tools = {}
        for i, name in enumerate(TOOLS):
            if i % 2 == 0:
                pair = QHBoxLayout()
                pair.setSpacing(2)
                buttons.addLayout(pair)
            item = QToolButton()
            item.setCheckable(True)
            item.setToolButtonStyle(Qt.ToolButtonTextUnderIcon)
            item.setText(name)
            item.setToolTip(name)
            item.setAccessibleName(name)
            pix = raster(28, 24, 2, lambda cr: draw_tool(cr, name, 28, 24, (0.59, 0.81, 1, 1)))
            item.setIcon(QIcon(QPixmap.fromImage(pix)))
            item.setIconSize(QSize(28, 24))
            item.clicked.connect(lambda checked=False, n=name: self.set_tool(n))
            pair.addWidget(item)
            self.tools[name] = item
        buttons.addWidget(QLabel("Views"))
        self.mode_buttons = {}
        for mode in ("Single", "Pair", "Four"):
            b = button(mode, lambda name=mode: self.show_views(name, self.active))
            b.setCheckable(True)
            buttons.addWidget(b)
            self.mode_buttons[mode] = b
        buttons.addWidget(button("Fit", self.fit))
        buttons.addWidget(button("Frame", self.focus))
        buttons.addStretch()
        self.rail = scroll(rail)
        self.rail.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        main.addWidget(self.rail)
        center = QVBoxLayout()
        main.addLayout(center, 1)
        self.tabs = QTabBar()
        self.tabs.setTabsClosable(True)
        self.tabs.setExpanding(False)
        self.tabs.setElideMode(Qt.ElideMiddle)
        center.addWidget(self.tabs)
        self.split = QSplitter(Qt.Vertical)
        self.rows = [QSplitter(Qt.Horizontal) for _ in range(2)]
        for r in self.rows:
            r.setChildrenCollapsible(False)
            self.split.addWidget(r)
        self.split.setChildrenCollapsible(False)
        for pane in [self.split, *self.rows]:
            pane.splitterMoved.connect(self.remember_splits)
        center.addWidget(self.split, 1)
        self.map = Plan(self)
        self.elevations = {"side": Elevation(self, "side"), "front": Elevation(self, "front")}
        self.perspective = Perspective(self)
        self.views = {"3d": self.perspective, "plan": self.map, **self.elevations}
        self.game_stack = QStackedWidget()
        self.game_stack.addWidget(self.perspective)
        self.frames = {}
        self.view_titles = {}
        self.depths = {}
        self.full_buttons = []
        for i, (key, name) in enumerate(VIEWS.items()):
            frame, body = column()
            frame.setObjectName("viewport")
            body.setContentsMargins(2, 2, 2, 2)
            body.setSpacing(1)
            title = button(name, lambda k=key: self.show_views(self.mode, k))
            title.setFlat(True)
            self.view_titles[key] = title
            full = button("□", lambda k=key: self.maximise(k))
            full.setToolTip("Maximise or restore " + name)
            full.setAccessibleName(full.toolTip())
            full.setFixedWidth(32)
            self.full_buttons.append(full)
            head = QHBoxLayout()
            head.addWidget(title)
            if key in self.elevations:
                depth = combo(["All depths", "± 8,192", "± 32,768", "± 131,072"])
                depth.setAccessibleName(name + " depth")
                depth.currentIndexChanged.connect(lambda idx, k=key: self.slice(k, idx))
                head.addWidget(depth)
                self.depths[key] = depth
            head.addStretch()
            head.addWidget(full)
            body.addLayout(head)
            body.addWidget(self.game_stack if key == "3d" else self.views[key], 1)
            self.frames[key] = frame
            self.rows[i // 2].addWidget(frame)
        self.axis = combo(["Move XZ", "Move X", "Move Z"])
        self.axis.setAccessibleName("Movement axes")
        self.snaps = combo(["Free", "512", "2048", "8192", "16384", "131072"], 2)
        self.snaps.currentIndexChanged.connect(self.snap_changed)
        self.snaps.setAccessibleName("Grid snapping")
        self.snaps.setMaximumWidth(125)
        self.axis.setMaximumWidth(140)
        self.grid = Mode()
        self.labels = Mode()
        self.flight_fog = Mode()
        for control, name, initial in (
            (self.grid, "Grid", True),
            (self.labels, "Labels", True),
            (self.flight_fog, "Flight fog", self.graphics["Editor.FlightFog"] == "true"),
        ):
            control.setText(name)
            control.setCheckable(True)
            control.setChecked(initial)
            control.toggled.connect(self.redraw)
        bar = QToolBar()
        bar.setMovable(False)
        for control in (
            QLabel(" Snap "),
            self.snaps,
            self.axis,
            self.grid,
            self.labels,
            self.flight_fog,
        ):
            bar.addWidget(control)
        center.addWidget(bar)
        for b in self.tools.values():
            b.setMinimumWidth(max(item.sizeHint().width() for item in self.tools.values()))
        self.toolbar = QToolBar("Commands")
        self.toolbar.setObjectName("commands")
        self.toolbar.setMovable(False)
        self.addToolBar(self.toolbar)
        self.init_player()
        self.create_panels()
        self.create_menus()
        self.tabs.currentChanged.connect(self.switch_document)
        self.tabs.tabCloseRequested.connect(self.close_document)
        self.apply_style()
        bounds = self.screen().availableGeometry()
        self.resize(min(1370, bounds.width() - 28), min(840, bounds.height() - 70))

    @property
    def axis_mode(self):
        return self.axis.currentIndex()

    def slice(self, key, index):
        view = self.views[key]
        view.slice_width = (0, 8192, 32768, 131072)[index]
        view.update()

    def snap_changed(self, index):
        self.snap = (0, 512, 2048, 8192, 16384, 131072)[index]
        self.redraw()

    def dock(self, name, panel, area=Qt.RightDockWidgetArea, opened=False):
        dock = QDockWidget(name, self)
        dock.setObjectName("panel-" + name)
        dock.setWidget(panel)
        self.addDockWidget(area, dock)
        self.docks[name] = dock
        dock.setVisible(opened)
        return dock

    def panel(self, name):
        dock = self.docks[name]
        dock.show()
        dock.raise_()
        if name == "Scene":
            self.search.setFocus()

    def toggle_panels(self):
        visible = [n for n, d in self.docks.items() if d.isVisible()]
        if visible:
            self.hidden_panels = visible
            for name in visible:
                self.docks[name].hide()
            self.views[self.active].setFocus()
        else:
            for name in self.hidden_panels or ["Scene", "Properties"]:
                self.panel(name)

    def notice(self, message):
        self.statusBar().showMessage(str(message))

    def redraw(self, *_):
        self.grid_on = self.grid.isChecked()
        self.labels_on = self.labels.isChecked()
        for view in self.views.values():
            view.update()

    def activate(self, key):
        if key != self.active:
            self.axis_modes[self.active] = self.axis_mode
            self.axis.clear()
            self.axis.addItems(
                {"side": ["Move ZY", "Move Z", "Move Y"], "front": ["Move XY", "Move X", "Move Y"]}.get(
                    key, ["Move XZ", "Move X", "Move Z"]
                )
            )
            self.axis.setCurrentIndex(self.axis_modes[key])
        self.active = key
        for n, frame in self.frames.items():
            frame.setProperty("active", key == n)
            frame.style().unpolish(frame)
            frame.style().polish(frame)
            frame.update()

    def visible_keys(self):
        if self.mode == "Four":
            return tuple(VIEWS)
        if self.mode == "Single":
            return (self.active,)
        return ("3d", "plan") if self.active in ("3d", "plan") else ("side", "front")

    def show_views(self, mode, key, focus=True):
        if mode != "Single":
            self.previous = mode
        self.mode = mode
        self.activate(key)
        keys = self.visible_keys()
        for k, f in self.frames.items():
            f.setVisible(k in keys)
        for r in self.rows:
            r.setVisible(any(r.widget(i) in [self.frames[k] for k in keys] for i in range(2)))
        for n, b in self.mode_buttons.items():
            b.setChecked(n == mode)
        if focus:
            self.views[key].setFocus()

    def maximise(self, key):
        self.show_views(self.previous if self.mode == "Single" else "Single", key)

    def fit(self):
        if self.active == "3d":
            self.perspective.frame(self.selected)
        else:
            self.views[self.active].fit()

    def focus(self):
        obj = self.scene.get(self.selected)
        self.perspective.frame(self.selected)
        if obj:
            self.map.pending_fit = False
            self.map.cx, self.map.cz = obj["x"], obj["z"]
            self.map.zoom = max(0.003, self.map.zoom)
            for view in self.elevations.values():
                view.frame(obj)
            self.redraw()

    def remember_splits(self, *_):
        for i, pane in enumerate([self.split, *self.rows]):
            sizes = pane.sizes()
            if len(sizes) == 2 and min(sizes) > 0:
                self.last_splits[i] = sizes

    def layout_spec(self):
        self.remember_splits()
        return dict(
            mode=self.mode,
            previous=self.previous,
            active=self.active,
            splits=[sizes[:] for sizes in self.last_splits],
        )

    def apply_spec(self, spec):
        self.previous = (
            spec.get("previous", "Four") if spec.get("previous") in ("Pair", "Four") else "Four"
        )
        key = spec.get("active")
        mode = spec.get("mode")
        self.show_views(
            mode if mode in ("Four", "Single", "Pair") else "Four",
            key if key in VIEWS else "plan",
            False,
        )
        for i, (pane, sizes) in enumerate(zip([self.split, *self.rows], spec.get("splits", []))):
            if (
                isinstance(sizes, list)
                and len(sizes) == 2
                and all(type(v) is int and 0 < v < 100000 for v in sizes)
            ):
                self.last_splits[i] = sizes[:]
                pane.setSizes(sizes)

    def save_layout(self, name):
        self.prefs.setValue(name + "/docks", self.saveState(1))
        if name == "last":
            self.prefs.setValue("geometry", self.saveGeometry())
        self.prefs.setValue(name + "/panes", json.dumps(self.layout_spec()))
        self.prefs.sync()

    def restore_layout(self, name):
        geometry = self.prefs.value("geometry")
        if name == "last" and isinstance(geometry, QByteArray):
            self.restoreGeometry(geometry)
        state = self.prefs.value(name + "/docks")
        if isinstance(state, QByteArray) and self.restoreState(state, 1):
            for dock in self.docks.values():
                if dock.isFloating() and not any(
                    s.availableGeometry().intersects(dock.frameGeometry())
                    for s in QApplication.screens()
                ):
                    dock.setFloating(False)
            try:
                spec = json.loads(self.prefs.value(name + "/panes", "{}"))
                if isinstance(spec, dict):
                    self.apply_spec(spec)
            except (ValueError, TypeError, OverflowError):
                self.show_views("Four", "plan")
        else:
            self.default_layout()
            if name == "last":
                try:
                    prior = json.loads(
                        (Path(self.prefs.fileName()).parent / "workspace.json").read_text()
                    )
                    if isinstance(prior, dict):
                        splits = []
                        dividers = prior.get("dividers", {})
                        for key in ("rows", "top", "bottom"):
                            ratio = dividers.get(key) if isinstance(dividers, dict) else None
                            pct = (
                                round(1000 * ratio)
                                if type(ratio) in (int, float) and 0.05 <= ratio <= 0.95
                                else 500
                            )
                            splits.append([pct, 1000 - pct])
                        self.apply_spec(dict(prior, mode=prior.get("layout"), splits=splits))
                        if prior.get("pin_properties") is True:
                            self.panel("Properties")
                except (OSError, ValueError, TypeError, OverflowError):
                    self.default_layout()

    def default_layout(self):
        self.close_browsers()
        for name, dock in self.docks.items():
            dock.setFloating(False)
            self.addDockWidget(
                Qt.BottomDockWidgetArea
                if name in ("Problems", "Debugger", "Mission script")
                else Qt.RightDockWidgetArea,
                dock,
            )
            dock.hide()
        self.show_views("Four", "plan")
        self.last_splits = [[500, 500] for _ in range(3)]
        for splitter in (self.split, *self.rows):
            splitter.setSizes([500, 500])
        self.hidden_panels = []
        if self.width() >= 1150:
            self.panel("Properties")

    def preset(self, save):
        if save:
            name, ok = QInputDialog.getText(self, "Save workspace", "Name")
            if not ok:
                return
            name = name.strip()
            if not name or any(c in name for c in "/\\"):
                self.notice("Choose a name without slashes.")
                return
            self.save_layout("layouts/" + name)
        else:
            self.prefs.beginGroup("layouts")
            names = self.prefs.childGroups()
            self.prefs.endGroup()
            if not names:
                self.notice("Save a workspace first.")
                return
            name, ok = QInputDialog.getItem(self, "Restore workspace", "Layout", names, 0, False)
            if ok:
                self.restore_layout("layouts/" + name)

    def apply_style(self):
        mode = self.prefs.value("appearance", "Graphite")
        scale = self.prefs.value("scale", "Auto")
        font = type(self.system_font)(self.system_font)
        if scale != "Auto" and scale in ("100", "125", "150", "175", "200"):
            font.setPixelSize(round(14 * int(scale) / 100))
        QApplication.setFont(font)
        view_units.factor = max(0.8, self.fontMetrics().height() / 16)
        css = """
        QWidget#viewport { border: 2px solid palette(mid); }
        QWidget#viewport[active="true"] { border: 2px solid #429de4; }
        QToolButton,QPushButton { padding: 3px; }
        QToolButton:checked,QPushButton:checked { background:#245887; color:#ffffff; }
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox { padding: 3px; }
        QDockWidget::title { padding: 5px; }
        """
        if mode == "Graphite":
            css += """
            QWidget#viewport { border:2px solid #606b75; }
            QWidget#viewport[active="true"] { border:2px solid #68b9ff; }
            QWidget { color:#eff3f7; background-color:#44494e; selection-background-color:#245887; selection-color:white; }
            QWidget:disabled { color:#a1abb4; }
            QToolBar,QMenuBar,QStatusBar,QDockWidget::title,QTabBar::tab { background:#383d42; }
            QLineEdit,QPlainTextEdit,QListView,QTreeView,QSpinBox,QDoubleSpinBox,QComboBox { background:#2f353b; }
            QTreeView#asset-list { alternate-background-color:#383f46; }
            QTreeView#asset-list::item { padding:2px; }
            QPushButton,QToolButton,QTabBar::tab { border:1px solid #626b74; border-radius:3px; padding:4px; }
            QPushButton:hover,QToolButton:hover,QMenu::item:selected,QMenuBar::item:selected { background:#535e68; }
            QTabBar::tab:selected { background:#245887; }
            QToolButton:checked,QPushButton:checked { border:1px solid #68b9ff; background:#245887; }
            QToolButton:focus,QPushButton:focus { border:1px solid #91cbfb; }
            QSplitter::handle { background:#30363b; }
            """
        self.setStyleSheet(css)
        self.perspective.markers.setStyleSheet("background: transparent")
        width = max(b.sizeHint().width() for b in self.tools.values())
        for b in self.tools.values():
            b.setFixedWidth(width)
        self.rail.setFixedWidth(2 * width + 24)
        self.redraw()

    def appearance(self):
        d = Form(self, "Editor display", 400, 200)
        themes = ["Graphite", "System"]
        sizes = ["Auto", "100", "125", "150", "175", "200"]
        theme = d.add("Theme", combo(themes))
        theme.setCurrentText(self.prefs.value("appearance", "Graphite"))
        size = d.add("Interface scale (%)", combo(sizes))
        size.setCurrentText(self.prefs.value("scale", "Auto"))
        if d.exec():
            self.prefs.setValue("appearance", theme.currentText())
            self.prefs.setValue("scale", size.currentText())
            self.apply_style()

    def shortcut_editor(self):
        d = Form(self, "Keyboard shortcuts", 560, 580)
        entries = {
            name: d.add(name, QKeySequenceEdit(cmd.shortcut())) for name, cmd in self.commands.items()
        }
        if not d.exec():
            return
        seen = {}
        for name, edit in entries.items():
            key = edit.keySequence().toString()
            if key and key in seen:
                self.error(f"{key} is already assigned to {seen[key]}")
                return
            seen[key] = name
        for name, edit in entries.items():
            self.commands[name].setShortcut(edit.keySequence())
            self.prefs.setValue("shortcuts/" + name, edit.keySequence().toString())

    def palette(self):
        available = {name: cmd for name, cmd in self.commands.items() if cmd.isEnabled()}
        d = Form(self, "Command palette", 510, 480)
        query = d.add("", QLineEdit())
        listing = d.add("", QListWidget())

        def populate():
            listing.clear()
            listing.addItems([name for name in available if query.text().casefold() in name.casefold()])
            listing.setCurrentRow(0)

        query.textChanged.connect(populate)
        listing.itemActivated.connect(d.accept)
        populate()
        if d.exec() and listing.currentItem():
            available[listing.currentItem().text()].trigger()
