"""Play portable maps without opening the editor or using campaign slots."""
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile

from custom_maps import check_objectives, custom_folder, loadout_names, project_title, save_layout
from custom_ui import hud_control
from media import ROOT
from project import load, save, source
from widgets import Gtk, GLib, box, button, label, pack, pad, scrolled, ui


def describe(p):
    if p["version"] != 2:
        raise ValueError("Choose a combined map. Original kit examples can be opened in GPed.")
    _, objectives = check_objectives(p, source(p))
    names = loadout_names(p["vehicle"])
    slots = [f"{names[int(key)]} × {amount}" for key,amount in p["loadout"].items() if amount]
    equipment = (", ".join(slots) or "Empty") if p["loadout"] else "Vehicle defaults"
    lines = [project_title(p), p["briefing"] or "Free play", "Starting loadout · "+equipment]
    for optional, heading in ((False, "Required"), (True, "Optional")):
        group = [f"• {objectives[n]}" for n in sorted(objectives) if (n>16)==optional]
        if group:
            lines.append("\n".join([heading,*group]))
    return "\n\n".join(lines)


class Browser(Gtk.Window):
    def __init__(self, path=None):
        super().__init__(title="G-Police · Custom Maps")
        ui.install()
        ui.fit(self, 680, 580)
        self.connect("delete-event", self.closing)
        self.connect("destroy", lambda *_: Gtk.main_quit())
        self.child = self.temp = self.project = None
        self.quitting = False
        self.folder = custom_folder()
        self.folder.mkdir(parents=True, exist_ok=True)
        body = self.add_body()
        self.toolbar = pack(body,box())
        self.choice = pack(self.toolbar,Gtk.ComboBoxText(),True)
        self.choice.connect("changed",self.select)
        pack(self.toolbar,button("Open…",self.browse))
        pack(self.toolbar,button("Refresh",self.refresh))
        pack(body,label("Save .gped maps in "+str(self.folder)+" or open a file from another folder."))
        self.title_label = pack(body,label("", "subheading"))
        self.details = label()
        self.details.set_selectable(True)
        self.details.set_yalign(0)
        pack(body,scrolled(self.details,-1,155),True)
        self.hud = hud_control(body)
        self.hud.connect("changed",self.preference)
        bottom = pack(body,box())
        self.status = pack(bottom,label(),True)
        self.launch = pack(bottom,button("Play map",self.play,style="primary"))
        self.refresh(path)

    def add_body(self):
        body = pad(box(True,12),18)
        self.add(body)
        pack(body,label("Custom Maps","brand"))
        return body

    def preference(self, *_):
        try:
            save_layout(self.hud.get_active_text())
        except OSError as e:
            self.status.set_text(str(e))

    def refresh(self, path=None):
        examples = ROOT / "examples/gped"
        self.paths = sorted(self.folder.glob("*.gped"))
        self.paths += [examples/name for name in ("relay-shift.gped","outer-beacon.gped")]
        if path and path not in self.paths:
            self.paths.insert(0,path)
        self.choice.remove_all()
        for item in self.paths:
            self.choice.append_text(("Example · " if item.parent == examples else "")+item.stem)
        self.choice.set_active(self.paths.index(path) if path else 0)

    def browse(self):
        d = Gtk.FileChooserDialog(title="Open custom map",transient_for=self,action=Gtk.FileChooserAction.OPEN)
        d.add_button("Cancel",Gtk.ResponseType.CANCEL)
        d.add_button("Open",Gtk.ResponseType.OK)
        filt = Gtk.FileFilter()
        filt.set_name("GPed maps")
        filt.add_pattern("*.gped")
        d.add_filter(filt)
        d.set_current_folder(str(self.folder))
        if d.run()==Gtk.ResponseType.OK and d.get_filename():
            self.refresh(Path(d.get_filename()))
        d.destroy()

    def select(self, *_):
        self.project = None
        self.launch.set_sensitive(False)
        i = self.choice.get_active()
        if i<0:
            return
        try:
            p = load(self.paths[i])
            self.details.set_text(describe(p))
            self.title_label.set_text(p["title"])
            self.project = p
            self.status.set_text("")
            self.launch.set_sensitive(True)
        except (ValueError,OSError,KeyError,TypeError,IndexError,RuntimeError) as e:
            self.title_label.set_text("Cannot open map")
            self.details.set_text(str(e))

    def play(self):
        if self.child:
            self.stop()
            return
        try:
            save_layout(self.hud.get_active_text())
            base = ROOT / ".local/gped/sessions"
            base.mkdir(parents=True, exist_ok=True)
            self.temp = tempfile.TemporaryDirectory(dir=base)
            self.stage = Path(self.temp.name)
            path = self.stage/"snapshot.gped"
            save(path,self.project,private=True)
            self.state = self.stage/"mission-state.json"
            env = dict(os.environ, GPED_PLAYTEST_STATE=str(self.state))
            with (self.stage/"play.log").open("w") as log:
                self.child = subprocess.Popen([sys.executable,str(ROOT/"GPed"),"--player-session",str(path)],
                    stdout=log,stderr=subprocess.STDOUT,env=env,start_new_session=True)
            self.toolbar.set_sensitive(False)
            self.hud.set_sensitive(False)
            self.launch.set_label("Stop")
            self.status.set_text("Preparing map…")
            GLib.timeout_add(350,self.poll)
        except (OSError,ValueError) as e:
            if self.temp:
                self.temp.cleanup()
            self.status.set_text(str(e))

    def stop(self):
        if self.child.poll() is None:
            try:
                os.killpg(self.child.pid,signal.SIGTERM)
            except ProcessLookupError:
                pass
        self.status.set_text("Closing map…")

    def closing(self, *_):
        if not self.child:
            return False
        self.quitting = True
        self.stop()
        return True

    def poll(self):
        result = self.child.poll()
        if result is None:
            if self.state.exists():
                self.status.set_text("Playing · exit the mission to return here.")
            return True
        message = "Returned to Custom Maps"
        try:
            if result>0:
                message = (self.stage/"play.log").read_text(errors="replace").strip().splitlines()[-1][:300]
            elif self.state.exists() and json.loads(self.state.read_text()).get("result")==1:
                message = "Mission complete"
                if self.project["debrief"]:
                    self.details.set_text(self.project["debrief"]+"\n\n"+describe(self.project))
        except (OSError,ValueError,IndexError):
            message = "Map closed" if not result else "Could not run the map"
        self.temp.cleanup()
        self.child = self.temp = None
        if self.quitting:
            self.destroy()
            return False
        self.toolbar.set_sensitive(True)
        self.hud.set_sensitive(True)
        self.launch.set_label("Play map")
        self.status.set_text(message)
        return False
