#!/usr/bin/env python3
"""Guarded original shadow callsite integration and atomic failure fixture."""
import importlib.util
import os
from pathlib import Path
import tempfile

root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('shadows',root/'scripts/integrate_native_shadows.py')
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
exe=Path(os.environ.get('GP_ORIGINAL_EXE',
    root/'local/oem-disc/GPOLICE.EXE'))
with tempfile.TemporaryDirectory() as d:
    directory=Path(d)
    for name,sites in module.SITES.items():
        source=(root/'generated'/name).read_text()
        for site in sites:
            original,replacement=site[:2]
            count=site[2] if len(site)==3 else 1
            assert source.count(replacement)==count
            source=source.replace(replacement,original,count)
        source=source.replace(module.INCLUDE,'',1)
        (directory/name).write_text(source)
    assert module.integrate(exe,directory,check=True)==4
    assert module.integrate(exe,directory)==4
    assert module.integrate(exe,directory)==0
    snapshot={p.name:p.read_bytes() for p in directory.iterdir()}
    broken=directory/'recomp_0077.c'
    broken.write_text(broken.read_text().replace('0x0047A51C: call 0x48f6f8',
                                                 '0x0047A51D: call 0x48f6f8',1))
    try:module.integrate(exe,directory)
    except ValueError:pass
    else:raise AssertionError('unknown shadow callsite accepted')
    assert (directory/'recomp_0040.c').read_bytes()==snapshot['recomp_0040.c']
    # A missing deferred consumption path must reject atomically too.
    for name,data in snapshot.items():(directory/name).write_bytes(data)
    broken=directory/'recomp_0090.c'
    broken.write_text(broken.read_text().replace('0x0048FBBE: call 0x487988',
                                                 '0x0048FBBF: call 0x487988',1))
    try:module.integrate(exe,directory)
    except ValueError:pass
    else:raise AssertionError('unknown deferred shadow draw accepted')
    assert (directory/'recomp_0077.c').read_bytes()==snapshot['recomp_0077.c']
    for marker in ('0x0047A2D8: mov eax, ecx','0x0047A2E4: push edx'):
        for name,data in snapshot.items():(directory/name).write_bytes(data)
        broken=directory/'recomp_0077.c'
        broken.write_text(broken.read_text().replace(marker,marker+' unsupported',1))
        try:module.integrate(exe,directory)
        except ValueError:pass
        else:raise AssertionError('unknown model lifetime callsite accepted')
        assert (directory/'recomp_0040.c').read_bytes()==snapshot['recomp_0040.c']
    for name,data in snapshot.items():(directory/name).write_bytes(data)
    broken=directory/'recomp_0090.c'
    broken.write_text(broken.read_text().replace('0x0048FB35: call 0x48e6c4',
                                                 '0x0048FB36: call 0x48e6c4',1))
    try:module.integrate(exe,directory)
    except ValueError:pass
    else:raise AssertionError('unknown debris draw accepted')
    assert (directory/'recomp_0077.c').read_bytes()==snapshot['recomp_0077.c']
print('Guarded C060 original callsites, idempotence and atomic failure passed')
