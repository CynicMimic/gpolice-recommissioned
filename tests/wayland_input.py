#!/usr/bin/env python3
"""Confinement regression for the standalone private Wayland input helper.

Usage: python3 tests/wayland_input.py local/private-wayland-input
Creates temporary test sockets but never starts a server or sends input.
Requires permission to bind local Unix sockets.
"""
from pathlib import Path
import json
import os
import socket
import subprocess
import sys
import tempfile

helper=Path(sys.argv[1]).resolve()
results={}
with tempfile.TemporaryDirectory(prefix='gpolice-private-audio-') as private, tempfile.TemporaryDirectory(prefix='gpolice-input-rejection-') as other:
    with socket.socket(socket.AF_UNIX) as a, socket.socket(socket.AF_UNIX) as b:
        one=private+'/test-ei';two=other+'/test-ei';a.bind(one);b.bind(two)
        cases=[('outside_runtime',other,two,['1','60']),('foreign_socket',private,two,['1','60']),
               ('invalid_key',private,one,['999','60']),('invalid_duration',private,one,['1','5000']),
               ('foreign_pointer_socket',private,two,['--click','100','100','60']),
               ('invalid_button',private,one,['--button','4','60']),
               ('invalid_absolute',private,one,['--absolute','-1','100']),
               ('nonfinite_motion',private,one,['--move','nan','0']),
               ('incomplete_click',private,one,['--click','100','100'])]
        for name,runtime,endpoint,arguments in cases:
            run=subprocess.run([str(helper),endpoint,*arguments],env=dict(os.environ,XDG_RUNTIME_DIR=runtime),capture_output=True,text=True,timeout=1)
            results[name]={'returncode':run.returncode,'passed':run.returncode==2}
            assert run.returncode==2,(name,run.returncode,run.stdout,run.stderr)
print(json.dumps(results,indent=2))
