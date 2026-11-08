#!/usr/bin/env python3
"""Read a mod install's controls; install once into a separate native save overlay."""
import argparse
import configparser
import hashlib
import json
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
ACTIONS=('Pitch_Down','Pitch_Up','Left','Right','Fire','Increase_Thrust','Decrease_Thrust',
         'Airbrake','Scan','Hover_Up','Hover_Down','Change_View','Weapon_Select_Up','Weapon_Select_Down')
MOUSE=('PitchDown','PitchUp','TurnLeft','TurnRight','Fire','IncreaseThrust','DecreaseThrust',
       'Airbrake','Scan','HoverUp','HoverDown','ChangeView','WeaponSelectUp','WeaponSelectDown','StrafeLeft','StrafeRight')

def named(directory,name):
    found=[p for p in directory.iterdir() if p.name.casefold()==name.casefold() and p.is_file()]
    if len(found)!=1:raise ValueError(f'Expected exactly one {name} in {directory}')
    return found[0]

def extract(directory):
    cfg=named(directory,'GPolice.cfg');ini=named(directory,'GPoliceMod.ini')
    cfg_bytes=cfg.read_bytes();ini_bytes=ini.read_bytes()
    prefs=configparser.ConfigParser(interpolation=None,inline_comment_prefixes=(';',))
    prefs.read_string(ini_bytes.decode('utf-8-sig'))
    keyboard={}
    for action in ACTIONS:
        found=re.findall(r'(?mi)^Kb_'+action+r'\s*=\s*(KEY_\w+)\s*$',cfg_bytes.decode('ascii'))
        if len(found)!=1:raise ValueError('Missing/duplicate keyboard action '+action)
        keyboard[action]=found[0]
    if prefs.getboolean('Controls','ApplyKeyboard',fallback=False):
        for action in ACTIONS:keyboard[action]=prefs.get('Keyboard',action,fallback=keyboard[action]).strip()
    options={}
    for field,default in [('Enabled',False),('InvertY',False),('Buttons',True),('CaptureFlightMouse',True)]:
        options[field]=int(prefs.getboolean('Mouse',field,fallback=default))
    for field,default,lo,hi in [('SensitivityX',100,1,400),('SensitivityY',100,1,400),('WheelStepMilliseconds',180,60,500)]:
        try:value=prefs.getint('Mouse',field,fallback=default)
        except ValueError:value=default
        options[field]=value if lo<=value<=hi else default
    bindings=[prefs.getint('MouseBindings',a,fallback=1 if i==4 else 2 if i==8 else 0) for i,a in enumerate(MOUSE)]
    used=set()
    for i,v in enumerate(bindings):
        if v<0 or v>10 or v in used:bindings[i]=0
        elif v:used.add(v)
    strafe={'enabled':prefs.getboolean('Strafe','Enabled',fallback=False),
            'left':prefs.get('Strafe','Left',fallback='KEY_Q'),
            'right':prefs.get('Strafe','Right',fallback='KEY_E')}
    return {'version':1,'keyboard':keyboard,'mouse':options,'mouse_bindings':bindings,'strafe':strafe,
            'source_sha256':{'cfg':hashlib.sha256(cfg_bytes).hexdigest(),'ini':hashlib.sha256(ini_bytes).hexdigest()}}

def atomic_new(path,data):
    with path.open('xb') as f:f.write(data)

def install(profile_path,data,saves):
    """One migration per overlay, preserving later native Control Setup edits."""
    data=data.resolve(strict=True);saves=saves.resolve(strict=True)
    if data==saves or data in saves.parents or saves in data.parents:raise ValueError('Assets and saves must be separate')
    marker=saves/'.native-controls-import.json'
    if marker.exists():return {'already_imported':True}
    p=json.loads(profile_path.read_text())
    if p.get('version')!=1:raise ValueError('Unsupported controls profile version')
    cfgs=[f for f in saves.iterdir() if f.name.casefold()=='gpolice.cfg']
    if len(cfgs)>1:raise ValueError('Ambiguous native configuration')
    destination=cfgs[0] if cfgs else saves/'GPOLICE.CFG'
    if destination.is_symlink():raise ValueError('Native configuration must not be a symlink')
    before=destination.read_bytes() if destination.exists() else b''
    source=before or (ROOT/'config/native-default.cfg').read_bytes()
    for action in ACTIONS:
        token=p['keyboard'][action]
        if not re.fullmatch(r'KEY_[A-Z0-9_]+',token):raise ValueError('Invalid control token')
        pattern=rb'(?m)^(Kb_'+action.encode()+rb'[ \t]*=[ \t]*)KEY_\w+'
        source,count=re.subn(pattern,lambda m:m[1]+token.encode(),source)
        if count!=1:raise ValueError('Missing/duplicate native action '+action)
    source,count=re.subn(rb'(?m)^(Primary_Controller[ \t]*=[ \t]*)\w+',rb'\g<1>KEYBOARD',source)
    if count!=1:raise ValueError('Missing native controller')
    # The original table itself is the authoritative token->scan mapping. The
    # host resolves these two strafe tokens only after that table is loaded.
    options='Version=1\n'+''.join(f'{k}={int(v)}\n' for k,v in p['mouse'].items())
    options+=''.join(f'Button{i}={int(v)}\n' for i,v in enumerate(p['mouse_bindings']))
    options+=f"StrafeEnabled={int(p['strafe']['enabled'])}\nStrafeLeft={p['strafe']['left']}\nStrafeRight={p['strafe']['right']}\n"
    backup=saves/'.native-controls-before.cfg'
    for path in (backup,saves/'.native-controls.ini',saves/'.native-controls.cfg.tmp'):
        if path.exists() or path.is_symlink():raise ValueError('Incomplete previous controls migration: '+path.name)
    atomic_new(backup,before)
    atomic_new(saves/'.native-controls.ini',options.encode())
    atomic_new(saves/'.native-controls.cfg.tmp',source)
    (saves/'.native-controls.cfg.tmp').replace(destination)
    report={'version':1,'profile_sha256':hashlib.sha256(profile_path.read_bytes()).hexdigest(),
            'before_sha256':hashlib.sha256(before).hexdigest(),'after_sha256':hashlib.sha256(source).hexdigest(),
            'source_sha256':p['source_sha256']}
    atomic_new(marker,(json.dumps(report,indent=2)+'\n').encode())
    return report

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--mod-dir',type=Path,required=True);ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args();p=extract(a.mod_dir)
    atomic_new(a.output,(json.dumps(p,indent=2)+'\n').encode());print(json.dumps(p,indent=2))
if __name__=='__main__':main()
