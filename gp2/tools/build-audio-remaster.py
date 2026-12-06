#!/usr/bin/env python3
"""Author or verify the shipped PAL sound patches. No model runs on a player install."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import mmap
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT/"native/mission"), str(ROOT)]
from disc_assets import MissionDisc
from pal_disc import DEFAULT_CUE, form1_data
from presentation_assets import iso_files, read_xa, decode_audio
from remaster_assets import (AudioPack, BUNDLE, PATCH, PCM, predicted_bytes, xor_bytes,
                             output_header, effect_footer)

MODEL_SHA = "f1357c4e5be9dee8467bead486dfced2d75b640c26ad0b594fa7f102322371d9"


def resample(samples, original, target, filter_name=None, cwd=None):
    import numpy as np
    command = ["ffmpeg","-nostdin","-v","error","-f","f32le","-ar",str(original),"-ac","1",
               "-i","pipe:0","-af",filter_name or f"aresample={target}:resampler=soxr:precision=28",
               "-ar",str(target),"-f","f32le","pipe:1"]
    result = subprocess.run(command,input=np.asarray(samples,dtype="<f4").tobytes(),cwd=cwd,capture_output=True,check=True)
    return np.frombuffer(result.stdout,dtype="<f4")


def render(source, repeat, model):
    import numpy as np
    rate,_,_,frames = PCM.unpack_from(source)
    raw = np.frombuffer(source,dtype="<i2",offset=PCM.size).astype(np.float64)/32768
    target = 88200 if model else 44100
    first = frames*target//rate
    if model:
        if repeat != -1:
            raw = np.concatenate([raw,raw[repeat:],raw[repeat:],raw[repeat:]])
        clean = resample(raw,rate,target)
        work = resample(raw,rate,48000)
        wet = resample(np.pad(work,(0,2400)),48000,48000,"arnndn=m=model.rnnn",model.parent)
        wet = resample(wet[480:480+len(work)],48000,target)
        if abs(len(wet)-len(clean))>2:
            raise ValueError("Unexpected neural output duration")
        wet = np.pad(wet,(0,max(0,len(clean)-len(wet))))[:len(clean)]
        audio = .65*clean + .35*wet
        if repeat != -1:
            # First pass includes the original attack. Follow with the naturally
            # filtered second pass. Its ending converges to the preceding pass's
            # ending so the second-pass entrance repeats the same transition.
            cycle = (frames-repeat)*target//rate
            audio = audio[:first+cycle].copy()
            width = min(cycle//2,target//50)
            ramp = np.linspace(0,1,width)
            audio[-width:] = audio[-width:]*(1-ramp) + audio[first-width:first]*ramp
        else:
            audio = audio[:first]
    else:
        audio = resample(raw,rate,target)
    expected = first+((frames-repeat)*target//rate if repeat != -1 else 0)
    if len(audio)!=expected or not np.isfinite(audio).all():
        raise ValueError("Invalid remaster duration or samples")
    # Retain authored levels; apply just enough headroom if resampling overshoots.
    gain = min(32768.,32767./max(float(np.max(abs(audio))),1.e-10))
    return target,np.rint(audio.astype(np.float64)*gain).astype("<i2").tobytes()


def patch(source, repeat, model):
    rate,body = render(source,repeat,model)
    result = output_header(source,rate) + body + (effect_footer(source,repeat) if model else b"")
    delta = xor_bytes(predicted_bytes(source,rate,repeat),body)
    return (PATCH.pack(b"GPA1",rate,repeat,hashlib.sha256(source).digest(),hashlib.sha256(result).digest())
            + delta[::2] + delta[1::2])


def vags(disc):
    source = disc.archive
    position = 0
    found = {}
    while (p := source.find(b"VAGp",position)) >= 0:
        position = p+4
        version,_,size,rate = struct.unpack_from(">4I",source,p+4)
        if version!=32 or not size or size%16 or rate not in (11025,22050) or p+48+size>len(source):
            continue
        data = bytes(source[p:p+48+size])
        key = hashlib.sha256(data[48:]).hexdigest()
        found.setdefault(key,data)
    if len(found)!=57:
        raise ValueError("Unexpected PAL effect inventory")
    return found


def speech_banks(track, stream):
    volume = form1_data(stream,16,2048)
    root = form1_data(stream,struct.unpack_from("<I",volume,158)[0],struct.unpack_from("<I",volume,166)[0])
    banks = {}
    for name,extent in iso_files(stream,root):
        if name.endswith(".XA") and name.split("/")[0] in ("BRIEFXA","TRAINXA",*(f"RADIOXA{i}" for i in range(1,6))):
            lba,size = extent
            channels = set()
            for sector in range(lba,lba+(size+2047)//2048):
                offset = sector*2352+16
                _,ch,mode,coding = track[offset:offset+4]
                if mode&4:
                    if coding!=4:
                        raise ValueError(f"Unexpected speech coding in {name}")
                    channels.add(ch)
            if channels != set(range(15)):
                raise ValueError(f"Unexpected PAL speech channels in {name}")
            banks[Path(name).stem] = (extent,sorted(channels))
    if len(banks)!=119:
        raise ValueError("Unexpected speech bank count")
    return banks


def run(args):
    disc = MissionDisc(args.cue)
    verify = args.verify
    destination = args.output.resolve()
    if verify:
        pack = AudioPack(destination)
    else:
        if not args.model or hashlib.sha256(args.model.read_bytes()).hexdigest()!=MODEL_SHA:
            raise ValueError("Supply the conjoined-burgers cb.rnnn model matching the shipped recipe")
        args.model = args.model.resolve()
        destination.mkdir(parents=True,exist_ok=False)
    def process_bank(name,entries):
        filename = name+".zip"
        path = destination/filename
        if verify:
            for key,original,repeat,vag in entries:
                result = pack.effect(vag,original) if vag else pack.speech(name,int(key),original)
                rate,channels,bits,frames = PCM.unpack_from(result)
                old_rate,_,_,old_frames = PCM.unpack_from(original)
                if (channels,bits)!=(1,16) or frames*old_rate!=old_frames*rate:
                    raise ValueError(f"Wrong output duration for {name}/{key}")
                expected = frames
                if vag:
                    if result[-12:]!=effect_footer(original,repeat):
                        raise ValueError(f"Wrong effect loop for {key}")
                    expected += (old_frames-repeat)*rate//old_rate if repeat!=-1 else 0
                if len(result)!=12+expected*2+(12 if vag else 0):
                    raise ValueError(f"Wrong payload length for {name}/{key}")
        else:
            with ZipFile(path,"x") as archive:
                for key,original,repeat,vag in entries:
                    info=ZipInfo(key)
                    info.compress_type=ZIP_DEFLATED
                    archive.writestr(info,patch(original,repeat,args.model if vag else None),compresslevel=6)
        return filename,hashlib.sha256(path.read_bytes()).hexdigest()

    def effect_entries():
        for key,vag in sorted(vags(disc).items()):
            size,rate=struct.unpack_from(">II",vag,12)
            flags=vag[49::16]
            repeats=[i*28 for i,value in enumerate(flags) if value==6]
            if len(repeats)>1:raise ValueError("Multiple loop starts")
            yield key,decode_audio(vag,"vag",rate,1,size//16*28),next(iter(repeats),-1),vag

    with disc.track.open("rb") as stream, mmap.mmap(stream.fileno(),0,access=mmap.ACCESS_READ) as track:
        banks=speech_banks(track,stream)
        def process(name):
            if name=="effects":
                return process_bank(name,effect_entries())
            extent,channels=banks[name]
            return process_bank(name,((f"{ch:02d}",read_xa(track,extent,ch),-1,None) for ch in channels))
        with ThreadPoolExecutor(max_workers=args.jobs) as executor:
            archives=dict(executor.map(process,["effects",*sorted(banks)]))
    if verify:
        if archives!=pack.archives: raise ValueError("Audio archive set differs from the published index")
    else:
        (destination/"index.json").write_text(json.dumps(dict(format=1,disc="SCES-01625",archives=archives),
                                                        indent=2,sort_keys=True)+"\n")
    print(f"{'Verified' if verify else 'Authored'} 1785 speech entries and 57 effects, {len(archives)} archives.")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cue",type=Path,default=DEFAULT_CUE)
    parser.add_argument("--output",type=Path,default=BUNDLE)
    parser.add_argument("--model",type=Path)
    parser.add_argument("--verify",action="store_true")
    parser.add_argument("--jobs",type=int,choices=range(1,17),default=4)
    args=parser.parse_args()
    if args.verify:
        run(args)
    else:
        destination=args.output.resolve()
        if destination.exists() or not args.model:
            parser.error("Author into a new directory and supply --model")
        destination.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(dir=destination.parent) as temporary:
            stage=Path(temporary)
            shutil.copyfile(args.model,stage/"model.rnnn")
            args.model=stage/"model.rnnn"
            args.output=stage/"pack"
            run(args)
            args.output.rename(destination)
