#!/usr/bin/env python3
"""Read original PC music and all WAV catalogue bindings without altering assets."""
import argparse,collections,hashlib,io,json,struct,wave
from pathlib import Path
from audit_campaign import catalog_names,table,container_names,decode_record,FormatError
ROOT=Path(__file__).resolve().parents[1]
def audit(source):
    paths=[source/n for n in ['RES.RDI','RES.RDA','RES.RDR']]
    paths += [source/n for n in container_names((source/'RES.RDR').read_bytes())]
    paths += sorted(source.glob('*.DA'))
    before={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    names,_=catalog_names((source/'RES.RDI').read_bytes());root=table((source/'RES.RDA').read_bytes())
    containers={n:(source/n).read_bytes() for n in container_names((source/'RES.RDR').read_bytes())}
    tables=[root]
    for i,n in enumerate(names):
        if not n.startswith('RDA '):continue
        try:_,b=decode_record(root[i],containers);tables.append(table(b))
        except FormatError:continue
    rows=[];seen=set()
    for t in tables:
        for i,locator in enumerate(t):
            if not names[i].startswith('WAV ') or locator in (0,1,257) or locator in seen:continue
            seen.add(locator);meta,b=decode_record(locator,containers)
            if b.startswith(b'RIFF'):
                with wave.open(io.BytesIO(b)) as w:
                    info=dict(format='PCM WAV',rate_hz=w.getframerate(),channels=w.getnchannels(),bits=w.getsampwidth()*8,frames=w.getnframes())
            else:
                assert b[:8]==b'SFXSTR\0\0' and len(b)==20+struct.unpack_from('<I',b,8)[0]
                # OEM 4A7E6C/4D8050 copies one unsigned byte per source sample
                # into a mono voice; the +16/+18 words are retained as raw flags.
                info=dict(format='SFXSTR',rate_hz=struct.unpack_from('<I',b,12)[0],channels=1,bits=8,frames=len(b)-20,header_words=list(struct.unpack_from('<HH',b,16)))
            rows.append(dict(resource_id=i,name=names[i],**info,**meta))
    assert len(rows)==776, len(rows)
    music=[]
    for p in sorted(source.glob('*.DA')):
        with wave.open(str(p)) as w:music.append(dict(name=p.name,rate_hz=w.getframerate(),channels=w.getnchannels(),bits=w.getsampwidth()*8,frames=w.getnframes()))
    counts=collections.Counter((r['format'],r['rate_hz'],r['channels'],r['bits']) for r in rows)
    after={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in paths};assert before==after
    return dict(scope='Original PC source headers and original loader contract; PS1 VAG entries and movie packets are separate formats.',source_sha256=before,source_hashes_unchanged=True,
                unique_effects_and_speech=len(rows),effects_summary=[dict(format=k[0],rate_hz=k[1],channels=k[2],bits=k[3],count=v) for k,v in sorted(counts.items())],music=music,effects=rows)
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--source',type=Path,default=ROOT/'local/oem-disc');ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
    result=audit(a.source);a.output.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:result[k] for k in ['unique_effects_and_speech','effects_summary','source_hashes_unchanged']}))
