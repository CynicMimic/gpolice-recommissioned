"""Qt forms for the existing mission, graphics, sector and library formats."""

from copy import deepcopy
from pathlib import Path
from PySide6.QtWidgets import (
    QMessageBox,
    QCheckBox,
    QLineEdit,
    QPlainTextEdit,
    QComboBox,
    QDialog,
    QDialogButtonBox,
    QFileDialog,
    QFormLayout,
    QInputDialog,
    QTabWidget,
    QVBoxLayout,
    QWidget,
)

import graphics, libraries
from project import load, entities
from custom_maps import ENVIRONMENTS, new_map, loadout_names
from qt_common import Form, button, combo, label, row, scroll, spin


def configure(host, message=None):
    d = Form(host, "Game libraries", 680, 360)
    d.add(
        "",
        label(
            str(message) if message else "Select both installed games. Blank fields use detected paths."
        ),
    )
    fields = {}
    prefs = libraries.read()

    def browse(k):
        if k.startswith("gp1"):
            path = QFileDialog.getExistingDirectory(d, libraries.FIELDS[k])
        else:
            path = QFileDialog.getOpenFileName(d, libraries.FIELDS[k])[0]
        if path:
            fields[k].setText(path)

    for key, caption in libraries.FIELDS.items():
        fields[key] = QLineEdit(prefs.get(key, ""))
        d.add(caption, row(fields[key], button("Browse…", lambda k=key: browse(k))))
    while d.exec():
        try:
            paths = {
                k: Path(v.text().strip()).expanduser().resolve()
                for k, v in fields.items()
                if v.text().strip()
            }
            for k, p in paths.items():
                if not (p.is_dir() if k.startswith("gp1") else p.is_file()):
                    raise ValueError("Missing " + libraries.FIELDS[k])
            libraries.save({k: str(v) for k, v in paths.items()})
            QMessageBox.information(host, "Game libraries", "Reopen GPed to use the saved paths.")
            return
        except (ValueError, OSError) as exc:
            QMessageBox.warning(host, "Game libraries", str(exc))


class Dialogs:
    def new(self):
        d = Form(self, "New map", 430, 280)
        env = d.add("Environment", combo(ENVIRONMENTS))
        w = d.add("Columns", spin(6, 3, 32))
        h = d.add("Rows", spin(6, 3, 32))
        radius = d.add("Sector radius", spin(524288, 16384, 8388607, 16384))

        def toggle():
            for field in (w, h):
                field.setEnabled(env.currentText() == "City")
            radius.setEnabled(env.currentText() == "Orbital")

        env.currentIndexChanged.connect(toggle)
        toggle()
        if d.exec():
            self.add_document(new_map(env.currentText(), w.value(), h.value(), radius.value()))

    def mission_settings(self):
        if not self.commit_script():
            return
        p = self.p
        d = Form(self, "Mission settings", 590, 640)
        title = d.add("Title", QLineEdit(p["title"]))
        brief = d.add("Briefing", QPlainTextEdit(p["briefing"]))
        sky = None
        if self.region() and self.k.game == "gp2":
            sky = [spin(n, 0, 255) for n in p["skies"].get(str(self.region_id), self.region().sky)]
            d.add("Sky · RGB", row(*sky))
        if p["version"] == 2:
            success = d.add("Debrief", QPlainTextEdit(p["debrief"]))
            vehicles = ENVIRONMENTS[p["environment"]]
            vehicle = d.add("Starting vehicle", combo(vehicles, vehicles.index(p["vehicle"])))
            custom = d.add("", QCheckBox("Custom starting loadout"))
            custom.setChecked(bool(p["loadout"]))
            amounts = {}

            def loadout():
                for field in amounts.values():
                    d.fields.removeRow(field)
                amounts.clear()
                craft = vehicle.currentText()
                values = p["loadout"] if craft == p["vehicle"] else {}
                for i, name in enumerate(loadout_names(craft)):
                    if name in ("WINGMAN", "GRND-TM"):
                        continue
                    ctrl = d.add(name, spin(values.get(str(i), 0 if values or i else 99), 0, 99))
                    ctrl.setEnabled(custom.isChecked())
                    amounts[str(i)] = ctrl

            vehicle.currentIndexChanged.connect(loadout)
            custom.toggled.connect(lambda on: [w.setEnabled(on) for w in amounts.values()])
            loadout()
        else:
            logic = d.add("Program", combo(["Custom", "Original"], int(p["logic"] == "original")))

        def apply(q):
            q.update(title=title.text(), briefing=brief.toPlainText())
            if sky:
                q["skies"][str(self.region_id)] = [w.value() for w in sky]
            if q["version"] == 2:
                q["debrief"] = success.toPlainText()
                q["vehicle"] = vehicle.currentText()
                air = q["vehicle"] in ("Havoc", "Venom")
                if air != (p["vehicle"] in ("Havoc", "Venom")):
                    q["objects"]["player"]["y"] = 16384 if air else 2048
                q["loadout"] = {k: v.value() for k, v in amounts.items()} if custom.isChecked() else {}
            else:
                q["logic"] = logic.currentText().lower()
                if q["logic"] == "custom" and p["logic"] == "original" and "survey" not in entities(q):
                    q["script"] = 'objective 1 "Finish the patrol."\nStartup\n  ObjectiveAvailable 1\n'

        if d.exec() and self.change(apply):
            self.set_script()

    def stock_events(self, query=""):
        from stock_events import records, encode

        records_by_key, names = records(self.k)
        rows = list(records_by_key.values())
        d = Form(self, "Original mission events", 740, 380)
        search = d.add("Filter", QLineEdit(query))
        pick = d.add("Record", combo([]))
        info = d.add("", label(""))
        value = d.add("Operands or text", QLineEdit())

        def fill():
            pick.clear()
            for r in rows:
                vals = self.p.get("event_edits", {}).get(r.key, r.value)
                if (
                    search.text().casefold()
                    in (r.key + " " + r.label + " " + " ".join(map(str, vals))).casefold()
                ):
                    pick.addItem(r.key + " · " + r.label, r.key)

        def select():
            r = records_by_key.get(pick.currentData())
            enabled = bool(r and r.signature not in ("", "?"))
            d.buttons.button(QDialogButtonBox.Ok).setEnabled(enabled)
            value.setEnabled(enabled)
            value.setText(
                " ".join(map(str, self.p.get("event_edits", {}).get(r.key, r.value))) if r else ""
            )
            info.setText(r.label + " · " + r.signature if r else "No matching records")

        pick.currentIndexChanged.connect(select)
        search.textChanged.connect(fill)
        fill()
        select()
        while d.exec():
            try:
                r = records_by_key[pick.currentData()]
                fields = value.text().split()
                if r.signature == "text":
                    vals = [value.text()]
                else:
                    if len(fields) != len(r.signature):
                        raise ValueError("Check the number of operands.")
                    vals = [v if c in "eEtmT" else int(v) for c, v in zip(r.signature, fields)]
                encode(self.k, r, vals, names)

                def apply(p):
                    changes = p.setdefault("event_edits", {})
                    if tuple(vals) == r.value:
                        changes.pop(r.key, None)
                    else:
                        changes[r.key] = vals

                if self.change(apply):
                    break
            except ValueError as exc:
                info.setText(str(exc))

    def import_group(self):
        path, _ = QFileDialog.getOpenFileName(self, "Import placement group", "", "GPed maps (*.gped)")
        if not path:
            return
        donor = load(Path(path))
        names = list(donor.get("placement_groups", {}))
        if not names:
            raise ValueError("No saved placement groups in this map.")
        name, ok = QInputDialog.getItem(self, "Placement group", "Group", names, 0, False)
        if ok:
            self.place_group(donor, name)

    def domes(self):
        from districts import add_dome, connect

        d = Form(self, "Domes and gates", 500, 470)
        n = len(self.regions)
        mode = d.add("Action", combo(["Add dome"] + (["Connect domes"] if n > 1 else [])))
        side = d.add("Wall", combo(["North", "East", "South", "West"], 1))
        name = d.add("Name", QLineEdit(f"Dome {n + 1}"))
        w = d.add("Columns", spin(6, 3, 32))
        h = d.add("Rows", spin(6, 3, 32))
        tile = d.add("Initial block", spin(0, 0, self.k.block_count - 1))
        ceiling = d.add("Ceiling", spin(196608, 8192, 500000, 2048))
        dest = d.add("Destination", combo([f"Dome {i + 1}" for i in range(n)], (self.region_id + 1) % n))
        alt = d.add("Gate altitude", spin(10240, 0, 196608, 2048))

        def toggle(idx):
            for widget in (w, h, name, tile, ceiling):
                widget.setEnabled(idx == 0)
            for widget in (dest, alt):
                widget.setEnabled(idx == 1)

        mode.currentIndexChanged.connect(toggle)
        toggle(0)
        if d.exec():
            if mode.currentIndex():
                self.change(
                    lambda p: connect(
                        p, self.k, self.region_id, dest.currentIndex(), side.currentIndex(), alt.value()
                    )
                )
            elif self.change(
                lambda p: add_dome(
                    p,
                    self.k,
                    name.text(),
                    w.value(),
                    h.value(),
                    tile.value(),
                    ceiling.value(),
                    self.region_id,
                    side.currentIndex(),
                )
            ):
                self.sync_regions(n)
                self.set_region(n)

    def sectors(self):
        from orbital import layout, sky_kits

        regions = deepcopy(layout(self.k, self.p))
        skies = sky_kits()
        names = list(skies)
        labels = [k.route.title for k in skies.values()]
        d = Form(self, "Orbital sectors")
        choice = d.add(
            "Sector", combo([f"Sector {i + 1}" for i in range(len(regions))] + ["New sector…"])
        )
        coords = {a: d.add(a.upper(), spin(0)) for a in "xyz"}
        size = d.add("Radius", spin(100000, 1, 8388607))
        sky = d.add("Sky", combo(labels))
        stars = d.add("Stars", combo(labels))
        remove = d.add("", QCheckBox("Remove sector"))

        def populate(i):
            existing = i < len(regions)
            r = (
                regions[i]
                if existing
                else dict(regions[0], **{a: self.scene["player"][a] for a in "xyz"}, radius=100000)
            )
            for a, w in coords.items():
                w.setValue(r[a])
            size.setValue(r["radius"])
            sky.setCurrentIndex(names.index(r["background"]))
            stars.setCurrentIndex(names.index(r["stars"]))
            remove.setEnabled(existing and len(regions) > 1)
            remove.setChecked(False)

        choice.currentIndexChanged.connect(populate)
        populate(0)
        if d.exec():
            i = choice.currentIndex()
            if remove.isChecked():
                del regions[i]
            else:
                values = {a: w.value() for a, w in coords.items()}
                values.update(
                    radius=size.value(),
                    source=regions[i]["source"] if i < len(regions) else None,
                    background=names[sky.currentIndex()],
                    stars=names[stars.currentIndex()],
                )
                regions[i : i + 1] = [values]
            self.change(lambda p: p.update(sectors=regions))

    def graphics_settings(self):
        d = QDialog(self)
        d.setWindowTitle("Graphics")
        box = QVBoxLayout(d)
        tabs = QTabWidget()
        tiers = ["Original", "Low", "Medium", "High", "Extreme", "Custom"]
        preset = combo(tiers, 5)
        box.addWidget(row(preset, button("Defaults", lambda: fill(graphics.DEFAULTS))))
        box.addWidget(tabs)
        fields = {}
        for title, entries in graphics.PAGES.items():
            page = QWidget()
            form = QFormLayout(page)
            for key, name, default, _ in entries:
                values = graphics.ROWS[key][1]
                w = spin(default, *values) if isinstance(default, int) else combo(values)
                fields[key] = w
                w.setObjectName(key)
                form.addRow(name, w)
            tabs.addTab(scroll(page), title)
        feedback = label("")
        box.addWidget(feedback)

        def values():
            return {
                k: w.currentText() if isinstance(w, QComboBox) else w.value() for k, w in fields.items()
            }

        def refresh():
            v = values()
            enabled, unavailable, modern = graphics.capabilities(v, self.perspective.preview, self.p)
            for k, w in fields.items():
                w.setEnabled(enabled.get(k, True))
                if isinstance(w, QComboBox):
                    for i, option in enumerate(graphics.ROWS[k][1]):
                        w.model().item(i).setEnabled((k, option) not in unavailable)
            preset.setCurrentIndex(
                next((i for i in range(5) if graphics.preset(i).items() <= v.items()), 5)
            )
            feedback.setText(
                "An unavailable effect will use the player fallback."
                if any(v[k] == value for k, value in unavailable)
                else "Apply updates 3D and the next private playtest."
            )

        def fill(settings):
            for key, val in settings.items():
                w = fields[key]
                w.blockSignals(True)
                if isinstance(w, QComboBox):
                    w.setCurrentText(val)
                else:
                    w.setValue(val)
                w.blockSignals(False)
            refresh()

        for w in fields.values():
            (w.currentIndexChanged if isinstance(w, QComboBox) else w.valueChanged).connect(refresh)

        def select(idx):
            if idx == 5:
                return
            draft = graphics.preset(idx)
            _, off, _ = graphics.capabilities(dict(values(), **draft), self.perspective.preview, self.p)
            for k, v in off:
                if draft.get(k) == v:
                    draft[k] = {
                        "Graphics.TextureFilteringMode": "trilinear",
                        "Graphics.Haze": "original",
                        "Graphics.Effects": "low",
                    }.get(k, "off")
            fill(draft)

        preset.activated.connect(select)
        fill(
            dict(
                self.graphics, **{"Editor.FlightFog": "true" if self.flight_fog.isChecked() else "false"}
            )
        )
        buttons = QDialogButtonBox(QDialogButtonBox.Ok | QDialogButtonBox.Cancel)
        buttons.button(QDialogButtonBox.Ok).setText("Apply")
        buttons.accepted.connect(d.accept)
        buttons.rejected.connect(d.reject)
        box.addWidget(buttons)
        d.resize(620, min(640, self.screen().availableGeometry().height() - 72))
        if d.exec():
            profile = values()
            graphics.save(profile)
            self.graphics = profile
            self.flight_fog.setChecked(profile["Editor.FlightFog"] == "true")
            self.perspective.apply_graphics()
