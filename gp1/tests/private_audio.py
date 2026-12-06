#!/usr/bin/env python3
"""Synthetic private-sink playback plus exception/startup cleanup regression."""
import argparse,json,pathlib,subprocess,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
from private_audio import PrivateAudio

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--out',required=True,type=pathlib.Path);args=parser.parse_args();out=args.out.resolve();out.mkdir(parents=True,exist_ok=True)
    normal=out/'synthetic';subprocess.run([sys.executable,str(ROOT/'scripts/private_audio.py'),'--smoke',str(normal)],check=True)
    summary=json.loads((normal/'audio-summary.json').read_text());assert summary['cleanup']['passed']
    try:
        with PrivateAudio(out/'exception') as audio:
            raise ValueError('synthetic caller failure')
    except ValueError as error:
        assert str(error)=='synthetic caller failure'
    else:raise AssertionError('Caller exception was swallowed')
    assert audio.summary['cleanup']['passed']
    class FailedRecorder(PrivateAudio):
        def _spawn(self,name,command,stdout=None):
            if name=='monitor':command=[sys.executable,'-c','raise SystemExit(3)']
            return super()._spawn(name,command,stdout)
    try:
        with FailedRecorder(out/'startup-failure'):
            raise AssertionError('Failed recorder was accepted')
    except RuntimeError as error:
        assert 'monitor recorder exited' in str(error),str(error)
    failure_cleanup=json.loads((out/'startup-failure/audio-cleanup.json').read_text());assert failure_cleanup['passed']
    before=(normal/'audio-summary.json').read_bytes()
    try:
        with PrivateAudio(normal):raise AssertionError('Existing artifacts overwritten')
    except FileExistsError:pass
    assert before==(normal/'audio-summary.json').read_bytes()
    report=dict(passed=True,scope='Synthetic SDL audio only; private null sink, no game or main audio server',summary=summary,checks=['explicit private Pulse socket/sink','SDL pulseaudio stereo tone monitor capture','normal exit cleans all owned process groups and runtime','caller exception propagates after cleanup','recorder startup failure cleans servers and runtime','existing artifact refusal without overwrite'],startup_failure_cleanup=failure_cleanup)
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print('Private audio normal/exception/startup-failure/artifact-preservation checks passed')

if __name__=='__main__':main()
