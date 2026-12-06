#!/usr/bin/env python3
"""Check every collision lifecycle alias and transactional integration guards."""
from pathlib import Path
import sys,tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from integrate_ship_collisions import hooks,integrate
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp);p=root/'recomp_0000.c'
    source='#include "recomp_types.h"\n'+''.join((old+'\n')*count for old,new,count in hooks())
    p.write_text(source);rows=integrate(root);result=p.read_text()
    assert len(rows)==6 and sum(row['copies'] for row in rows)==76
    integrate(root);assert p.read_text()==result
    broken=source.replace('L_00458293:','L_CHANGED:',1);p.write_text(broken)
    try:integrate(root)
    except ValueError:pass
    else:raise AssertionError('Accepted missing lifecycle alias')
    assert p.read_text()==broken
print('PASS: six collision seams, 76 aliases, idempotence and transactional refusal')
