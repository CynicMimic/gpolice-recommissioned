import hashlib,re,shutil,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'scripts'))
from integrate_demo_tools import hooks,legacy_hooks,visibility_hooks,VISIBILITY_SITES,integrate
from integrate_controls import hooks as controls_hooks
from integrate_timestop import hooks as timestop_hooks,integrate as integrate_timestop
def fixture():
 return '#include "recomp_types.h"\n'+'\n'.join((a+'\n')*n for a,b,n in hooks())
class Integration(unittest.TestCase):
 def test_guards_and_idempotence(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';original=fixture();p.write_text(original)
   expected=sum(n for a,b,n in hooks())
   self.assertEqual(sum(r['copies'] for r in integrate(Path(d))),expected);first=p.read_bytes();integrate(Path(d));self.assertEqual(p.read_bytes(),first)
   for bad in (original.replace(hooks()[0][0],'bad'),original.replace(hooks()[-1][0],'bad'),original.replace('recomp_types.h','bad.h')):
    p.write_text(bad)
    with self.assertRaises(ValueError):integrate(Path(d))
    self.assertEqual(p.read_text(),bad)
 def test_migrates_previous_lift(self):
  self.assertEqual(sum(n for a,b,n in legacy_hooks()),163)
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';previous=fixture()
   for old,new,n in legacy_hooks():previous=previous.replace(old,new)
   p.write_text(previous);integrate(Path(d));migrated=p.read_text()
   for old,new,n in hooks():self.assertEqual(migrated.count(new),n,new)
   integrate(Path(d));self.assertEqual(p.read_text(),migrated)
 def test_migrates_animation_visibility_without_changing_site_ids(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';p.write_text(fixture());integrate(Path(d))
   expected=p.read_text()
   previous=re.sub(r'gp_demo_tools_animation_visibility\(eax,(MEM8\([^)]*\)),(5[123]u)\)',
                   r'gp_demo_tools_visibility(\1,\2)',expected)
   self.assertNotEqual(previous,expected);p.write_text(previous)
   integrate(Path(d));self.assertEqual(p.read_text(),expected)
   integrate(Path(d));self.assertEqual(p.read_text(),expected)
   for site,(old,new,n) in enumerate(visibility_hooks()):
    self.assertEqual('gp_demo_tools_animation_visibility' in new,site>=51)
 def test_does_not_write_when_other_file_is_invalid(self):
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';p.write_text(fixture())
   other=Path(d)/'recomp_other.c';other.write_text('gp_demo_tools_mission_end();\n')
   before={x:x.read_bytes() for x in (p,other)}
   with self.assertRaises(ValueError):integrate(Path(d))
   self.assertEqual(before,{x:x.read_bytes() for x in (p,other)})
 def test_writer_stays_outside_timestop(self):
  source=fixture()
  sim_calls={pc:f'    RECOMP_CALL(sub_0047A7DC); /* 0x00{pc}: call 0x47a7dc */' for pc in ('468698','468747')}
  anchors=(
   '    RECOMP_FLAGS_IN();\n    /* cmp MEM32(0x509E60), 0 */ /* 0x0046869D: cmp dword ptr [0x509e60], 0 */',
   '    RECOMP_FLAGS_IN();\n    eax = MEM32(0x531A1C); /* 0x0046874C: mov eax, dword ptr [0x531a1c] */')
  for call,anchor in zip(sim_calls.values(),anchors):source=source.replace(anchor,call+'\n'+anchor)
  for old,new,n in timestop_hooks():
   if old not in sim_calls.values():source+='\n'+(old+'\n')*n
  for first,second in ((integrate,integrate_timestop),(integrate_timestop,integrate)):
   with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'recomp_fixture.c';p.write_text(source)
    first(Path(d));second(Path(d));settled=p.read_text()
    for call in sim_calls.values():
     self.assertIn(call+'\n    } else { RECOMP_FLAGS_OUT(); }\n    RECOMP_FLAGS_IN();\n'
       '    gp_demo_tools_record_write(MEM32(0x509E90),MEM32(ebp-4));',settled)
    first(Path(d));second(Path(d));self.assertEqual(p.read_text(),settled)
 def test_scan_event_and_entry_guards(self):
  call='    RECOMP_CALL(sub_00464238); /* 0x0044F3E6: call 0x464238 */'
  entry='    RECOMP_ENTER(0x0044F228u);\n    RECOMP_REGS_LOCALS'
  source=fixture().replace(call,call+'\n    RECOMP_FLAGS_IN();')
  # Block-entry aliases share the body, but not a fresh function-entry stack.
  source+='\nL_0044F228:\nL_0044F3E6:\n'
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';p.write_text(source);integrate(Path(d));settled=p.read_text()
   wrapped='    gp_demo_tools_scan_begin(eax,edx);\n'+call+'\n    gp_demo_tools_scan_end();\n    RECOMP_FLAGS_IN();'
   self.assertEqual(settled.count(wrapped),31)
   self.assertEqual(settled.count(entry+'\n    if (gp_demo_tools_mode()==2) { esp+=4; RECOMP_RETURN(); }'),1)
   self.assertIn('L_0044F228:\nL_0044F3E6:\n',settled)
   integrate(Path(d));self.assertEqual(p.read_text(),settled)
   for marker in (call,entry):
    for bad in (source.replace(marker,'bad',1),source+'\n'+marker):
     p.write_text(bad)
     with self.assertRaises(ValueError):integrate(Path(d))
     self.assertEqual(p.read_text(),bad)
 def test_visibility_sites_preserve_flags_and_registers(self):
  self.assertEqual(len(VISIBILITY_SITES),54)
  self.assertEqual(sum(n for a,b,n in visibility_hooks()),296)
  self.assertEqual([row[0] for row in VISIBILITY_SITES[:51]],sorted({row[0] for row in VISIBILITY_SITES[:51]}))
  self.assertRegex((ROOT/'src/demo_tools.h').read_text(),r'#define GP_DEMO_VISIBILITY_SITES 54u?\b')
  tail='\n    _cf = 0;\n    _flag_k = FK_NARROW(FK_TEST, 24);\n'
  source=fixture()
  for old,new,n in visibility_hooks():source=source.replace(old,old+tail)
  # HUD reads and the scanner's direct node query are deliberately untouched.
  excluded=(
   '    SET_HI8(eax, MEM8(ecx + 0x7D)); /* 0x0044DF7C: mov ah, byte ptr [ecx + 0x7d] */',
   '    SET_LO8(ebx, MEM8(eax + 0x7D)); /* 0x0044ECAE: mov bl, byte ptr [eax + 0x7d] */',
   '    SET_HI8(eax, MEM8(esi + 0x7D)); /* 0x0044F28A: mov ah, byte ptr [esi + 0x7d] */',
   '    /* test MEM8(esi + 0x61), 1 */ /* 0x0044F2B0: test byte ptr [esi + 0x61], 1 */\n'
   '    _flag_a = (uint32_t)(MEM8(esi + 0x61)) << 24; _flag_b = (uint32_t)(1) << 24;')
  source+='\n'+'\n'.join(excluded)
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';p.write_text(source);integrate(Path(d));settled=p.read_text()
   for old,new,n in visibility_hooks():self.assertEqual(settled.count(new+tail),n)
   for untouched in excluded:self.assertIn(untouched,settled)
   # Only the byte expression may change: guest flag snapshots and destinations
   # must remain exactly as lifted. Read scope and high-bit preservation are
   # owned and separately tested by the native helper.
   for site,(old,new,n) in enumerate(visibility_hooks()):
    self.assertEqual(re.sub(r'gp_demo_tools_(?:animation_)?visibility\((?:eax,)?(MEM8\([^)]*\)),\d+u\)',r'\1',new),old)
    self.assertEqual(new.count(f',{site}u)'),1)
   integrate(Path(d));self.assertEqual(p.read_text(),settled)
   for old,new,n in visibility_hooks():
    for bad in (source.replace(old,'bad',1),source+'\n'+old):
     p.write_text(bad)
     with self.assertRaises(ValueError):integrate(Path(d))
     self.assertEqual(p.read_text(),bad)
 def test_animation_event_owns_original_outer_tick(self):
  call='    RECOMP_CALL(sub_00402038); /* 0x0045896D: call 0x402038 */'
  source=fixture().replace(call,call+'\n    RECOMP_FLAGS_IN();')
  with tempfile.TemporaryDirectory() as d:
   p=Path(d)/'recomp_fixture.c';p.write_text(source);integrate(Path(d));settled=p.read_text()
   wrapped='    if (gp_demo_tools_mode()!=2 || gp_demo_tools_version()!=2) {\n    gp_demo_tools_animation_begin(eax);\n'+call+'\n    gp_demo_tools_animation_end();\n    } else { RECOMP_FLAGS_OUT(); }\n    RECOMP_FLAGS_IN();'
   self.assertEqual(settled.count(wrapped),36)
   integrate(Path(d));self.assertEqual(p.read_text(),settled)
   for bad in (source.replace(call,'bad',1),source+'\n'+call):
    p.write_text(bad)
    with self.assertRaises(ValueError):integrate(Path(d))
    self.assertEqual(p.read_text(),bad)
 def test_actual_lift(self):
  paths=[ROOT/'generated'/f'recomp_{i:04d}.c' for i in
   (0,1,3,4,5,6,10,13,14,15,16,17,43,44,45,46,47,49,50,51,54,55,65,68,70,77,78,82)]
  paths.append(ROOT/'generated/recomp_callbacks.c')
  if not all(p.exists() for p in paths):self.skipTest('No local generated lift')
  before=[hashlib.sha256(p.read_bytes()).hexdigest() for p in paths]
  with tempfile.TemporaryDirectory() as d:
   for p in paths:shutil.copyfile(p,Path(d)/p.name)
   self.assertEqual(sum(r['copies'] for r in integrate(Path(d))),sum(n for a,b,n in hooks()))
   scan_source='\n'.join((Path(d)/f'recomp_{i:04d}.c').read_text() for i in (46,47))
   self.assertEqual(scan_source.count('    gp_demo_tools_scan_begin(eax,edx);\n'
     '    RECOMP_CALL(sub_00464238); /* 0x0044F3E6: call 0x464238 */\n'
     '    gp_demo_tools_scan_end();\n    RECOMP_FLAGS_IN();'),31)
   self.assertEqual(scan_source.count('    RECOMP_ENTER(0x0044F228u);\n    RECOMP_REGS_LOCALS\n'
     '    if (gp_demo_tools_mode()==2) { esp+=4; RECOMP_RETURN(); }'),1)
   visibility_source='\n'.join((Path(d)/p.name).read_text() for p in paths)
   for old,new,n in visibility_hooks():self.assertEqual(visibility_source.count(new),n)
   # Independently inventory every direct model-bit query in the lift, plus
   # the three register loads and model+1C alias that consume the same bit.
   observed={int(pc,16) for pc in re.findall(
    r'/\* (0x[0-9A-F]+): test byte ptr \[\w+ \+ 0x7d\], 1 \*/',visibility_source)}
   observed.update((0x419524,0x46B673,0x46B836,0x45767C,0x401F5A,0x40209A,0x402DB6))
   self.assertEqual(observed,{row[0] for row in VISIBILITY_SITES})
   # Reapplying the existing controls entry seam must not duplicate its saved
   # output pointer or move the demo interception before that declaration.
   p=Path(d)/'recomp_0065.c';before_controls=p.read_text()
   old,new,n=controls_hooks()[0];p.write_text(before_controls.replace(new,old).replace(old,new))
   integrate(Path(d));self.assertEqual(p.read_text(),before_controls)
   integrate_timestop(Path(d));integrate(Path(d))
   for pc in ('468698','468747'):
    self.assertIn(f'    RECOMP_CALL(sub_0047A7DC); /* 0x00{pc}: call 0x47a7dc */\n    }} else {{ RECOMP_FLAGS_OUT(); }}\n    RECOMP_FLAGS_IN();\n'
      '    gp_demo_tools_record_write(MEM32(0x509E90),MEM32(ebp-4));',p.read_text())
  self.assertEqual(before,[hashlib.sha256(p.read_bytes()).hexdigest() for p in paths])
if __name__=='__main__':unittest.main()
