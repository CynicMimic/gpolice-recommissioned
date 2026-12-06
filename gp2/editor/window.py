"""GPed's desktop authoring window. Native playtests run in owned child processes."""
from copy import deepcopy
import json
import math
import os
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile
import recovery
from gi.repository import GLib
from widgets import *
from perspective import Perspective
from canvas import Plan,colour,text_at,PALETTE
from media import ROOT, CELL, kit, resolve
from project import load,save,create,entities,source,validate
from terrain import cell_value,location,districts,detail_index
from mission import parse, statement
from orbital import scene as space_scene,compounds

LAYERS=("Terrain","Actors","Waypoints","Scenery","Lamps","Gates","Links")

class Studio(Gtk.Window):
    def __init__(self,p,path=None):
        super().__init__(title="GPed");ui.install();ui.fit(self,1370,840)
        self.p=p;self.path=path;self.saved=deepcopy(p);self.k=source(p)
        self.history=[];self.future=[];self.selected="player";self.selection=("player",);self.region_id=0
        self.tool="Select";self.snap=2048;self.grid_on=True;self.labels_on=True;self.include_donors=False
        self.visible=dict.fromkeys(LAYERS,True);self.locked=dict.fromkeys(LAYERS,False)
        self.asset=None;self.actor=None;self.actor_ref=None;self.child=None;self.run_dir=None;self.refreshing=False
        self.debug=None
        self.recovery=recovery.Recovery()
        from playview import PlayView
        self.root_stack=Gtk.Stack();self.add(self.root_stack)
        outer=box(True,0);self.root_stack.add_named(outer,"editor")
        self.playview=PlayView(self);self.root_stack.add_named(self.playview,"test")
        self.root_stack.set_visible_child_name("editor");self.restart_requested=False
        bar=pad(box(False,8),8);pack(outer,strip(bar));bar.set_name("command")
        pack(bar,label("GPed","brand"));pack(bar,button("New",self.new,"Create a map  ·  Ctrl+N"))
        pack(bar,button("Open",self.open,"Open project  ·  Ctrl+O"))
        self.recover_button=pack(bar,button("Recover…",self.recover,"Open unsaved edits from an interrupted session"))
        self.recover_button.set_no_show_all(True);self.recover_button.set_visible(bool(recovery.available()))
        pack(bar,button("Save",self.save,"Save project  ·  Ctrl+S"));pack(bar,button("Save as",lambda:self.save(True)))
        self.undo_btn=pack(bar,button("↶",lambda:self.undo(False),"Undo  ·  Ctrl+Z"))
        self.redo_btn=pack(bar,button("↷",lambda:self.undo(True),"Redo  ·  Ctrl+Shift+Z"))
        self.titlebar=pack(bar,label("","maptitle"),True);self.titlebar.set_xalign(.5)
        pack(bar,button("Mission script",lambda:script_dialog(self)))
        pack(bar,button("Check",self.check,"Validate project references, geometry and script"))
        self.play_btn=pack(bar,button("▶  Play map",self.play,"Build and launch a private native playtest  ·  F5","primary"))
        pane=pack(outer,Gtk.Paned(orientation=Gtk.Orientation.HORIZONTAL),True)
        left=pad(box(True,8),12);pane.pack1(scrolled(left,202),False,True)
        pack(left,label("Scene","subheading"))
        self.region_choice=pack(left,Gtk.ComboBoxText());self.region_choice.connect("changed",self.region_changed)
        self.search=pack(left,Gtk.SearchEntry());self.search.set_placeholder_text("Find object or ID");self.search.connect("search-changed",lambda *_:self.refresh_list())
        self.list,self.list_store=listview();self.list.connect("row-activated",lambda *_:self.focus())
        self.list.get_selection().set_mode(Gtk.SelectionMode.MULTIPLE)
        self.list.get_selection().connect("changed",self.list_select);pack(left,scrolled(self.list,-1,96),True)
        self.donors=pack(left,Gtk.CheckButton(label="Show kit actors and points"))
        self.donors.connect("toggled",lambda w:self.toggle_donors(w.get_active()))
        pack(left,label("Layers","subheading"));grid=pack(left,Gtk.Grid(column_spacing=10,row_spacing=2))
        self.layer_eye={}
        for i,name in enumerate(LAYERS):
            eye=Gtk.CheckButton(label=name);eye.set_active(True);grid.attach(eye,0,i,1,1)
            eye.connect("toggled",lambda w,n=name:self.layer_toggle(n,w.get_active(),False));self.layer_eye[name]=eye
            if name=="Links":continue
            lock=Gtk.ToggleButton(label="Lock");lock.get_style_context().add_class("tiny")
            lock.connect("toggled",lambda w,n=name:self.layer_toggle(n,w.get_active(),True));grid.attach(lock,1,i,1,1)
        right=Gtk.Paned(orientation=Gtk.Orientation.HORIZONTAL);pane.pack2(right,True,False)
        center=box(True,0);right.pack1(center,True,False)
        toolbar=pad(box(False,4),6);pack(center,strip(toolbar))
        self.tools={}
        for name in ("Select","Paint","Scenery","Actor","Waypoint","Lamp"):
            b=Gtk.ToggleButton(label=name);pack(toolbar,b);b.connect("clicked",lambda w,n=name:self.set_tool(n) if not getattr(self,"switching_tool",False) else None);self.tools[name]=b
        pack(toolbar,button("Fit",lambda:self.map.fit(),"Fit this dome  ·  Home"))
        self.view_button=pack(toolbar,button("3D view",self.switch_view,"Switch between plan and perspective  ·  Tab","accent"))
        self.flight_fog=pack(left,Gtk.CheckButton(label="Flight fog range"))
        self.flight_fog.connect("toggled",lambda *_:self.perspective.queue_render())
        self.stack=pack(center,Gtk.Stack(),True)
        self.map=Plan(self);self.stack.add_named(self.map,"plan")
        self.perspective=Perspective(self);self.pane3d=Gtk.Overlay();self.pane3d.add(self.perspective)
        self.overlay=Gtk.DrawingArea();self.pane3d.add_overlay(self.overlay)
        self.overlay.add_events(Gdk.EventMask.BUTTON_PRESS_MASK|Gdk.EventMask.BUTTON_RELEASE_MASK|
                                Gdk.EventMask.POINTER_MOTION_MASK|Gdk.EventMask.SCROLL_MASK)
        for event,handler in (("button-press-event",self.perspective.press),("button-release-event",self.perspective.release),
                              ("motion-notify-event",self.perspective.motion),("scroll-event",self.perspective.scroll)):
            self.overlay.connect(event,handler)
        self.overlay.connect("draw",self.draw_overlay)
        self.stack.add_named(self.pane3d,"3d");self.stack.set_visible_child_name("plan")
        nav=pad(box(False,6),5);pack(center,strip(nav))
        pack(nav,label("Snap"));snap=pack(nav,combo(["Free","512","2048","8192","16384","131072"],2))
        snap.connect("changed",lambda w:setattr(self,"snap",0 if w.get_active()==0 else int(w.get_active_text())))
        self.axis=pack(nav,combo(["Move XZ","Move X","Move Z"]))
        for n,attr in (("Grid","grid_on"),("Labels","labels_on")):
            cb=pack(nav,Gtk.CheckButton(label=n));cb.set_active(True);cb.connect("toggled",lambda w,a=attr:self.view_option(a,w.get_active()))
        self.coords=pack(nav,label("","coords"),True);self.coords.set_xalign(1)
        self.ins=pad(box(True,9),14)
        right.pack2(scrolled(self.ins,244),False,True)
        self.status=pack(outer,pad(label("","status"),6))
        self.connect("key-press-event",self.key);self.connect("delete-event",self.closing)
        self.connect("destroy",lambda *_:Gtk.main_quit())
        self.connect("notify::scale-factor",lambda *_:self.scale_changed())
        self.workarea=None
        self.connect("configure-event",self.monitor_changed)
        self.reset_view()
    def monitor_changed(self,*_):
        bounds=ui.area(self)
        current=bounds.x,bounds.y,bounds.width,bounds.height
        if current!=self.workarea:
            self.workarea=current
            width,height=self.get_size()
            if width>bounds.width or height>bounds.height:
                self.resize(min(width,bounds.width),min(height,bounds.height))
        return False
    def scale_changed(self):
        self.queue_resize();self.map.queue_draw();self.perspective.queue_render()
        if self.playview.window:self.playview.resize()
    def editor_display(self):
        d=dialog("Editor display",self,410,180)
        body=pad(dialog_body(d),14);pack(body,label("Interface scale"))
        mode=pack(body,combo(ui.OPTIONS,ui.OPTIONS.index(ui.setting)))
        pack(body,label("Auto follows the desktop font. Percentages use a 14-pixel base at 100%."))
        d.add_button("Apply",Gtk.ResponseType.OK);d.show_all()
        if d.run()==Gtk.ResponseType.OK:
            try:ui.save(mode.get_active_text());self.scale_changed()
            except (OSError,ValueError) as exc:self.error(exc)
        d.destroy()
    def notice(self,s):self.status.set_text(s)
    def error(self,e):
        self.notice(str(e))
        d=Gtk.MessageDialog(transient_for=self,modal=True,message_type=Gtk.MessageType.ERROR,buttons=Gtk.ButtonsType.CLOSE,text="GPed")
        d.format_secondary_text(str(e));d.run();d.destroy()
    def region(self):
        regs=self.regions
        return regs[self.region_id] if regs else None
    def reset_view(self):
        self.k=source(self.p);self.regions=districts(self.k,self.p);self.selected="player";self.selection=("player",);self.asset=None;self.actor=None;self.actor_ref=None
        self.region_choice.remove_all()
        for i,r in enumerate(self.regions):
            name=self.p["districts"][i]["name"] if "districts" in self.p else f"Dome {i+1}"
            self.region_choice.append_text(f"{name}   ·   {r.columns} × {r.rows}")
        if not self.regions:self.region_choice.append_text("Orbital space")
        player=entities(self.p)["player"];where=location(self.regions,player["x"],player["z"])
        self.region_id=where[0] if where else 0;self.region_choice.set_active(self.region_id)
        self.set_tool("Select");self.refresh();GLib.idle_add(self.map.fit)
        if self.stack.get_visible_child_name()=="3d":self.perspective.frame("player")
        self.notice("Drag an object to move it. Middle-drag to pan. Scroll to zoom.")
    def switch_view(self):
        if self.stack.get_visible_child_name()=="plan":
            self.stack.set_visible_child_name("3d");self.view_button.set_label("Plan view")
            self.set_tool("Select");self.perspective.frame(self.selected);self.perspective.grab_focus()
            self.notice("3D camera   ·   Drag to look   ·   WASD move   ·   Q/E descend/rise   ·   Click a mesh or marker   ·   Shift-click extends selection")
        else:
            self.stack.set_visible_child_name("plan");self.view_button.set_label("3D view");self.map.grab_focus()
            self.notice("Plan view   ·   Drag to move   ·   Middle-drag to pan   ·   Scroll to zoom")
    def draw_overlay(self,w,cr):
        if self.perspective.failure or self.perspective.get_error():
            text_at(cr,15,25,str(self.perspective.failure or self.perspective.get_error()),13,"#f5b785");return
        for x,y,key,d in getattr(self.perspective,"pick",()):
            if not 0<x<w.get_allocated_width() or not 0<y<w.get_allocated_height() or key not in self.scene:continue
            o=self.scene[key];col=PALETTE[o.get("kind","prop")]
            colour(cr,col);cr.new_path();cr.set_line_width(1.6*ui.factor);cr.arc(x,y,ui.size(7 if key in self.selection else 3),0,math.tau);cr.stroke()
            if key==self.selected or (self.labels_on and (key in self.p["objects"] or key in self.p["props"])):
                text_at(cr,x+ui.size(10),y,o["name"],ui.size(11),col,True)
    def region_changed(self,w):
        if w.get_active()<0:return
        self.region_id=w.get_active()
        if hasattr(self,"scene"):self.refresh();self.map.fit()
    @staticmethod
    def layer(o):
        return {"player":"Actors","actor":"Actors","point":"Waypoints","prop":"Scenery","gate":"Gates","lamp":"Lamps","compound":"Scenery"}[o.get("kind","prop")]
    def shown(self,o):
        if not self.visible[self.layer(o)]:return False
        where=location(self.regions,o["x"],o["z"])
        if where and where[0]!=self.region_id:return False
        return True
    def layer_toggle(self,name,val,lock):
        (self.locked if lock else self.visible)[name]=val;self.refresh()
    def toggle_donors(self,val):
        self.include_donors=val;self.refresh()
    def view_option(self,key,val):
        setattr(self,key,val);self.map.queue_draw()
    def refresh(self):
        self.regions=districts(self.k,self.p)
        all_objects=entities(self.p)
        self.links=[]
        if self.p["logic"]=="custom":
            used={"player",*self.p["objects"]}
            for row in self.p["script"].splitlines():
                try:w=statement(row)
                except ValueError:continue
                refs=[t for t in w if t in all_objects];used.update(refs)
                if len(refs)>=2:self.links.append(tuple(refs[:2]))
            if not self.include_donors:all_objects={i:o for i,o in all_objects.items() if i in used}
        self.scene={**space_scene(self.k,self.p),**all_objects,**self.p["props"],**self.p.get("lamps",{})}
        for i,r in enumerate(self.regions):
            for kind,raw in (("gate",r.gate_records),("exit",r.link_records)):
                for j,values in enumerate(struct.iter_unpack("<3iBBH",raw)):
                    key=f"{i}/{kind}/{j}";x,y,z,width,dest,yaw=self.p["gates"].get(key,values)
                    self.scene["@"+key]=dict(kind="gate",name=f"{'Entrance' if kind=='gate' else 'Exit'} {j+1}",x=x,y=y,z=z,yaw=yaw,width=width,dest=dest)
        self.undo_btn.set_sensitive(bool(self.history));self.redo_btn.set_sensitive(bool(self.future))
        self.selection=tuple(k for k in self.selection if k in self.scene and self.shown(self.scene[k]))
        self.selected=self.selection[-1] if self.selection else None
        self.titlebar.set_text(self.p["title"]+("  •" if self.p!=self.saved else ""))
        self.set_title(f'{self.p["title"]} — GPed')
        self.refresh_list();self.inspector();self.map.queue_draw();self.perspective.queue_render()
    def refresh_list(self):
        self.refreshing=True;self.list_store.clear();query=self.search.get_text().strip().lower()
        for key,o in self.scene.items():
            if not self.shown(o) or query not in (o["name"]+" "+key).lower():continue
            it=self.list_store.append([key,o["name"]])
            if key in self.selection:self.list.get_selection().select_iter(it)
        self.refreshing=False
    def list_select(self,*_):
        if not self.refreshing:
            model,paths=self.list.get_selection().get_selected_rows()
            self.select_many([model[path][0] for path in paths],False)
    def select(self,key,sync=True):
        self.select_many([key] if key else [],sync)
    def select_many(self,keys,sync=True):
        self.selection=tuple(dict.fromkeys(k for k in keys if k in self.scene))
        self.selected=self.selection[-1] if self.selection else None
        if sync:self.refresh_list()
        self.inspector();self.map.queue_draw();self.perspective.queue_render()
    def pick_object(self,key,extend=False):
        if extend and key:
            self.select_many([k for k in self.selection if k!=key] if key in self.selection else [*self.selection,key])
        elif not extend:self.select(key)
    def focus(self):
        o=self.scene.get(self.selected)
        self.perspective.frame(self.selected)
        if o:self.map.cx=o["x"];self.map.cz=o["z"];self.map.zoom=max(self.map.zoom,.003);self.map.queue_draw()
    def frame_reference(self,key):
        o=entities(self.p).get(key)
        if not o:return
        if key not in self.scene:self.donors.set_active(True)
        where=location(self.regions,o["x"],o["z"])
        if where:self.region_choice.set_active(where[0])
        self.layer_eye[self.layer(o)].set_active(True)
        self.search.set_text("");self.select(key);self.focus()
    def change(self,fn):
        new=deepcopy(self.p)
        try:fn(new);validate(new)
        except (ValueError,KeyError,IndexError,TypeError,OSError,struct.error) as exc:self.error(exc);return False
        if new!=self.p:
            self.history.append(self.p);self.history=self.history[-80:];self.p=new;self.future.clear()
            self.backup()
        self.refresh();return True
    def undo(self,redo):
        a,b=(self.future,self.history) if redo else (self.history,self.future)
        if a:
            b.append(self.p);self.p=a.pop();self.sync_regions(self.region_id);self.refresh()
            self.backup()
    def backup(self):
        try:
            if self.p==self.saved:self.recovery.clear()
            else:self.recovery.write(self.p)
        except OSError as exc:self.notice(f"Unsaved recovery copy unavailable: {exc}")
    def recover(self):
        files=recovery.available()
        if not files:self.recover_button.hide();return
        d=dialog("Recover unsaved map",self,560,240)
        titles=[]
        for path in files:
            try:titles.append(json.loads(path.read_text())["title"])
            except (ValueError,KeyError,OSError):titles.append("Unreadable map")
        from datetime import datetime
        choices=pack(dialog_body(d),combo([f"{title}  ·  {datetime.fromtimestamp(f.stat().st_mtime):%d %b %H:%M}"
                                            for title,f in zip(titles,files)]))
        d.add_button("Recover",Gtk.ResponseType.OK);d.show_all()
        answer=d.run();path=files[choices.get_active()];d.destroy()
        if answer!=Gtk.ResponseType.OK or not self.discard():return
        try:
            claim=recovery.Recovery.claim(path)
            try:p=load(path)
            except Exception:
                claim.lock.close();raise
            self.install(p,None);self.recovery=claim;self.saved=None;self.refresh()
            self.notice("Recovered unsaved edits. Save as to choose the project location.")
        except (OSError,ValueError) as exc:self.error(exc)
    def set_tool(self,name):
        self.tool=name;self.switching_tool=True
        for n,b in self.tools.items():
            if b.get_active()!=(n==name):
                b.set_active(n==name)
        self.switching_tool=False
        if hasattr(self,"scene"):self.inspector();self.map.queue_draw()
    def snapped(self,x,z):
        s=self.snap
        return (int(round(x/s)*s),int(round(z/s)*s)) if s else (x,z)
    def next_id(self,p,prefix):
        used={*entities(p),*p["props"],*p.get("lamps",{})};i=1
        while prefix+str(i) in used:i+=1
        return prefix+str(i)
    def place(self,x,z):
        layer={"Paint":"Terrain","Scenery":"Scenery","Actor":"Actors","Waypoint":"Waypoints","Lamp":"Lamps"}[self.tool]
        if self.locked[layer] or not self.visible[layer]:self.notice(f"Show and unlock {layer} to place here.");return
        if self.tool=="Paint":
            hit=location(self.regions,x,z)
            if hit and hit[0]==self.region_id:
                reg,cell=hit;key=f"{reg}/{cell}"
                scale=getattr(self,"paint_scale",0)
                def stamp(p):
                    if scale==0:
                        p["cells"][key]=[self.brush,self.turn,self.rise]
                        p.get("details",{}).pop(key,None)
                    else:
                        m,f=detail_index(self.k,p,reg,cell,x,z,self.regions)
                        changes=p.setdefault("details",{}).setdefault(key,{})
                        if scale==1:
                            for i in range(4):changes.pop(f"f/{m}/{i}",None)
                            changes[f"m/{m}"]=[self.medium,self.turn,self.rise]
                        else:
                            changes[f"f/{m}/{f}"]=[self.fine,self.turn,self.over_height,self.over,self.over_turn]
                self.change(stamp)
            return
        x,z=self.snapped(x,z)
        if self.tool=="Scenery" and not self.asset:
            self.choose_asset();return
        if self.tool=="Actor" and self.actor is None:self.choose_actor();return
        prefix={"Scenery":"prop","Actor":"actor","Waypoint":"point","Lamp":"lamp"}[self.tool]
        key=self.next_id(self.p,prefix)
        o=dict(name=key,x=x,y=getattr(self,"place_y",0),z=z,yaw=0)
        def add(p):
            if self.tool=="Scenery":
                k,rid=resolve(self.asset,"SHP");p["props"][key]={**o,"asset":self.asset,"name":k.label(rid)}
            elif self.tool=="Lamp":
                p.setdefault("lamps",{})[key]={**o,"kind":"lamp","colour":32767,"radius":16384}
            elif self.tool=="Actor":
                p["objects"][key]={**o,"kind":"actor","template":self.actor}
                if self.actor_ref:
                    p["objects"][key].update(donor_actor=self.actor_ref, name=self.actor_ref)
                if p["logic"]=="custom":p["script"]=self.at_start(p["script"],f"Appear {key}")
            else:p["objects"][key]={**o,"kind":"point"}
        if self.change(add):self.select(key);self.notice(f"Placed {key}. Select to inspect or move it.")
    @staticmethod
    def at_start(script,action):
        lines=script.splitlines()
        for i,line in enumerate(lines):
            if statement(line)==["start"]:lines.insert(i+1,"  "+action);break
        return "\n".join(lines)+"\n"
    def edit_object(self,p,key,values):
        if key.startswith("@"):
            o=dict(self.scene[key],**values);p["gates"][key[1:]]=[o[f] for f in ("x","y","z","width","dest","yaw")]
        elif key in compounds(self.k):p.setdefault("orbitals",{}).setdefault(key,{}).update(values)
        elif key in p.get("lamps",{}):p["lamps"][key].update(values)
        elif key in p["props"]:p["props"][key].update(values)
        else:p["objects"].setdefault(key,{}).update(values)
    def move_selected(self,x,z):
        key=self.selected
        if key in self.scene:
            obj=self.scene[key];axis=self.axis.get_active()
            self.translate(0 if axis==2 else x-obj["x"],0,0 if axis==1 else z-obj["z"])
    def translate(self,dx,dy,dz):
        if not self.selection or any(self.locked[self.layer(self.scene[k])] for k in self.selection):
            self.notice("Unlock all selected layers to move this selection.");return
        def apply(p):
            for key in self.selection:
                obj=self.scene[key]
                self.edit_object(p,key,{a:obj[a]+d for a,d in zip("xyz",(dx,dy,dz)) if d})
        if dx or dy or dz:self.change(apply)
    def choose_asset(self):
        a=AssetChooser(self,"SHP").run()
        if a:self.asset=a;self.inspector()
    def choose_actor(self):
        from actors import mapping, link_actor
        from assets import AssetBank
        from media import media_key
        d = dialog("Choose actor template",self,590,520)
        body = pad(dialog_body(d),12)
        source = pack(body,combo(["Target kit","Other game"]))
        category = pack(body,combo(["Story","Bonus"]))
        number = pack(body,Gtk.SpinButton.new_with_range(1,35,1))
        number.set_value(1)
        view,store = listview()
        pack(body,scrolled(view,320,210),True)
        info = pack(body,label(""))
        use = d.add_button("Use actor",Gtk.ResponseType.OK)
        current = {}
        def inspect(*_):
            use.set_sensitive(False)
            current.clear()
            item = selected(view)
            if not item:return
            if source.get_active()==0:
                current.update(template=int(item), ref=None)
                info.set_text("Movement, weapons and audio use this target template.")
            else:
                try:
                    target = mapping(self.k,item)
                    link_actor(AssetBank(self.k),item,target)
                except (ValueError,KeyError,IndexError,OSError,struct.error) as exc:
                    info.set_text(str(exc) or type(exc).__name__);return
                current.update(template=target,ref=item)
                info.set_text(f"Target aircraft obj{target} supplies AI, weapons, effects and sound bank.")
            use.set_sensitive(True)
        def populate(*_):
            foreign = source.get_active()==1
            game = ("gp1" if self.k.game=="gp2" else "gp2") if foreign else self.k.game
            category.set_sensitive(foreign and game=="gp2")
            number.set_sensitive(foreign)
            mode = "bonus" if game=="gp2" and category.get_active()==1 else "story"
            # Clamping the kit number emits value-changed. Block it so one
            # change does not list every actor twice.
            number.handler_block(number_changed)
            try:number.set_range(1,35 if game=="gp1" else 15 if mode=="bonus" else 30)
            finally:number.handler_unblock(number_changed)
            store.clear();info.set_text("");use.set_sensitive(False)
            try:
                donor = kit(game,number.get_value_as_int(),mode) if foreign else self.k
                for key,o in donor.entities.items():
                    if o["kind"]=="actor":
                        ref = media_key(donor)+"/"+key if foreign else str(o["template"])
                        store.append([ref,key+"  ·  "+o["name"]])
            except (OSError,ValueError) as exc:info.set_text(str(exc))
        source.connect("changed",populate);category.connect("changed",populate)
        number_changed=number.connect("value-changed",populate)
        view.get_selection().connect("changed",inspect)
        populate();d.show_all()
        if d.run()==Gtk.ResponseType.OK and current:
            self.actor,self.actor_ref=current["template"],current["ref"]
        d.destroy();self.inspector()
    def duplicate(self):
        keys=list(self.selection);copies=[]
        if not keys:return
        if any(self.locked[self.layer(self.scene[k])] or self.scene[k].get("kind") in ("gate","player","compound") for k in keys):
            self.notice("Choose unlocked actors, points, scenery or lamps to duplicate.");return
        def apply(p):
            for key in keys:
                o=self.scene[key];new=self.next_id(p,"copy");copies.append(new)
                target="lamps" if key in p.get("lamps",{}) else "props" if key in p["props"] else "objects"
                values=dict(o,x=o["x"]+(self.snap or 2048),name=o["name"][:95]+" copy")
                p[target][new]=values
                if values.get("kind")=="actor" and p["logic"]=="custom":p["script"]=self.at_start(p["script"],f"Appear {new}")
        if self.change(apply):self.select_many(copies)
    def import_group(self):
        path=self.choose_file(False)
        if not path:return
        try:donor=load(path)
        except (ValueError,OSError) as exc:self.error(exc);return
        names=sorted(donor.get("placement_groups",{}))
        if not names:self.notice("The selected map has no saved placement groups.");return
        d=dialog("Import placement group",self,480,220)
        body=pad(dialog_body(d),12)
        choices=pack(body,combo(names))
        pack(body,label("Place the first member at the selected object or player start. Other members keep their relative positions."))
        d.add_button("Place group",Gtk.ResponseType.OK);d.show_all()
        reply=d.run();name=choices.get_active_text();d.destroy()
        if reply==Gtk.ResponseType.OK:self.place_group(donor,name)
    def place_group(self,donor,name):
        members=donor["placement_groups"][name]
        records={**entities(donor),**donor["props"],**donor.get("lamps",{})}
        target=self.scene.get(self.selected) or entities(self.p)["player"]
        copies=[]
        def apply(p):
            if any(k not in records or records[k].get("kind")=="player" for k in members):
                raise ValueError("Import groups of scenery, lamps, actors or waypoints. Player starts and orbital compounds belong to their kit.")
            first=records[members[0]]
            for key in members:
                item=records[key];kind=item.get("kind")
                layer=self.layer(item)
                if self.locked[layer] or not self.visible[layer]:raise ValueError(f"Show and unlock {layer} before importing.")
                if kind=="actor" and any(donor[field]!=p[field] for field in ("game","category","mission")):
                    raise ValueError("Import actors into a map built from the same game and mission kit.")
                if kind=="lamp" and not self.k.grid:raise ValueError("Import city lamps into an urban kit.")
                table="props" if key in donor["props"] else "lamps" if kind=="lamp" else "objects"
                new=self.next_id(p,"copy");copies.append(new)
                values={**item,**{a:target[a]+item[a]-first[a] for a in "xyz"}}
                if kind=="point":values.pop("template",None)
                p.setdefault(table,{})[new]=values
                if kind=="actor" and p["logic"]=="custom":p["script"]=self.at_start(p["script"],f"Appear {new}")
            groups=p.setdefault("placement_groups",{});new_name=name;number=2
            while new_name in groups:
                suffix=f" ({number})";new_name=name[:80-len(suffix)]+suffix;number+=1
            groups[new_name]=copies
        if self.change(apply):self.select_many(copies);self.focus()
    def delete(self):
        keys=set(self.selection)
        if not keys or any(self.locked[self.layer(self.scene[k])] for k in keys):return
        if any(k in self.k.entities or k in compounds(self.k) or k.startswith("@") for k in keys):
            self.notice("Delete works on project additions. The selection includes a kit placement.");return
        def remove(p):
            for key in keys:
                table=p["lamps"] if key in p.get("lamps",{}) else p["props"] if key in p["props"] else p["objects"]
                del table[key]
            for name,members in list(p.get("placement_groups",{}).items()):
                rest=[k for k in members if k not in keys]
                if rest:p["placement_groups"][name]=rest
                else:del p["placement_groups"][name]
            def retained(line):
                words=statement(line)
                return not(len(words)==2 and words[0]=="deploy" and words[1] in keys)
            p["script"]="\n".join(line for line in p["script"].splitlines() if retained(line))+"\n"
        if self.change(remove):self.select(None)
    def spin(self,parent,name,value,lo,hi,step=1):
        row=pack(parent,box());pack(row,label(name),True);w=Gtk.SpinButton.new_with_range(lo,hi,step);w.set_value(value);w.set_width_chars(8);pack(row,w);return w
    def inspector(self):
        for c in self.ins.get_children():c.destroy()
        i=self.ins;pack(i,label("Inspector","subheading"))
        if self.tool=="Paint" and self.k.grid:
            self.paint_scale=getattr(self,"paint_scale",0)
            scale=pack(i,combo(["City block · 131072","Sub-block · 32768","Pavement · 16384"],self.paint_scale))
            def level(w):
                self.paint_scale=w.get_active();self.inspector();self.map.queue_draw()
            scale.connect("changed",level)
            preview=Gtk.DrawingArea()
            if self.paint_scale==0:
                ui.request(preview,-1,140);pack(i,preview)
                def draw(w,cr):
                    from canvas import tile_image
                    size=min(w.get_allocated_width(),w.get_allocated_height())
                    cr.translate((w.get_allocated_width()-size)/2,0);cr.scale(size/256,size/256)
                    cr.translate(128,128);cr.rotate(self.turn*math.pi/2);cr.set_source_surface(tile_image(self.k,self.brush),-128,-128);cr.paint()
                preview.connect("draw",draw)
            attr=("brush","medium","fine")[self.paint_scale]
            hi=(self.k.block_count,self.k.grid[17] or 256,self.k.grid[19] or 256)[self.paint_scale]-1
            controls=[(("Block","Sub-block","Pavement")[self.paint_scale],attr,0,hi),("Quarter turns","turn",0,3)]
            if self.paint_scale<2:controls.append(("Height steps","rise",-32,31))
            else:controls.extend([("Upper road code","over",0,63),("Upper turns","over_turn",0,3),("Upper height","over_height",0,63)])
            for name,field,lo,hi in controls:
                val=max(lo,min(hi,getattr(self,field,0)));setattr(self,field,val)
                w=self.spin(i,name,val,lo,hi)
                w.connect("value-changed",lambda w,a=field:(setattr(self,a,w.get_value_as_int()),self.map.queue_draw(),preview.queue_draw()))
            pack(i,label(("Stamp the complete block, including buildings, roads and lights.",
                          "Replace one of the 16 sub-blocks in this block. Each height step is 2,048 units.",
                          "Replace one pavement tile. Upper road code 0 clears its overhead route.")[self.paint_scale]))
            if self.paint_scale==0:pack(i,button("Browse blocks…",self.blocks))
        elif self.tool in ("Scenery","Actor","Waypoint","Lamp"):
            if self.tool=="Scenery":
                pack(i,label(self.asset or "Choose a model from either game."))
                pack(i,button("Browse scenery…",self.choose_asset))
            elif self.tool=="Actor":
                pack(i,label(self.actor_ref or "Template "+str(self.actor) if self.actor is not None else "Choose a vehicle or mission actor."))
                pack(i,button("Browse actors…",self.choose_actor))
            w=self.spin(i,"Altitude",getattr(self,"place_y",2048),-8388607,8388607,256)
            self.place_y=w.get_value_as_int();w.connect("value-changed",lambda w:setattr(self,"place_y",w.get_value_as_int()))
            pack(i,label(f"Click the map to place a {self.tool.lower()}."))
        elif len(self.selection)>1:
            pack(i,label(f"{len(self.selection)} objects selected","subheading"))
            offsets=[self.spin(i,f"Move {axis}",0,-8388607,8388607) for axis in "XYZ"]
            pack(i,button("Apply offsets",lambda:self.translate(*(w.get_value_as_int() for w in offsets))))
            pack(i,button("Duplicate selection",self.duplicate))
            group=pack(i,Gtk.Entry());group.set_placeholder_text("Placement group name")
            def remember():
                name=group.get_text().strip()
                if name in self.p.get("placement_groups",{}):self.notice("Choose a new placement group name.");return
                self.change(lambda p:p.setdefault("placement_groups",{}).update({name:list(self.selection)}))
            pack(i,button("Save placement group",remember))
        elif self.selected in self.scene:
            key=self.selected;o=self.scene[key]
            pack(i,label(self.layer(o),"eyebrow"));pack(i,label(o["name"],"itemname"));pack(i,label(key,"coords"))
            fields={}
            if not key.startswith("@"):
                ent=Gtk.Entry();ent.set_text(o["name"]);pack(i,ent);fields["name"]=ent
            for f,n in (("x","X"),("y","Altitude"),("z","Z"),("yaw","Heading °")):
                value=o[f] if f!="yaw" else round(o[f]*360/65536,2)
                w=self.spin(i,n,value,0 if f=="yaw" else -8388607,359.99 if f=="yaw" else 8388607,.01 if f=="yaw" else 1);fields[f]=w
            if key in compounds(self.k):
                for f in ("pitch","roll"):fields[f]=self.spin(i,f.title()+" °",o[f]*360/65536,0,359.99,.01)
            if key in self.p.get("lamps",{}):
                fields["radius"]=self.spin(i,"Radius",o["radius"],1,65535)
                fields["colour"]=self.spin(i,"RGB555",o["colour"],0,32767)
            if key.startswith("@"):
                fields["dest"]=self.spin(i,"Dome index",o["dest"],0,len(self.regions)-1)
                fields["width"]=self.spin(i,"Width code",o["width"],0,255)
            def commit():
                vals={f:(w.get_text() if f=="name" else round(w.get_value()*65536/360)%65536 if f in ("yaw","pitch","roll") else w.get_value_as_int()) for f,w in fields.items()}
                self.change(lambda p:self.edit_object(p,key,vals))
            apply=pack(i,button("Apply properties",commit));apply.set_sensitive(not self.locked[self.layer(o)])
            if self.selected in self.p["props"]:
                pack(i,label(o["asset"],"coords"))
                pack(i,button("Replace model…",self.replace_prop))
            pack(i,button("Frame selection",self.focus))
            if o.get("kind") not in ("gate","player","compound"):
                pack(i,button("Duplicate",self.duplicate))
                if key not in self.k.entities:pack(i,button("Delete",self.delete))
            if o.get("kind") in ("player","actor") and self.p["logic"]=="custom":
                pack(i,button("Set navigation target…",lambda:self.link(key)))
        else:pack(i,label("Select an object to edit its placement and properties."))
        if self.p.get("placement_groups"):
            groups=pack(i,combo(sorted(self.p["placement_groups"])))
            def recall():
                keys=self.p["placement_groups"][groups.get_active_text()]
                if any(k in self.k.entities and k not in self.scene for k in keys):self.donors.set_active(True)
                first=self.scene[keys[0]];where=location(self.regions,first["x"],first["z"])
                if where:self.region_choice.set_active(where[0])
                for layer in {self.layer(self.scene[k]) for k in keys}:self.layer_eye[layer].set_active(True)
                self.select_many(keys);self.focus()
            pack(i,button("Select placement group",recall))
        pack(i,Gtk.Separator());pack(i,label("Map","subheading"))
        pack(i,label(("G-Police" if self.p["game"]=="gp1" else "Weapons of Justice")+f'  ·  {self.p["category"].title()} {self.p["mission"]}',"coords"))
        pack(i,button("Mission settings…",self.settings))
        pack(i,button("Import placement group…",self.import_group))
        if self.region():pack(i,button("Domes and gates…",self.domes))
        else:pack(i,button("Orbital sectors…",self.orbital_sectors))
        pack(i,button("Transfer material…",self.material))
        pack(i,button("Game libraries…",self.libraries))
        if self.selected in self.scene:
            pack(i,button("Find script uses",lambda:script_dialog(self,reference=self.selected)))
        pack(i,button("Editor display…",self.editor_display))
        pack(i,button("Mission debugger…",self.debugger))
        self.ins.show_all()
    def debugger(self):
        from play_debug import show
        show(self)
    def libraries(self):
        from libraries import configure
        if configure(self):self.notice("Library locations saved. Reopen GPed to load them.")
    def link(self,key):
        d=dialog("Navigation target",self,380,200);content=pad(dialog_body(d),12)
        candidates=[(k,o) for k,o in entities(self.p).items() if k!=key]
        c=pack(content,combo([f'{o["name"]}  ·  {k}' for k,o in candidates]))
        pack(content,label("Issue this navigation order at mission start. Later events can change it."))
        d.add_button("Set target",Gtk.ResponseType.OK);d.show_all()
        if d.run()==Gtk.ResponseType.OK and c.get_active()>=0:
            dest=candidates[c.get_active()][0]
            def update(p):
                lines=p["script"].splitlines();start=False;replacement=f"  Move {key} {dest}"
                for i,line in enumerate(lines):
                    words=statement(line)
                    if words==["start"]:start=True
                    if words[:1]==["when"]:start=False
                    if start and words[:2]==["navigate",key]:lines[i]=replacement;p["script"]="\n".join(lines)+"\n";return
                p["script"]=self.at_start(p["script"],replacement.strip())
            self.change(update)
        d.destroy()
    def replace_prop(self):
        if self.locked["Scenery"]:return
        a=AssetChooser(self,"SHP").run()
        if a:self.change(lambda p:p["props"][self.selected].update(asset=a))
    def material(self):
        target=AssetChooser(self,"TEX",self.k)
        for w in (target.game,target.route,target.num):w.set_sensitive(False)
        target.d.set_title("Choose the map material to replace")
        old=target.run()
        if not old:return
        other=AssetChooser(self,"TEX");other.d.set_title("Choose the replacement from either game")
        new=other.run()
        if new:self.change(lambda p:p["textures"].update({old.split("/")[-1]:new}))
    def blocks(self):
        from canvas import tile_image
        d=dialog("Terrain blocks",self,700,490);flow=Gtk.FlowBox();flow.set_max_children_per_line(8)
        flow.set_selection_mode(Gtk.SelectionMode.NONE)
        for idx in range(self.k.block_count):
            b=Gtk.Button();body=box(True,0);canvas=Gtk.DrawingArea();ui.request(canvas,64,64)
            def draw(w,cr,n=idx):
                side=min(w.get_allocated_width(),w.get_allocated_height())/256
                cr.scale(side,side);cr.set_source_surface(tile_image(self.k,n));cr.paint()
            canvas.connect("draw",draw);pack(body,canvas);pack(body,label(f"Block {idx}"));b.add(body)
            b.connect("clicked",lambda w,n=idx:(setattr(self,"brush",n),d.response(Gtk.ResponseType.OK)))
            flow.add(b)
        pack(d.get_content_area(),scrolled(flow),True);d.show_all();d.run();d.destroy();self.inspector()
    def sync_regions(self,idx):
        self.regions=districts(self.k,self.p);self.region_choice.remove_all()
        for n,r in enumerate(self.regions):
            name=self.p["districts"][n]["name"] if "districts" in self.p else f"Dome {n+1}"
            self.region_choice.append_text(f"{name}   ·   {r.columns} × {r.rows}")
        if not self.regions:self.region_choice.append_text("Orbital space")
        self.region_id=min(idx,max(0,len(self.regions)-1));self.region_choice.set_active(self.region_id)
    def orbital_sectors(self):
        from orbital import layout, sky_kits
        rows = deepcopy(layout(self.k, self.p))
        kits = sky_kits()
        names = list(kits)
        labels = [f"{k.category.title()} {k.number} · {k.route.title}" for k in kits.values()]
        d = dialog("Orbital sectors", self, 530, 500)
        body = pad(dialog_body(d), 14)
        choice = pack(body, combo([f"Sector {i+1}" for i in range(len(rows))] + ["New sector…"]))
        fields = {a:self.spin(body, "Centre " + a.upper(), 0, -8388607, 8388607) for a in "xyz"}
        fields["radius"] = self.spin(body, "Sector radius (axis half-extent)", 100000, 1, 8388607)
        from space_assets import orbital_radius
        reach=pack(body,label(""))
        def show_reach(widget):
            reach.set_text(f"Flight and collision radius  {orbital_radius(widget.get_value_as_int()):,}")
        fields["radius"].connect("value-changed",show_reach)
        show_reach(fields["radius"])
        pack(body, label("Sky background"))
        sky = pack(body, combo(labels))
        pack(body, label("Star catalogue · all PAL orbital kits share 371 stars"))
        stars = pack(body, combo(labels))
        remove = d.add_button("Remove sector", 2)
        apply = d.add_button("Apply", Gtk.ResponseType.OK)
        def populate(*_):
            i = choice.get_active()
            new = i == len(rows)
            row = dict(rows[0], **{a:self.scene["player"][a] for a in "xyz"}, radius=100000) if new else rows[i]
            for a, widget in fields.items():
                widget.set_value(row[a])
            sky.set_active(names.index(row["background"]))
            stars.set_active(names.index(row["stars"]))
            remove.set_sensitive(not new and len(rows)>1)
            apply.set_label("Add sector" if new else "Apply")
            feedback.set_text("")
        feedback = pack(body,label(""))
        choice.connect("changed",populate)
        populate()
        d.show_all()
        while True:
            answer = d.run()
            if answer not in (2,Gtk.ResponseType.OK):
                break
            edited = deepcopy(rows)
            i = choice.get_active()
            if answer == 2:
                del edited[i]
            else:
                row = {a:w.get_value_as_int() for a,w in fields.items()}
                row.update(source=rows[i]["source"] if i<len(rows) else None,
                           background=names[sky.get_active()],stars=names[stars.get_active()])
                edited[i:i+1] = [row]
            candidate = dict(self.p, sectors=edited)
            try:
                validate(candidate)
            except ValueError as exc:
                feedback.set_text(str(exc))
                continue
            self.change(lambda p:p.update(sectors=edited))
            break
        d.destroy()

    def domes(self):
        from districts import add_dome,connect
        d=dialog("Domes and gates",self,450,400);b=pad(dialog_body(d),14);b.set_spacing(8)
        pack(b,label("New dome","subheading"))
        name=pack(b,Gtk.Entry());name.set_text(f"Dome {len(self.regions)+1}")
        width=self.spin(b,"Columns",6,3,32);height=self.spin(b,"Rows",6,3,32)
        tile=self.spin(b,"Initial block",0,0,self.k.block_count-1)
        ceiling=self.spin(b,"Ceiling",196608,8192,500000,2048)
        pack(b,label("Place against current dome"))
        site=pack(b,combo(["North wall","East wall","South wall","West wall"],1))
        pack(b,button("Add dome",lambda:d.response(1)))
        pack(b,label(f"Connect dome {self.region_id+1}","subheading"))
        dest=pack(b,combo([f"Dome {n+1}" for n in range(len(self.regions))],(self.region_id+1)%len(self.regions)))
        wall=pack(b,combo(["North wall","East wall","South wall","West wall"]))
        h=self.spin(b,"Gate altitude",10240,0,196608,2048)
        connectbtn=pack(b,button("Create two-way gate",lambda:d.response(2)));connectbtn.set_sensitive(len(self.regions)>1)
        d.show_all();result=d.run()
        if result==1:
            target=len(self.regions)
            if self.change(lambda p:add_dome(p,self.k,name.get_text(),width.get_value_as_int(),height.get_value_as_int(),tile.get_value_as_int(),ceiling.get_value_as_int(),self.region_id,site.get_active())):
                self.sync_regions(target);self.map.fit()
        elif result==2:self.change(lambda p:connect(p,self.k,self.region_id,dest.get_active(),wall.get_active(),h.get_value_as_int()))
        d.destroy()
    def settings(self):
        d=dialog("Mission settings",self);b=pad(dialog_body(d),14);b.set_spacing(8)
        pack(b,label("Mission title"));title=pack(b,Gtk.Entry());title.set_text(self.p["title"])
        pack(b,label("Briefing"));brief=Gtk.TextView();brief.set_wrap_mode(Gtk.WrapMode.WORD_CHAR)
        brief.get_buffer().set_text(self.p["briefing"]);pack(b,scrolled(brief,-1,85),True)
        logic=pack(b,combo(["Custom mission events","Original mission events"],int(self.p["logic"]=="original")))
        sky=None
        if self.region() and self.k.game=="gp2":
            pack(b,label(f"Sky colour · dome {self.region_id+1}"))
            sky=pack(b,Gtk.ColorButton());col=Gdk.RGBA()
            col.parse("#"+"".join(f"{c:02x}" for c in self.p["skies"].get(str(self.region_id),self.region().sky)));sky.set_rgba(col)
        d.add_button("Apply",Gtk.ResponseType.OK);d.show_all()
        if d.run()==Gtk.ResponseType.OK:
            def apply(p):
                buf=brief.get_buffer();p.update(title=title.get_text(),briefing=buf.get_text(*buf.get_bounds(),True),logic="original" if logic.get_active() else "custom")
                if p["logic"]=="custom" and self.p["logic"]=="original" and "survey" not in entities(p):
                    p["script"]='objective 1 "Finish the patrol."\nStartup\n  ObjectiveAvailable 1\n'
                if sky:
                    col=sky.get_rgba();p["skies"][str(self.region_id)]=[round(255*v) for v in (col.red,col.green,col.blue)]
            self.change(apply)
        d.destroy()
    def check(self):
        try:
            from build import linked_assets
            validate(self.p);bank=linked_assets(self.p)
            self.notice(f"Check passed  ·  {len(self.p['props'])} placed props  ·  {len(self.p['cells'])} painted cells  ·  {len(bank.changed)} linked resources")
        except Exception as e:self.error(e)
    def discard(self):
        if self.p==self.saved:return True
        d=Gtk.MessageDialog(transient_for=self,modal=True,message_type=Gtk.MessageType.QUESTION,text="Save your changes?")
        d.add_button("Cancel",Gtk.ResponseType.CANCEL);d.add_button("Discard",Gtk.ResponseType.NO);d.add_button("Save",Gtk.ResponseType.YES)
        result=d.run();d.destroy()
        return result==Gtk.ResponseType.NO or (result==Gtk.ResponseType.YES and self.save())
    def new(self):
        d=dialog("Create map",self);b=pad(dialog_body(d),14);b.set_spacing(7)
        g=pack(b,combo(["G-Police","G-Police 2 · Weapons of Justice"],1))
        cat=pack(b,combo(["Story mission kit","Bonus mission kit"]))
        n=self.spin(b,"Mission",1,1,30)
        def update(*_):
            pc=g.get_active()==0;cat.set_sensitive(not pc);n.set_range(1,35 if pc else 15 if cat.get_active() else 30)
        g.connect("changed",update);cat.connect("changed",update)
        mode=pack(b,combo(["New mission on source terrain","New mission with a cleared city","Edit original mission"]))
        pack(b,label("A kit supplies the native vehicle, sounds, road blocks and actor templates."))
        d.add_button("Create",Gtk.ResponseType.OK);d.show_all();result=d.run()
        try:
            if result==Gtk.ResponseType.OK:
                p=create("gp1" if g.get_active()==0 else "gp2",int(n.get_value()),"bonus" if cat.get_active() and g.get_active() else "story",
                         original=mode.get_active()==2,blank=mode.get_active()==1)
                if mode.get_active()==1 and not source(p).regions:raise ValueError("Choose an urban mission for a cleared city")
                validate(p)
                if self.discard():self.install(p,None)
        except Exception as e:self.error(e)
        d.destroy()
    def install(self,p,path):
        self.debug=None
        self.recovery.clear()
        self.p=p;self.path=path;self.saved=deepcopy(p);self.history=[];self.future=[];self.reset_view()
    def choose_file(self,writing):
        action=Gtk.FileChooserAction.SAVE if writing else Gtk.FileChooserAction.OPEN
        d=Gtk.FileChooserDialog(title="Save map" if writing else "Open map",transient_for=self,action=action)
        d.add_button("Cancel",Gtk.ResponseType.CANCEL);d.add_button("Save" if writing else "Open",Gtk.ResponseType.OK)
        filt=Gtk.FileFilter();filt.set_name("GPed map projects");filt.add_pattern("*.gped");d.add_filter(filt)
        d.set_current_folder(str(self.path.parent if self.path else ROOT/"examples/gped"))
        if writing:
            d.set_do_overwrite_confirmation(True)
            d.set_current_name(self.path.name if self.path else "Untitled.gped")
        while d.run()==Gtk.ResponseType.OK:
            name=d.get_filename()
            if not name:break
            path=Path(name)
            if writing and path.suffix.lower()!=".gped":
                d.set_current_name(path.name+".gped")
                if Path(name+".gped").exists():continue
                path=Path(name+".gped")
            d.destroy()
            return path
        d.destroy()
    def open(self):
        path=self.choose_file(False)
        if not path:return
        try:
            p=load(path)
            if self.discard():self.install(p,path)
        except Exception as e:self.error(e)
    def save(self,as_new=False):
        path=self.choose_file(True) if as_new or self.path is None else self.path
        if not path:return False
        try:save(path,self.p)
        except Exception as e:self.error(e);return False
        self.saved=deepcopy(self.p);self.recovery.clear();self.path=path;self.refresh();self.notice(f"Saved {path}");return True
    def restart(self):
        self.restart_requested=True;self.stop()
    def play(self):
        if self.child:
            self.stop();return
        try:
            validate(self.p);self.playview.start()
            base=ROOT/".local/gped/sessions";base.mkdir(parents=True,exist_ok=True)
            self.session=tempfile.TemporaryDirectory(prefix="play-",dir=base)
            self.run_dir=Path(self.session.name)
            save(self.run_dir/"snapshot.gped",self.p,private=True)
            from play_debug import PlayDebug
            self.debug=PlayDebug(self.p)
            self.log=(self.run_dir/"play.log").open("w")
            self.log_seen=0;self.log_partial=b"";self.play_status=None
            worker_env=os.environ.copy()
            worker_env["GPED_PLAYTEST_STATE"]=str(self.run_dir/"mission-state.json")
            if self.playview.bridge:worker_env.update(self.playview.bridge.env)
            elif self.playview.display is not None:worker_env["SDL_VIDEODRIVER"]="x11"
            self.child=subprocess.Popen([sys.executable,str(ROOT/"GPed"),"--session",str(self.run_dir/"snapshot.gped")],
                                        stdout=self.log,stderr=subprocess.STDOUT,start_new_session=True,env=worker_env)
            self.play_btn.set_label("■  Stop test");self.notice(" ".join(filter(None,("Building a private playtest…",self.playview.fallback))))
            GLib.timeout_add(350,self.poll)
        except Exception as e:
            self.abandon_play();self.error(e)
    def abandon_play(self):
        """Release a playtest that failed before its worker started."""
        if self.child:return
        self.playview.release();self.root_stack.set_visible_child_name("editor")
        if getattr(self,"log",None):self.log.close();self.log=None
        if self.debug:self.debug.close()
        if getattr(self,"session",None):self.session.cleanup();self.session=None
    def poll(self):
        if not self.child:return False
        result=self.child.poll()
        self.debug.sample(self.child.pid,self.run_dir)
        logfile=self.run_dir/"play.log"
        with logfile.open("rb") as f:
            size=os.fstat(f.fileno()).st_size
            # Scan everything written since the last poll. The players can log
            # several kilobytes at startup, which pushed the worker's status
            # line (including the first game's Level Select instruction) out
            # of a fixed-size tail before the first poll.
            f.seek(self.log_seen);fresh=self.log_partial+f.read(size-self.log_seen);self.log_seen=size
            f.seek(max(0,size-6000));log=f.read().decode(errors="replace")
        lines=fresh.split(b"\n");self.log_partial=lines.pop()[-4096:]
        status=next((line for line in reversed(lines) if line.startswith(b"GPed ")),None)
        if status is not None:self.play_status=status.decode(errors="replace").rstrip("\r")
        if result is None:
            self.playview.find(self.child.pid)
            # Keep the reason for a separate game window beside worker progress.
            if status is not None:self.notice(" ".join(filter(None,(self.play_status,self.playview.fallback))))
            return True
        self.debug.close()
        self.child=None;self.playview.release();self.root_stack.set_visible_child_name("editor");self.log.close();self.play_btn.set_label("▶  Play map")
        (self.perspective if self.stack.get_visible_child_name()=="3d" else self.map).grab_focus()
        if result not in (0,-signal.SIGTERM,-signal.SIGKILL):
            keep=ROOT/".local/gped"/("error-"+self.run_dir.name+".log")
            import shutil
            shutil.copyfile(logfile,keep);self.error(f"{log.strip().splitlines()[-1:] or result}\nFull log: {keep}")
        else:self.notice("Playtest ended. Map edits are ready to continue.")
        self.session.cleanup()
        if self.restart_requested:self.restart_requested=False;GLib.idle_add(self.play)
        return False
    def stop(self):
        if self.child and self.child.poll() is None:
            # The worker may exit between poll and kill.
            try:os.killpg(self.child.pid,signal.SIGTERM)
            except ProcessLookupError:pass
            try:self.child.wait(2)
            except subprocess.TimeoutExpired:
                try:os.killpg(self.child.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                self.child.wait()
    def closing(self,*_):
        if not self.discard():return True
        if self.child:self.stop();self.poll()
        self.recovery.clear()
        return False
    def key(self,_w,event):
        name=Gdk.keyval_name(event.keyval) or "";ctrl=bool(event.state&Gdk.ModifierType.CONTROL_MASK)
        if self.child and self.root_stack.get_visible_child_name()=="test":
            if name=="Escape" and ctrl:self.stop();return True
            return False
        shift=bool(event.state&Gdk.ModifierType.SHIFT_MASK)
        if ctrl and name.lower() in ("s","o","n"):
            {"s":lambda:self.save(shift),"o":self.open,"n":self.new}[name.lower()]();return True
        if isinstance(self.get_focus(),(Gtk.Entry,Gtk.TextView)):return False
        if ctrl and name.lower() in ("z","y"):self.undo(shift or name.lower()=="y");return True
        if ctrl and name.lower()=="d":self.duplicate();return True
        if name=="Tab" and self.get_focus() in (self.perspective,self.map):self.switch_view();return True
        if name=="F5":self.play();return True
        if name=="Delete":self.delete();return True
        if name=="Home":self.map.fit();return True
        if name=="Escape":self.set_tool("Select");return True
        return False
