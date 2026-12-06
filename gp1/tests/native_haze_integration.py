#!/usr/bin/env python3
"""Check all lifted source seams and the clean-build integration route."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=(ROOT/'generated/recomp_0072.c').read_text();assert s.count('L_004719AF:\n    gp_native_haze_prepare(1);\n')==1
assert s.index('gp_native_haze_prepare(1);')<s.index('RECOMP_CALL(sub_004AB448); /* 0x004719AF:')<s.index('RECOMP_CALL(sub_004AA474); /* 0x004719C1:')
assert 'gp_native_haze_prepare(ebx == 2)' not in s
s=(ROOT/'generated/recomp_0050.c').read_text();call='    RECOMP_CALL(sub_00451430); /* 0x00458BF0: call 0x451430 */\n    RECOMP_FLAGS_IN();\n'
assert s.count('    gp_render_haze_legacy_overlay(1);\n'+call+'    gp_render_haze_legacy_overlay(0);\n')==36
assert 'if (!gp_native_haze_replaced())' not in s
assert 'integrate_native_haze.py' in (ROOT/'scripts/lift.sh').read_text()
s=(ROOT/'src/render/shadows/native_shadow_live.c').read_text();a=s.index('void gp_native_shadow_live_world_complete')
s=s[a:s.index('void gp_native_shadow_live_frame_end',a)]
assert s.index('gp_vehicle_shadows_submit')<s.index('gp_render_haze_opaque_end')<s.index('gp_render_world_effects_end')<s.index('gp_render_bloom_world_end')<s.index('gp_native_material_depth_layer(2)')
print('PASS scene setup, all 36 horizon scopes, shadow/haze/effect/bloom/cockpit ordering and clean lift')

# Regeneration is idempotent and refuses unknown cull seams atomically.
import importlib.util, tempfile
spec=importlib.util.spec_from_file_location('haze',ROOT/'scripts/integrate_native_haze.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
exe=ROOT/'local/oem-disc/GPOLICE.EXE'
with tempfile.TemporaryDirectory() as d:
 directory=Path(d)
 for name in dict.fromkeys(row[0] for row in m.SITES):
  source=(ROOT/'generated'/name).read_text()
  for filename,old,new,count in m.SITES:
   if filename==name:
    assert source.count(new)==count
    source=source.replace(new,old)
  (directory/name).write_text(source.replace(m.HEADER,''))
 assert m.integrate(exe,directory,True)==4
 assert m.integrate(exe,directory)==4
 assert m.integrate(exe,directory)==0
 original={p.name:p.read_bytes() for p in directory.iterdir()}
 broken=directory/'recomp_0087.c'
 broken.write_text(broken.read_text().replace('0x004893EC: native haze spanning face','bad seam',1))
 try:m.integrate(exe,directory)
 except ValueError:pass
 else:raise AssertionError('Changed cull seam accepted')
 for name in original:
  if name!=broken.name:assert (directory/name).read_bytes()==original[name]
print('PASS 35 far-centred face seams, guarded idempotent regeneration and atomic refusal')

# A complete former late hook is migrated, and an unrecognized duplicate is
# rejected rather than silently enabling two preparation phases.
with tempfile.TemporaryDirectory() as d:
 directory=Path(d)
 for name in dict.fromkeys(row[0] for row in m.SITES):
  text=(ROOT/'generated'/name).read_text()
  if name=='recomp_0072.c':
   text=text.replace('L_004719AF:\n    gp_native_haze_prepare(1);\n','L_004719AF:\n')
   text=text.replace('L_004719D0:\n','L_004719D0:\n    gp_native_haze_prepare(ebx == 2);\n')
  (directory/name).write_text(text)
 assert m.integrate(exe,directory)==1
 assert m.integrate(exe,directory,True)==0
 p=directory/'recomp_0072.c';p.write_text(p.read_text()+'\n gp_native_haze_prepare(99);\n')
 before={p:p.read_bytes() for p in directory.iterdir()}
 try:m.integrate(exe,directory)
 except ValueError:pass
 else:raise AssertionError('Accepted duplicate preparation')
 assert before=={p:p.read_bytes() for p in directory.iterdir()}
print('PASS early dome-recursive coverage ordering and guarded migration')
