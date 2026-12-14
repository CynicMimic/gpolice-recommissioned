"""Linked scene, authoring, resource, script and mission-state panels."""

import re
from PySide6.QtCore import Qt, QSignalBlocker
from PySide6.QtGui import QFontDatabase, QImage, QPixmap, QTextCursor
from PySide6.QtWidgets import (
    QAbstractItemView,
    QCheckBox,
    QFormLayout,
    QLabel,
    QLineEdit,
    QListWidget,
    QListWidgetItem,
    QPlainTextEdit,
    QWidget,
    QInputDialog,
)

from authoring import Authoring, LAYERS
from project import entities
from terrain import location
from orbital import compounds
from mission import command_menu, statement
from script_tools import index
from qt_common import button, combo, column, row, scroll, spin, label
from qt_views import raster


class Panels:
    def create_panels(self):
        panel, box = column()
        self.regions_box = combo([])
        self.regions_box.currentIndexChanged.connect(self.set_region)
        self.search = QLineEdit()
        self.search.setPlaceholderText("Object name or ID")
        self.search.textChanged.connect(self.refresh_list)
        self.scene_list = QListWidget()
        self.scene_list.setSelectionMode(QAbstractItemView.ExtendedSelection)
        self.scene_list.itemSelectionChanged.connect(self.list_selected)
        self.scene_list.itemDoubleClicked.connect(lambda *_: self.focus())
        self.donors = QCheckBox("Show kit actors and points")
        self.donors.toggled.connect(self.toggle_donors)
        self.groups = combo([])
        for w in (
            self.regions_box,
            self.search,
            self.scene_list,
            self.donors,
            row(self.groups, button("Recall group", self.recall_group)),
        ):
            box.addWidget(w)
        self.dock("Scene", panel)
        panel, box = column()
        self.eyes = {}
        for name in LAYERS:
            eye = QCheckBox(name)
            eye.setChecked(True)
            eye.toggled.connect(lambda on, n=name: self.layer_toggle(n, on, False))
            self.eyes[name] = eye
            lock = QCheckBox("Lock")
            lock.setEnabled(name != "Links")
            lock.toggled.connect(lambda on, n=name: self.layer_toggle(n, on, True))
            box.addWidget(row(eye, lock))
        box.addStretch()
        self.dock("Layers", scroll(panel))
        self.props = scroll(QWidget())
        self.props.setMinimumWidth(206)
        self.dock("Properties", self.props)
        self.asset_panel()
        self.script_panel()
        self.problems = QListWidget()
        self.problems.setWordWrap(True)
        self.problems.itemActivated.connect(self.goto_problem)
        self.problems.itemClicked.connect(self.goto_problem)
        self.dock("Problems", self.problems, Qt.BottomDockWidgetArea)
        self.trace = QListWidget()
        self.trace.itemActivated.connect(self.jump_event)
        self.dock("Debugger", self.trace, Qt.BottomDockWidgetArea)

    def layer_toggle(self, name, on, lock):
        (self.locked if lock else self.visible)[name] = on
        self.refresh()

    def toggle_donors(self, on):
        self.include_donors = on
        self.refresh()

    def refresh_list(self):
        if not hasattr(self, "scene"):
            return
        query = self.search.text().strip().casefold()
        with QSignalBlocker(self.scene_list):
            self.scene_list.clear()
            for key, obj in self.scene.items():
                if self.shown(obj) and query in (obj["name"] + " " + key).casefold():
                    item = QListWidgetItem(obj["name"], self.scene_list)
                    item.setData(Qt.UserRole, key)
                    item.setToolTip(key)
                    item.setSelected(key in self.selection)
        name = self.groups.currentText()
        self.groups.clear()
        self.groups.addItems(list(self.p.get("placement_groups", {})))
        self.groups.setCurrentText(name)

    def list_selected(self):
        self.selection = tuple(i.data(Qt.UserRole) for i in self.scene_list.selectedItems())
        self.selected = self.selection[-1] if self.selection else None
        self.inspector()
        self.redraw()

    def recall_group(self):
        members = self.p.get("placement_groups", {}).get(self.groups.currentText(), [])
        if members:
            self.reveal(members[0])
            self.select_many(members)
            self.focus()

    def reveal(self, key):
        if key not in self.scene and key in entities(self.p):
            self.donors.setChecked(True)
        if key not in self.scene:
            return
        obj = self.scene[key]
        where = location(self.regions, obj["x"], obj["z"])
        if where:
            self.regions_box.setCurrentIndex(where[0])
        self.eyes[self.layer(obj)].setChecked(True)
        self.search.clear()
        self.select(key)
        self.focus()

    def set_tool(self, name):
        if name in ("Paint", "Lamp") and not self.k.grid:
            name = "Select"
            self.notice("This tool requires city terrain.")
        self.tool = name
        for n, b in self.tools.items():
            b.setEnabled(bool(self.k.grid) or n not in ("Paint", "Lamp"))
            b.setChecked(n == name)
        self.inspector()
        self.redraw()
        if name != "Select":
            self.panel("Properties")

    def inspector(self):
        panel, box = column()
        form = QFormLayout()
        form.setRowWrapPolicy(QFormLayout.WrapLongRows)
        box.addLayout(form)

        def add(name, w):
            form.addRow(name, w)
            w.setAccessibleName(name)
            return w

        def command(name, fn):
            b = button(name, lambda: self.invoke(fn))
            box.addWidget(b)
            return b

        key = self.selected
        if self.tool == "Paint":
            scales = add("Scale", combo(["Block", "Sub-block", "Pavement"], self.paint_scale))

            def level(i):
                self.paint_scale = i
                self.inspector()
                self.map.update()

            scales.activated.connect(level)
            field = ("brush", "medium", "fine")[self.paint_scale]
            high = (self.k.block_count, self.k.grid[17] or 256, self.k.grid[19] or 256)[
                self.paint_scale
            ] - 1
            fields = [("Tile", field, 0, high), ("Quarter turns", "turn", 0, 3)]
            fields += (
                [("Height steps", "rise", -32, 31)]
                if self.paint_scale < 2
                else [
                    ("Upper code", "over", 0, 63),
                    ("Upper turns", "over_turn", 0, 3),
                    ("Upper height", "over_height", 0, 63),
                ]
            )
            preview = QLabel()

            def changed(attr, v):
                setattr(self, attr, v)
                if not self.paint_scale:
                    preview.setPixmap(self.tile(self.brush, 128).transformed(self.rotation()))
                self.map.update()

            for title, attr, low, high in fields:
                ctrl = add(title, spin(getattr(self, attr), low, high))
                ctrl.valueChanged.connect(lambda v, a=attr: changed(a, v))
            if not self.paint_scale:
                changed("brush", self.brush)
                preview.setAlignment(Qt.AlignCenter)
                box.addWidget(preview)
                command("Browse blocks…", lambda: self.browse("Block"))
        elif self.tool != "Select":
            if self.tool == "Scenery":
                form.addRow(label(self.asset or "Choose a model from either game."))
                command("Browse scenery…", self.choose_asset)
            if self.tool == "Actor":
                form.addRow(
                    label(
                        self.actor_ref
                        or (f"Template {self.actor}" if self.actor is not None else "Choose an actor.")
                    )
                )
                command("Browse actors…", self.choose_actor)
            add("Altitude", spin(self.place_y, step=256)).valueChanged.connect(
                lambda n: setattr(self, "place_y", n)
            )
            box.addWidget(label("Click in Plan or 3D to place."))
        elif len(self.selection) > 1:
            form.addRow(label(f"{len(self.selection)} selected"))
            fields = [add("Move " + a, spin(0)) for a in "XYZ"]
            command("Apply offsets", lambda: self.translate(*(w.value() for w in fields)))
            command("Duplicate selection", self.duplicate)

            def remember():
                name, ok = QInputDialog.getText(self, "Save placement group", "Group name")
                if ok and name.strip():
                    if name in self.p.get("placement_groups", {}):
                        raise ValueError("Group name already used")
                    self.change(
                        lambda p: p.setdefault("placement_groups", {}).update(
                            {name: list(self.selection)}
                        )
                    )

            command("Save placement group", remember)
        elif key in self.scene:
            o = self.scene[key]
            form.addRow(label(self.layer(o) + " · " + key))
            fields = {}
            if not key.startswith("@"):
                fields["name"] = add("Name", QLineEdit(o["name"]))
            for a, title in zip("xyz", ("X", "Altitude", "Z")):
                fields[a] = add(title, spin(o[a]))
            for a in ("yaw", "pitch", "roll") if key in compounds(self.k) else ("yaw",):
                fields[a] = add(a.title() + " °", spin((o[a] * 360 / 65536) % 360, 0, 359.999, 0.01))
            if key.startswith("@"):
                fields["dest"] = add("Dome index", spin(o["dest"], 0, len(self.regions) - 1))
                fields["width"] = add("Width code", spin(o["width"], 0, 255))
            if key in self.p.get("lamps", {}):
                fields["radius"] = add("Radius", spin(o["radius"], 1, 65535))
                fields["colour"] = add("RGB555", spin(o["colour"], 0, 32767))

            def apply():
                values = {}
                for n, w in fields.items():
                    if n == "name":
                        value = w.text()
                    elif n in ("yaw", "pitch", "roll"):
                        value = round(w.value() * 65536 / 360) % 65536
                    else:
                        value = w.value()
                    if value != o[n]:
                        values[n] = value
                if values:
                    self.change(lambda p: self.edit_object(p, key, values))

            command("Apply properties", apply).setEnabled(not self.locked[self.layer(o)])
            if key in self.p["props"]:
                box.addWidget(label(o["asset"]))
                command("Replace model…", lambda: self.browse("Replace")).setEnabled(
                    not self.locked["Scenery"]
                )
            if o.get("kind") in ("player", "actor") and self.p["logic"] == "custom":
                command("Set navigation target…", lambda: self.navigation(key))
            command("Frame selection", self.focus)
            command("Find script uses", lambda: self.uses(key))
            if o.get("kind") not in ("gate", "player", "compound"):
                command("Duplicate", self.duplicate)
                if key not in self.k.entities:
                    command("Delete", self.delete)
        else:
            form.addRow(label("Select an object to inspect its properties."))
        box.addStretch()
        previous = self.props.takeWidget()
        if previous:
            previous.deleteLater()
        self.props.setWidget(panel)

    def navigation(self, key):
        options = [k for k in entities(self.p) if k != key]
        if not options:
            return self.notice("Place a destination first.")
        target, ok = QInputDialog.getItem(self, "Navigation", "Target", options, 0, False)
        if not ok:
            return

        def update(p):
            lines = p["script"].splitlines()
            active = False
            for i, line in enumerate(lines):
                words = statement(line)
                if words == ["start"]:
                    active = True
                if words[:1] == ["when"]:
                    active = False
                if active and words[:2] == ["navigate", key]:
                    lines[i] = f"  Move {key} {target}"
                    p["script"] = "\n".join(lines) + "\n"
                    return
            p["script"] = self.at_start(p["script"], f"Move {key} {target}")

        self.change(update)

    def asset_panel(self):
        panel, box = column()
        self.asset_filter = QLineEdit()
        self.asset_filter.setPlaceholderText("Filter by name, game or ID")
        self.asset_filter.textChanged.connect(lambda *_: self.asset_page(0))
        self.asset_rows = []
        self.asset_source = combo(["Both games", "GP1", "GP2"])
        self.asset_source.setAccessibleName("Asset source")
        self.asset_source.currentIndexChanged.connect(lambda *_: self.asset_page(0))
        self.asset_count = label("Choose a category to browse both games.")
        self.asset_list = QListWidget()
        self.asset_list.currentRowChanged.connect(self.inspect_asset)
        self.asset_preview = QLabel()
        self.asset_preview.setAlignment(Qt.AlignCenter)
        self.asset_info = label("")
        self.asset_use = button("Use selection", lambda: self.invoke(self.use_asset))
        self.asset_use.setEnabled(False)
        self.back = button("Previous", lambda: self.asset_page(self.offset - 300))
        self.next_page = button("Next", lambda: self.asset_page(self.offset + 300))
        self.back.setEnabled(False)
        self.next_page.setEnabled(False)
        pick = combo(["Scenery", "Actors", "Terrain blocks", "Materials"])
        pick.activated.connect(
            lambda i: self.invoke(lambda: self.browse(("SHP", "actor", "Block", "Target")[i]))
        )
        self.asset_pick = pick
        for w in (
            pick,
            self.asset_source,
            self.asset_filter,
            self.asset_count,
            self.asset_list,
            row(self.back, self.next_page),
            self.asset_preview,
            self.asset_info,
            self.asset_use,
        ):
            box.addWidget(w)
        dock = self.dock("Assets", scroll(panel))
        dock.visibilityChanged.connect(self.open_assets)

    def open_assets(self, visible):
        if visible and hasattr(self, "k") and not self.asset_rows:
            self.invoke(lambda: self.browse("SHP"))

    def choose_actor(self):
        self.browse("actor")

    def choose_asset(self):
        self.browse("SHP")

    def material(self):
        self.browse("Target")

    def rotation(self):
        from PySide6.QtGui import QTransform

        return QTransform().rotate(self.turn * 90)

    def tile(self, i, size):
        from canvas import tile_image

        def draw(cr):
            cr.scale(size / 256, size / 256)
            cr.set_source_surface(tile_image(self.k, i))
            cr.paint()

        return QPixmap.fromImage(raster(size, size, 1, draw))

    def browse(self, mode):
        from catalogue import entries
        from media import asset_ref

        if mode == "Block" and not self.k.grid:
            raise ValueError("Terrain blocks require a city.")
        self.asset_use.setEnabled(False)
        self.asset_rows = []
        self.asset_list.clear()
        self.asset_mode = mode
        self.asset_target = self.selected
        self.asset_pick.setCurrentIndex(
            {"SHP": 0, "Replace": 0, "actor": 1, "Block": 2, "Target": 3, "TEX": 3}[mode]
        )
        if mode == "Target":
            rows = [
                (asset_ref(self.k, i), f"Replace · {i}", self.k, i)
                for i in self.k.binding
                if self.k.kind(i) == "TEX"
            ]
        elif mode == "Block":
            rows = [(str(i), f"Block {i}", self.k, i) for i in range(self.k.block_count)]
        else:
            rows = entries("SHP" if mode == "Replace" else mode, self.k)
        self.asset_source.setEnabled(mode not in ("Target", "Block"))
        self.asset_source.setCurrentIndex(0)
        self.asset_rows = rows
        self.asset_filter.clear()
        self.asset_page(0)
        self.panel("Assets")

    def asset_page(self, offset):
        query = self.asset_filter.text().casefold()
        game = self.asset_source.currentText().lower() if self.asset_source.currentIndex() > 0 else None
        rows = [
            r
            for r in self.asset_rows
            if (not game or r[2].game == game) and query in (r[1] + " " + r[0]).casefold()
        ]
        self.asset_count.setText(
            f"{offset + 1}–{min(offset + 300, len(rows))} of {len(rows)}" if rows else "No results"
        )
        self.offset = max(0, offset)
        self.page = rows[self.offset : self.offset + 300]
        self.back.setEnabled(self.offset > 0)
        self.next_page.setEnabled(self.offset + 300 < len(rows))
        self.asset_list.clear()
        self.asset_list.addItems([r[1] for r in self.page])
        if self.page:
            self.asset_list.setCurrentRow(0)
        else:
            self.inspect_asset(-1)

    def inspect_asset(self, i):
        from assets import placement_summary, AssetBank
        from canvas import render_model, colour
        from actors import mapping, link_actor

        self.asset_use.setEnabled(False)
        self.asset_preview.clear()
        self.asset_info.clear()
        if i < 0:
            return
        key, title, lib, rid = self.page[i]
        try:
            mode = self.asset_mode
            if mode == "Block":
                pix = self.tile(rid, 128)
                info = title
            elif mode in ("TEX", "Target"):
                info = placement_summary(lib, rid, self.k, "TEX", mode == "Target")
                w, h, rgba = lib.texture(rid)
                pix = QPixmap.fromImage(
                    QImage(bytes(rgba), w, h, w * 4, QImage.Format_RGBA8888).copy()
                ).scaled(180, 120, Qt.KeepAspectRatio)
            else:
                if mode == "actor":
                    target = int(key) if key.isdigit() else mapping(self.k, key)
                    if not key.isdigit():
                        link_actor(AssetBank(self.k), key, target)
                    self.pending_actor = (target, None if key.isdigit() else key)
                    info = f"Controller {target}"
                else:
                    info = placement_summary(lib, rid, self.k, "SHP", False)

                def draw(cr):
                    colour(cr, "#16212b")
                    cr.paint()
                    render_model(cr, lib, rid, 180, 120)

                pix = QPixmap.fromImage(raster(180, 120, 1, draw))
            self.asset_preview.setPixmap(pix)
            self.asset_info.setText(info)
            self.asset_use.setEnabled(True)
        except Exception as exc:
            self.asset_info.setText(str(exc))

    def use_asset(self):
        if not self.asset_use.isEnabled():
            return
        key, _, _, rid = self.page[self.asset_list.currentRow()]
        mode = self.asset_mode
        if mode == "Target":
            self.old_material = str(rid)
            self.browse("TEX")
            return
        if mode == "TEX":
            self.change(lambda p: p["textures"].update({self.old_material: key}))
        elif mode == "Replace":
            if not self.locked["Scenery"]:
                self.change(lambda p: p["props"][self.asset_target].update(asset=key))
        elif mode == "Block":
            self.brush = rid
            self.paint_scale = 0
            self.set_tool("Paint")
        elif mode == "actor":
            self.actor, self.actor_ref = self.pending_actor
            self.set_tool("Actor")
        else:
            self.asset = key
            self.set_tool("Scenery")
        self.notice("Selected " + key)

    def script_panel(self):
        panel, box = column()
        self.script = QPlainTextEdit()
        self.script.setFont(QFontDatabase.systemFont(QFontDatabase.FixedFont))
        self.script.setLineWrapMode(QPlainTextEdit.NoWrap)
        self.script.modificationChanged.connect(self.title_changed)
        self.script.undoAvailable.connect(self.title_changed)
        self.script.redoAvailable.connect(self.title_changed)
        self.ops = combo([])
        self.ops.setAccessibleName("Mission command")
        self.references = combo([])
        self.references.setAccessibleName("Object, event, message or objective")
        self.references.setEditable(True)
        box.addWidget(self.script, 1)
        box.addWidget(
            row(
                self.ops,
                button("Insert", self.insert_op),
                self.references,
                button("Insert ID", lambda: self.script.insertPlainText(self.references.currentText())),
                button("Apply script", self.commit_script),
                button("Revert", self.set_script),
            )
        )
        self.dock("Mission script", scroll(panel), Qt.BottomDockWidgetArea)

    def insert_op(self):
        name, prefix, sig = self.op_rows[self.ops.currentIndex()]
        value = "Transfer Rhino " if name == "Transfer" else name + " "
        self.script.insertPlainText(prefix + value)
        self.script.setFocus()
        self.notice(f"{name} · {sig}")

    def set_script(self, draft=None):
        with QSignalBlocker(self.script):
            self.script.setPlainText(self.p["script"] if draft is None else draft)
            self.script.document().setModified(draft is not None)
        self.op_rows = command_menu(self.k.game)
        if self.p["version"] == 2:
            self.op_rows = [r for r in self.op_rows if r[0] not in ("Wrecked", "QuickTimeRelative")]
            if self.regions:
                self.op_rows.append(("Transfer", "  ", "e"))
        self.ops.clear()
        self.ops.addItems([r[0] for r in self.op_rows])
        self.refresh_refs()
        self.script.setReadOnly(self.p["logic"] == "original")
        self.docks["Mission script"].widget().setEnabled(self.p["logic"] == "custom")
        self.title_changed()

    def refresh_refs(self):
        from operands import special_entities

        value = self.references.currentText()
        special = set(special_entities(self.k))
        if self.p["version"] == 2:
            special.intersection_update(("@first", "@second", "@var1", "@var2"))
        self.references.clear()
        self.references.addItems(
            sorted(
                set(entities(self.p)) | special | {key for _, key in index(self.script.toPlainText())[0]}
            )
        )
        if self.references.findText(value) >= 0:
            self.references.setCurrentText(value)

    def show_script(self):
        if self.p["logic"] == "original":
            return self.stock_events()
        self.refresh_refs()
        self.panel("Mission script")
        self.script.setFocus()

    def commit_script(self):
        if not self.script.document().isModified():
            return True
        text = self.script.toPlainText()
        if not Authoring.change(self, lambda p: p.update(script=text)):
            return False
        self.script.document().setModified(False)
        self.refresh_refs()
        self.title_changed()
        return True

    def goto_line(self, number):
        self.show_script()
        cursor = self.script.textCursor()
        cursor.setPosition(0)
        if number > 1:
            cursor.movePosition(QTextCursor.Down, QTextCursor.MoveAnchor, number - 1)
        cursor.select(QTextCursor.LineUnderCursor)
        self.script.setTextCursor(cursor)
        self.script.centerCursor()

    def uses(self, key):
        if self.p["logic"] == "original":
            return self.stock_events(key)
        lines = index(self.script.toPlainText())[1].get(("e", key), [])
        self.problems.clear()
        for n in lines:
            self.problems.addItem(f"Line {n} · {key}")
        if lines:
            self.panel("Problems")
        else:
            self.notice("No references found for " + key)

    def error(self, exc):
        self.problems.addItem(str(exc))
        self.panel("Problems")
        self.notice(str(exc).splitlines()[0] if str(exc) else "Check the Problems panel.")

    def goto_problem(self, item):
        text = item.text()
        match = re.search(r"\bline\s+(\d+)", text, re.I)
        if match and self.p["logic"] == "custom":
            self.goto_line(int(match[1]))
        for token in re.findall(r"[\w@/-]+", text):
            if token in self.scene:
                self.reveal(token)
                break

    def update_debug(self):
        trace = self.debug
        if not trace:
            self.trace.setProperty("sample", "")
            self.trace.clear()
            self.trace.addItem("Launch Play to inspect the mission.")
            return
        data = trace.data
        if self.trace.property("sample") == str(data) and data:
            return
        self.trace.setProperty("sample", str(data))
        self.trace.clear()
        if not data:
            self.trace.addItem(trace.note)
            return
        for name, value in data.items():
            if name not in ("armed", "latched", "recent"):
                self.trace.addItem(f"{name} · {value}")
        armed = data.get("armed", [])
        fired = data.get("recent", data.get("latched", []))
        for event in sorted(set(trace.lines) | set(armed) | set(fired)):
            line, name = trace.lines.get(event, (0, "event" + str(event)))
            state = "fired" if event in fired else "armed" if event in armed else "waiting"
            item = QListWidgetItem(f"{event} · {name} · {state}", self.trace)
            item.setData(Qt.UserRole, (line, name))

    def jump_event(self, item):
        target = item.data(Qt.UserRole)
        if not target:
            return
        self.stop()
        if self.p["logic"] == "original":
            self.stock_events(target[1])
        else:
            self.goto_line(target[0])
