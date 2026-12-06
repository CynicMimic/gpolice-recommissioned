#!/usr/bin/env python3
"""Native menu hook guards: all aliases, idempotence and no writes on drift."""
import importlib.util,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('graphics_integrator',root/'scripts/integrate_graphics_menu.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
with tempfile.TemporaryDirectory() as tmp:
 d=Path(tmp)
 for i,(old,new,count) in enumerate(m.hooks()):
  # Minimal compiler-independent fixture; each hook retains its exact neighbours.
  (d/f'recomp_{i:04}.c').write_text('#include "recomp_types.h"\n'+old*count)
 m.integrate(d);once={p.name:p.read_bytes() for p in d.iterdir()};m.integrate(d);assert once=={p.name:p.read_bytes() for p in d.iterdir()}
 chooser=next(p for p in d.iterdir() if m.CHOOSER_DRAW in p.read_text())
 chooser.write_text(chooser.read_text().replace(m.CHOOSER_DRAW+'\n'+m.SKIP_CHOOSER,m.SKIP_CHOOSER+'\n'+m.CHOOSER_DRAW))
 m.integrate(d);assert once=={p.name:p.read_bytes() for p in d.iterdir()}
 file=next(p for p in d.iterdir() if 'L_0042E8E5:' in p.read_text());file.write_text(file.read_text().replace('L_0042E8E5:','L_CHANGED:'));before={p.name:p.read_bytes() for p in d.iterdir()}
 try:m.integrate(d)
 except ValueError:pass
 else:raise AssertionError('Changed original seam was accepted')
 assert before=={p.name:p.read_bytes() for p in d.iterdir()}
print('graphics integration: exact seams, all aliases, idempotence and non-mutating guard failure passed')
