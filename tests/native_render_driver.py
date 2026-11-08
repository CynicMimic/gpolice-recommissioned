#!/usr/bin/env python3
"""Run synthetic direct-GL pixel tests on an owned, private Xvfb display.

No game, asset archive, SDL audio subsystem or user display is opened.
Exit 77 means the requested exact MSAA count was explicitly unsupported.
"""
import argparse
import json
import os
from pathlib import Path
import select
import signal
import subprocess


def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--xvfb',type=Path,required=True)
    ap.add_argument('--binary',type=Path,required=True);ap.add_argument('--sanitized',type=Path);ap.add_argument('--out',type=Path,required=True)
    args=ap.parse_args()
    if args.out.exists():raise ValueError('Refusing existing test output')
    args.out.mkdir(parents=True);readfd,writefd=os.pipe();results=[]
    with (args.out/'xvfb.log').open('w') as log:
        server=subprocess.Popen([str(args.xvfb),'-displayfd',str(writefd),'-screen','0','640x480x24','-nolisten','tcp','-noreset','+extension','GLX'],pass_fds=(writefd,),stdout=log,stderr=log,start_new_session=True)
        os.close(writefd)
        try:
            if not select.select([readfd],[],[],10)[0]:raise RuntimeError('Private Xvfb startup timeout')
            display=':'+os.read(readfd,100).decode().strip()
            env=dict(os.environ,DISPLAY=display,SDL_VIDEODRIVER='x11',LIBGL_ALWAYS_SOFTWARE='1',ASAN_OPTIONS='detect_leaks=0:abort_on_error=1',UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
            for label,binary,counts in [('optimized',args.binary,[0,2,4]),('sanitized',args.sanitized,[0,4])]:
                if not binary:continue
                for samples in counts:
                    with (args.out/f'{label}-{samples}.log').open('w') as stream:
                        run=subprocess.run([str(binary.resolve()),str(samples)],env=env,stdout=stream,stderr=subprocess.STDOUT,timeout=30)
                    if run.returncode not in (0,77):raise RuntimeError(f'{label}/{samples} failed: {run.returncode}')
                    results.append({'mode':label,'samples':samples,'passed':run.returncode==0,'explicitly_unsupported':run.returncode==77})
        finally:
            os.close(readfd)
            if server.poll() is None:os.killpg(server.pid,signal.SIGTERM)
            server.wait(timeout=10)
    if not all(any(r['mode']==label and r['samples']==samples and r['passed'] for r in results) for label in ['optimized'] for samples in [0,4]):raise RuntimeError('Required non-AA and 4x render checks did not pass')
    report={'passed':True,'runs':results,'private_xvfb_returncode':server.returncode,'owned_display_cleaned':server.poll() is not None,
            'limits':'Mesa software GL pixel validation; no hardware GPU, game, audio or visible desktop acceptance.'}
    (args.out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
