#!/usr/bin/env python3
"""One-time native preference migration; never edits original installation data.

This is installation/configuration migration, not a runtime renderer or wrapper.
Only unchanged Stage2 default fields are upgraded; later native menu edits win.
"""
from pathlib import Path
import hashlib
import json
import re
ROOT=Path(__file__).resolve().parents[1]

def digest(data):return hashlib.sha256(data).hexdigest()
def fields(data):
    result={}
    for m in re.finditer(rb'(?m)^([A-Za-z0-9_]+)[ \t]*=[ \t]*([^\r\n]*?)[ \t]*\r?$',data):
        name=m[1].decode('ascii')
        if name in result:raise ValueError('Duplicate native setting '+name)
        result[name]=m[2].decode('ascii')
    return result

def install(profile_path,saves):
    saves=saves.resolve(strict=True)
    marker=saves/'.native-settings-import.json'
    if marker.is_symlink():raise ValueError('Settings migration marker must not be a symlink')
    if marker.exists():return {'already_imported':True}
    profile=json.loads(profile_path.read_text())
    if profile.get('version')!=1:raise ValueError('Unsupported settings migration version')
    candidates=[p for p in saves.iterdir() if p.name.casefold()=='gpolice.cfg']
    if len(candidates)!=1:raise ValueError('Import native controls before original settings')
    target=candidates[0]
    if target.is_symlink() or not target.is_file():raise ValueError('Native CFG must be an ordinary private file')
    before=target.read_bytes()
    if len(before)>262144:raise ValueError('Native CFG is unexpectedly large')
    current=fields(before);defaults=fields((ROOT/'config/native-default.cfg').read_bytes())
    wanted=dict(profile['audio'])
    wanted.update({'GFX1_'+key:value for key,value in profile['graphics_profiles']['hardware1'].items() if key!='Resolution'})
    revised=before;applied={};preserved={}
    for key,value in wanted.items():
        if key not in current or key not in defaults:raise ValueError('Missing native CFG setting '+key)
        if not isinstance(value,str) or not re.fullmatch(r'[A-Za-z0-9_,.]+',value):raise ValueError('Invalid migrated setting '+key)
        if current[key] not in (defaults[key],value):
            preserved[key]={'native_value':current[key],'restoration_value':value};continue
        if current[key]==value:continue
        pattern=rb'(?m)^('+key.encode()+rb'[ \t]*=[ \t]*)[^\r\n]*'
        revised,count=re.subn(pattern,lambda m:m[1]+value.encode(),revised)
        if count!=1:raise ValueError('Ambiguous native CFG setting '+key)
        applied[key]={'before':current[key],'after':value}
    backup=saves/'.native-settings-before.cfg';temporary=saves/'.native-settings.cfg.tmp'
    for p in (backup,temporary):
        if p.exists() or p.is_symlink():raise ValueError('Incomplete settings migration: '+str(p))
    report={'version':1,'profile_sha256':digest(profile_path.read_bytes()),'source_sha256':profile['source_sha256'],
            'before_sha256':digest(before),'after_sha256':digest(revised),'applied':applied,'preserved_native_edits':preserved,
            'resolution':'Original reference render resolution retained; requested3200x2000 belongs to native GPU backend',
            'source_graphics_profiles':profile['graphics_profiles']}
    # Validate every input before creating recovery files or touching the CFG.
    with backup.open('xb') as f:f.write(before)
    with temporary.open('xb') as f:f.write(revised)
    if target.is_symlink() or target.read_bytes()!=before:
        raise ValueError('Native CFG changed during migration; recovery files retained')
    temporary.replace(target)
    with marker.open('x') as f:json.dump(report,f,indent=2);f.write('\n')
    return report
