"""Compile a project into a fresh, disposable native playtest directory."""
import configparser
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import textwrap
from media import ROOT, PC_ROOT, PC_DATA, CUE, GP2_BINARY, pc, pal, resolve
from assets import AssetBank
from mission import script_bytes
from project import entities,source,validate
from terrain import rebuild

from disc_assets import MissionDisc

class OverlayDisc(MissionDisc):
    """Original reader API over a private copy of one group's changed records."""
    def __init__(self,k,changes):
        src=pal()
        self.track=src.track;self.files=src.files
        self.archive=bytearray(src.archive)
        self.entries=dict(k.binding);self.target=k.group
        for rid,(data,refs,flags) in changes.items():
            pos=len(self.archive)
            self.archive.extend(struct.pack("<5I",0,len(data),0,flags,len(refs))+data)
            self.archive.extend(struct.pack(f"<{len(refs)}I",*refs))
            self.entries[rid]=(pos,len(data))
    def group(self,g):return self.entries if g==self.target else pal().group(g)


def copy_file(src,dst):
    subprocess.run(["cp","--reflink=auto","--",str(src),str(dst)],check=True)


def compile_gp2(k,p,changes,stage,sector_skies=None):
    from import_mission import prepare
    from world_assets import export_world
    from collision_assets import export_collision
    from steering_assets import export_roads
    from ambient_traffic_assets import export_ambient
    base=prepare(CUE,ROOT/".local/native-mission",k.category,k.number)
    out=stage/"mission"
    # Reflink when available. The native exporters may replace several sidecars.
    subprocess.run(["cp","-R","--reflink=auto","--",str(base),str(out)],check=True)
    for rid in (k.script_id,k.objective_id):
        if rid in changes:(out/f"{rid}.bin").write_bytes(changes[rid][0])
    (out/"mission.txt").write_text(f'{p["title"]}\n{k.script_id} {k.objective_id}\n',encoding="utf-8")
    if p["logic"]=="custom":
        (out/"briefing.txt").write_text(p["briefing"],encoding="utf-8")
        (out/"debrief.txt").write_text(p["title"]+"\n",encoding="utf-8")
    # Geometry also depends on class-6 MOB replacements. Any edited placement
    # keeps the full export path. A pure event/text edit can use the kit sidecars.
    if not p["objects"] and changes.keys()<={k.script_id,k.objective_id}:
        return out
    disc=OverlayDisc(k,changes)
    unified = p["version"] == 2
    if unified:
        from custom_maps import prepare_custom
        prepare_custom(p, k, disc, out)
    export_world(disc,out/"world.bin",k.route,sector_skies=sector_skies)
    if unified or any("donor_actor" in o for o in p["objects"].values()):
        from hierarchy_assets import export_hierarchies
        from steering_assets import export_mounts
        export_hierarchies(disc,k.group,out/"hierarchy.bin")
        export_mounts(disc,out,k.group)
    export_collision(disc,k.group,k.grid_id,out/"collision.bin")
    if unified:
        from steering_assets import export_steering
        from cockpit_assets import export_cockpit_completion
        export_steering(disc, out, k.route)
        export_cockpit_completion(out / "cockpit-completion.bin", disc=disc, group=k.group)
    elif k.grid:
        export_roads(disc,out,k.route)
    if k.grid:
        export_ambient(disc,out,k.route)
    return out


def compile_gp1(k,p,changes,stage):
    archive=pc()
    out=stage/"data";out.mkdir()
    # Only installed game media enter this view, never player settings or saves.
    media={".MPG",".RDT",".RDA",".RDI",".RDR",".RDX",".DA",".BMP",".HLP",".TAG",".CFG"}
    for f in PC_DATA.iterdir():
        if f.is_file() and f.suffix.upper() in media:
            if f.name.upper() in ("RES.RDA","RES.RDT","GPOLICE.CFG"):
                copy_file(f,out/f.name.upper())
            else:(out/f.name.upper()).symlink_to(f.resolve())
    root=bytearray((out/"RES.RDA").read_bytes())
    edits={k.group:changes}
    if p["logic"]=="custom":
        brief_group=archive.ids[f"RDA Brief{k.number}"]
        brief_id=archive.ids[f"FEB Brief{k.number}"]
        original,refs,meta=archive.record(archive.group(brief_group)[brief_id])
        from mission import Buffer
        brief=Buffer(original)
        # FEB section 1 points at a counted array of wrapped briefing lines.
        count,_,table=struct.unpack_from("<HHI",original)
        sections=struct.unpack_from(f"<{count}I",original,table)
        entry=next((entry for entry in sections if struct.unpack_from("<I",original,entry+4)[0]==1),None)
        if entry is None:raise ValueError("This PC kit has no text briefing section")
        lines=[p["title"],""]+[line for paragraph in p["briefing"].splitlines()
                              for line in (textwrap.wrap(paragraph,44) or [""])]
        strings=[brief.append_record(line.encode("latin1")+b"\0") for line in lines]
        brief.put("I",entry,brief.words([len(strings),*strings]))
        edits[brief_group]={brief_id:(brief,refs,meta[1]),k.objective_id:changes[k.objective_id]}
    elif k.objective_id in changes:
        edits[archive.ids[f"RDA Brief{k.number}"]]={k.objective_id:changes[k.objective_id]}
    with (out/"RES.RDT").open("ab") as target:
        def append(data,refs,flags,reserved=0):
            target.write(bytes((-target.tell())%4))
            loc=target.tell()*16+5
            target.write(struct.pack("<5I",loc,len(data),reserved,flags,len(refs)))
            target.write(data);target.write(struct.pack(f"<{len(refs)}I",*refs))
            return loc
        for group_id,replacements in edits.items():
            group_data,group_refs,group_meta=archive.record(archive.root[group_id])
            group=bytearray(group_data);max_id=max(replacements)
            if len(group)<20+max_id*4:
                # OEM RDA slots use tagged value 1 for unbound resources.
                # Group unload treats an untagged entry as a loaded pointer.
                missing=max_id+1-(len(group)-16)//4
                group.extend(struct.pack("<I",1)*missing)
                struct.pack_into("<I",group,8,(len(group)-16)//4)
            for rid,(data,refs,flags) in replacements.items():
                struct.pack_into("<I",group,16+4*rid,append(data,refs,flags))
            total=sum(len(replacements[i][0]) if i in replacements else len(archive.record(v)[0])
                      for i,v in enumerate(archive.table(group)) if v>257 and v&3==1)
            struct.pack_into("<I",group,12,total)
            struct.pack_into("<I",root,16+4*group_id,append(group,group_refs,group_meta[1],group_meta[0]))
    (out/"RES.RDA").write_bytes(root)
    return out


def compile_project(p,stage):
    from custom_maps import require_games
    require_games()
    validate(p)
    stage=Path(stage).resolve()
    if stage.exists() and any(stage.iterdir()):raise ValueError("Build destination must be empty")
    stage.parent.mkdir(parents=True,exist_ok=True)
    k=source(p);bank=linked_assets(p)
    with tempfile.TemporaryDirectory(dir=stage.parent,prefix=".gped-build-") as temp:
        work=Path(temp)/"package";work.mkdir()
        if k.game == "gp2":
            out = compile_gp2(k,p,bank.changed,work, getattr(bank,"sector_skies",None))
        else:
            out = compile_gp1(k,p,bank.changed,work)
        work.rename(stage)
        return stage/out.name


def linked_assets(p):
    k=source(p);bank=AssetBank(k)
    if p["version"]==2:
        from custom_maps import check_objectives
        check_objectives(p,k)
    def replace(rid,pair):
        flags=(pal().resource_type(k.group,rid)<<16 if k.game=="gp2" else pc().record(k.binding[rid])[2][1])
        bank.changed[rid]=(*pair,flags)
    for key,ref in p["textures"].items():bank.texture(*resolve(ref,"TEX"),replace=int(key))
    terrain_edits=("districts","cells","gates","skies","props","details","lamps")
    if k.grid and (p["fill"] is not None or any(p.get(key) for key in terrain_edits)):
        replace(k.grid_id,rebuild(k,p,bank))
    elif not k.grid and k.game=="gp2" and (p["props"] or p.get("orbitals") or "sectors" in p):
        from orbital import rebuild_space, link_backgrounds
        if "sectors" in p:
            bank.sector_skies = link_backgrounds(k,p,bank)
        replace(8727,rebuild_space(k,p,bank))
    from actors import link_actor
    models = {key:link_actor(bank,o["donor_actor"],o["template"])
              for key,o in p["objects"].items() if "donor_actor" in o}
    script,refs,mot=script_bytes(k,p,entities(p),models)
    replace(k.script_id,(script,refs))
    if mot is not None:replace(k.objective_id,(mot,[]))
    return bank


def launch_spec(p,stage,replay=None,captures=None,*,player=False):
    stage=Path(stage).resolve();home=stage/"home";cfgdir=home/"config"
    cfgdir.mkdir(parents=True,exist_ok=True);(stage/"saves").mkdir(exist_ok=True)
    env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(cfgdir),XDG_DATA_HOME=str(home/"data"),
             XDG_STATE_HOME=str(home/"state"),XDG_CACHE_HOME=str(home/"cache"))
    if p.get("game", "gp2") == "gp2":
        exe=GP2_BINARY
        ini=cfgdir/"GPoliceWOJ.ini"
        if player:
            from libraries import xdg
            ini=xdg("XDG_CONFIG_HOME",".config")/"gped/CustomMaps.ini"
            ini.parent.mkdir(parents=True,exist_ok=True)
        if not player or not ini.exists():
            ini.write_text("[Config]\nVersion = 1\n[Display]\nResolutionMode = fixed\nWidth = 1024\nHeight = 768\nFullscreen = false\n[CRT]\nEnabled = false\n")
        if p["version"] == 2:
            from custom_maps import hud_layout
            (stage / "mission/custom-hud.txt").write_text(hud_layout())
        env["WOJ_CONFIG"]=str(ini)
        cmd=[exe,"--config",ini,stage/"mission","flight",replay or "",captures or ""]
    else:
        exe=PC_ROOT/"build/gpolice-native"
        ini=cfgdir/"GPoliceNative.ini"
        cfg=configparser.ConfigParser(interpolation=None);cfg.optionxform=str
        template=PC_ROOT/"config/GPoliceLegacy.ini"
        if not cfg.read(template,encoding="utf-8"):raise ValueError(f"Missing first-game player settings template {template}. Check the G-Police native port folder in Game libraries.")
        for section in ("Display","Debug","DebugKey","HUD","Frontend"):
            if section not in cfg:cfg.add_section(section)
        cfg["Display"].update({"ResolutionMode":"fixed","Width":"1024","Height":"768","Fullscreen":"false"})
        cfg["Debug"]["LevelSelection"]="true";cfg["DebugKey"]["Levels"]="38"
        # Host packs are adjacent to the explicit private INI. Use the original UI.
        cfg["HUD"]["Style"]="original";cfg["Frontend"]["Style"]="original"
        with ini.open("w") as f:cfg.write(f)
        env.update(GP_AUTOPLAY="1",GP_NATIVE_CONFIG=str(ini))
        cmd=[exe,PC_ROOT/"local/original-v2.gpn",stage/"data",stage/"saves",ini]
    if not exe.is_file():raise ValueError(f"Missing native game executable {exe}")
    return list(map(str,cmd)),env
