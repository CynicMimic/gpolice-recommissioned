#!/usr/bin/env python3
"""Author precomputed GP1 audio corrections. The native player only restores bytes."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

import numpy as np

MODEL = {'speech': '70bb6685eb0c2a1d18e2918dca3fbfbd39317010b1802eb1b6ea73a92f3fdec0',
         'effects': 'f1357c4e5be9dee8467bead486dfced2d75b640c26ad0b594fa7f102322371d9'}
TABLE = 'a6bb499a1a956e178afb9275dccc9d14b201849caa5ac4c731412bb310c20337'
HEADER = struct.Struct('<8sIII')
ENTRY = struct.Struct('<8I')
BANKS = 8
RATES = (44100, 11025)
# Sustain the recurrent filter through the boundary of cycling engines and weapons.
LOOPS = set("NUGUNLP CARLOOP CARLOOP2 CHOP2 FIRELOOP GYROENG HIENG LOWENG LOENG MEDENG XENG XENG2 XENG3 XENG4 XENG5 XENG6".split())


def run_filter(x, rate, target, effect, cwd=None):
    cmd = ['ffmpeg','-nostdin','-v','error','-f','f32le','-ar',str(rate),'-ac','1','-i','pipe:0',
           '-filter_threads','1','-af',effect,'-ar',str(target),'-f','f32le','pipe:1']
    result = subprocess.run(cmd, input=np.asarray(x,'<f4').tobytes(), capture_output=True, cwd=cwd)
    if result.returncode:
        raise RuntimeError(result.stderr.decode(errors='replace'))
    return np.frombuffer(result.stdout,'<f4')


def resample(x, rate, out):
    return run_filter(x,rate,out,f'aresample={out}:resampler=soxr:precision=28')


def source(row, directory, table):
    with (directory/row['container']).open('rb') as f:
        f.seek(row['record_offset'])
        locator, size, _, _, _ = struct.unpack('<5I',f.read(20))
        if (locator,size)!=(row['locator'],row['payload_bytes']):
            raise ValueError('Unexpected original resource record')
        payload = f.read(size)
    if hashlib.sha256(payload).hexdigest()!=row['payload_sha256']:
        raise ValueError('Original audio resource mismatch: '+row['name'])
    frames, rate = row['frames'], row['rate_hz']
    if row['format']=='SFXSTR':
        if payload[:8]!=b'SFXSTR\0\0' or struct.unpack_from('<II',payload,8)!=(frames,rate) or len(payload)!=20+frames:
            raise ValueError('Unexpected SFXSTR layout')
        anchor = np.frombuffer(payload,'u1',offset=20)
        raw = table[anchor]/32768.
    else:
        if payload[:4]!=b'RIFF' or payload[8:16]!=b'WAVEfmt ' or payload[36:40]!=b'data' or struct.unpack_from('<I',payload,40)[0]!=frames*2:
            raise ValueError('Unexpected OEM WAV layout')
        payload = payload[:44+frames*2]
        pcm = np.frombuffer(payload,'<i2',offset=44)
        raw = pcm.astype('float64')/32768.
        anchor = np.frombuffer(payload,'u1')[45::2] ^ 128
    return payload, raw, anchor


def render(row, args, table, midpoints):
    payload,raw,anchor = source(row,args.source,table)
    rate = row['rate_hz']
    category = 'speech' if row['format']=='SFXSTR' and row['name']!='WAV RADHIS' else 'effects'
    model = getattr(args,category)
    # Match the approved audition. The recurrent filter buffers one 480-sample frame.
    periodic = row['name'][4:] in LOOPS
    copies = 4 if periodic else 1
    work = resample(np.tile(raw, copies) if periodic else raw, rate, 48000)
    wet = run_filter(np.pad(work,(0,2400)),48000,48000,'arnndn=m='+model.name,model.parent)
    blend = .65*work.astype('float64') + .35*wet[480:480+len(work)].astype('float64')
    data = []
    audits = []
    for target in RATES:
        n = (len(raw)*target+rate-1)//rate
        audio = resample(blend,48000,target)
        expected = (len(raw)*copies*target+rate-1)//rate
        if abs(len(audio)-expected)>1 or not np.isfinite(audio).all():
            raise ValueError('Invalid rendered duration or sample')
        start = 2*len(raw)*target//rate if periodic else 0
        audio = np.pad(audio,(0,max(0,start+n-len(audio))),mode='edge')[start:start+n].astype('float64')
        # Keep native cue gains. Reserve headroom only when this cue would saturate.
        gain = min(1., 31626./max(1.,32768.*audio.max()),32766./max(1.,-32768.*audio.min()))
        values = audio*(32768.*gain)
        codes = np.searchsorted(midpoints,values).astype('uint8')
        predicted = anchor[np.arange(n,dtype=np.int64)*rate//target]
        delta = (codes ^ predicted).tobytes()
        restored = np.frombuffer(delta,'u1') ^ predicted
        if not np.array_equal(restored,codes):
            raise ValueError('Residual did not round trip')
        audits.append(dict(rate=target,frames=n,code_sha256=hashlib.sha256(codes).hexdigest(),
                           signal_to_quantization_db=round(float(10*np.log10(max(1.,np.sum(values**2))/max(1.,np.sum((table[codes]-values)**2)))),2),
                           headroom_gain=round(gain,7)))
        data.append((delta,zlib.crc32(codes)))
    return (len(payload),zlib.crc32(payload)), data, dict(name=row['name'],locator=row['locator'],
        category=category,periodic=periodic,source_sha256=row['payload_sha256'],renders=audits)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for option in ('source','inventory','table','speech','effects','output','report'):
        parser.add_argument('--'+option,type=Path,required=True)
    parser.add_argument('--jobs',type=int,default=4)
    args=parser.parse_args()
    rows=json.loads(args.inventory.read_text())['effects']
    if len(rows)!=776 or hashlib.sha256(args.table.read_bytes()).hexdigest()!=TABLE:
        parser.error('Unsupported OEM collection or amplitude table')
    for cat,expected in MODEL.items():
        model=getattr(args,cat).resolve()
        if hashlib.sha256(model.read_bytes()).hexdigest()!=expected:
            parser.error('Wrong neural model for '+cat)
        setattr(args,cat,model)
    table=np.fromfile(args.table,'<i4').reshape(32,256)[-1].astype('float64')
    midpoints=(table[1:]+table[:-1])*.5
    args.output.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output) as temp:
        stage=Path(temp); all_rows=[]; keys={}; entries=[[] for _ in range(BANKS)]
        banks=[(stage/f'body{i}').open('wb') for i in range(BANKS)]
        try:
            with ThreadPoolExecutor(max_workers=args.jobs) as pool:
                for key,data,record in pool.map(lambda r:render(r,args,table,midpoints),rows):
                    all_rows.append(record)
                    sig=tuple(r['code_sha256'] for r in record['renders'])
                    if key in keys:
                        if keys[key]!=sig: raise ValueError('Ambiguous sample identity')
                        continue
                    keys[key]=sig
                    bank=key[1]%BANKS; body=banks[bank]; entry=[*key]
                    for delta,crc in data:
                        entry.extend([body.tell(),len(delta),crc]); body.write(delta)
                    entries[bank].append(entry)
        finally:
            for bank in banks:bank.close()
        packs={}
        for i,items in enumerate(entries):
            index=b''.join(ENTRY.pack(*item) for item in sorted(items))
            body=(stage/f'body{i}').read_bytes()
            name=f'GP1Audio{i}.bin'
            data=HEADER.pack(b'GPSND003',len(items),zlib.crc32(index),zlib.crc32(body))+index+body
            (stage/name).write_bytes(data); packs[name]=hashlib.sha256(data).hexdigest()
        for name in packs:(stage/name).replace(args.output/name)
    args.report.write_text(json.dumps(dict(edition='English PC OEM v1.19.2',models=MODEL,
        amplitude_table_sha256=TABLE,entries=len(rows),unique=len(keys),packs=packs,resources=all_rows),indent=2)+'\n')
    print(f'Authored {len(rows)} entries, {len(keys)} different audible payloads.',flush=True)

if __name__=='__main__':
    main()
