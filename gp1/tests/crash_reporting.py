#!/usr/bin/env python3
"""Controlled native crashes only; no game, desktop notification or user saves."""
from pathlib import Path
import argparse
import contextlib
import hashlib
import io
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
from unittest import mock

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import play_native as launcher
import import_mod_settings as settings_import


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--harness',type=Path,required=True)
    destination=parser.add_mutually_exclusive_group(required=True)
    destination.add_argument('--output',type=Path)
    destination.add_argument('--temporary-output',action='store_true',help='Use and remove an owned temporary directory; suitable for repeated CTest runs')
    args=parser.parse_args();temporary=tempfile.TemporaryDirectory(prefix='gpolice-crash-test-') if args.temporary_output else None
    if temporary:args.output=Path(temporary.name)/'run'
    harness=args.harness.resolve();args.output.mkdir(parents=True,exist_ok=False)
    results=[];sha=hashlib.sha256(harness.read_bytes()).hexdigest()
    for mode,expected in [('strict',signal.SIGABRT),('abort',signal.SIGABRT),('long',signal.SIGABRT),('segv',signal.SIGSEGV),('overflow',signal.SIGSEGV),('worker',signal.SIGBUS),('fpe',signal.SIGFPE),('ill',signal.SIGILL),('clean',None)]:
        directory=args.output/mode;directory.mkdir();report={}
        code=launcher.run_game([str(harness),mode],os.environ.copy(),directory,report)
        text=(directory/'crash.txt').read_text();log=(directory/'run.log').read_text()
        assert code==(-expected if expected else 0),(mode,code,log)
        assert report['binary_sha256']==sha and json.loads((directory/'result.json').read_text())==report
        if expected:
            assert '[gpolice-crash-v1]' in text and '[end-gpolice-crash]' in text and len(text.encode())<16384
            assert 'build_sha256='+sha in text and 'function=0x0047db90' in text and 'eax=0x12345678' in text
            build_id=re.search(r'Build ID: ([0-9a-f]+)',subprocess.check_output(['readelf','-n',harness],text=True))[1]
            assert 'elf_build_id='+build_id in text and 'host_ip=0x' in text and text in log
            assert re.search(r'ip_mapping=[0-9a-f]+-[0-9a-f]+ r.x',text)
            assert all(key in text for key in ('process_bits=', 'kernel=', 'cpu=', 'ram_total=', 'unix_time=', 'elapsed_ms=', 'tid=', 'VmRSS:', 'Threads:', 'MemAvailable:'))
            if mode in ('worker','ill','fpe'):
                assert 'sender_pid=' in text and 'fault_address=' not in text
            assert 'renderer=legacy OpenGLVersion=2.1 actual=4.5 Compatibility feature_level=2.1' in text
            assert 'phase=frontend mission_index=3 graphics animation=3 gamma=10' in text
            assert 'fatal texture=0051cc7c PAL metadata=4096/4096' in text
            assert 'test-event=3 ' not in text and 'test-event=4 ' in text and 'test-event=11 ' in text
            assert text.index('test-event=4 ')<text.index('test-event=11 ')

            assert len([line for line in text.splitlines() if ' -> ' in line and line.startswith('0x')])==32
            assert report['termination']['name']==signal.Signals(expected).name
            if mode=='strict':
                assert 'ICALL: unresolved VA 0x00417D08 from 0x0047DB90' in text.split('[preceding game log]',1)[1]
                assert '0x0047db90 -> 0x00417d08' in text
                assert 'ICALL: unresolved' in launcher.failure_summary(report,directory)
            if mode=='long':assert len(text)>8000
            if mode=='worker':assert 'thread=worker' in text
            if mode in ('segv','overflow'):assert 'fault_address=0x' in text
        else:assert not text and report['status']=='exited'
        results.append({'test':mode,'passed':True,'returncode':code,'report_bytes':len(text.encode())})

    # Native renderer guard failures must be visible in the saved short summary,
    # rather than exposing only the generic signal when the full log has a cause.
    directory=args.output/'native-render-reason';directory.mkdir()
    reason='[native-render] engine0x004a1cb4: Resource owner reused a live TEX address without eviction; no legacy fallback'
    (directory/'run.log').write_text(reason+'\n[gpolice-crash-v1]\n[end-gpolice-crash]\n')
    assert reason in launcher.failure_summary({'termination':{'name':'SIGABRT'}},directory)
    reason='[native-render] TEX resource unavailable; refusing legacy graphics fallback'
    (directory/'run.log').write_text(reason+'\n[gpolice-crash-v1]\n[end-gpolice-crash]\n')
    assert reason in launcher.failure_summary({'termination':{'name':'SIGABRT'}},directory)
    (directory/'crash.txt').write_text('monotonic=123 transition=return-to-menu source=0042848e\nfatal engine=004a1cb4 reason=PAL resource unavailable resource_owner=metadata full\n')
    summary=launcher.failure_summary({'termination':{'name':'SIGABRT'}},directory)
    assert 'transition=return-to-menu' in summary and 'resource_owner=metadata full' in summary
    results.append({'test':'native-render-cause-and-transition-in-short-summary','passed':True})

    # Opening/hashing and exec must identify one inode, even during a rebuild.
    directory=args.output/'replaced-path';directory.mkdir();owned=directory/'owned-harness';shutil.copyfile(harness,owned);owned.chmod(0o700)
    real_popen=subprocess.Popen
    def replace_then_launch(*positional,**keywords):
        replacement=directory/'replacement';shutil.copyfile('/bin/true',replacement);replacement.chmod(0o700);replacement.replace(owned)
        return real_popen(*positional,**keywords)
    report={}
    with mock.patch.object(launcher.subprocess,'Popen',replace_then_launch):
        assert launcher.run_game([str(owned),'strict'],os.environ.copy(),directory,report)==-signal.SIGABRT
    assert report['binary_sha256']==sha
    results.append({'test':'exact-open-executable-despite-path-replacement','passed':True})

    # Exercise the user launcher entry point, with a synthetic ELF and private
    # fake preflight records. No original input or application window is used.
    fake_root=args.output/'launcher';fake_root.mkdir()
    (fake_root/'build').mkdir();(fake_root/'config').mkdir()
    template=(ROOT/'config/GPoliceNative.ini').read_bytes()
    (fake_root/'config/GPoliceNative.ini').write_bytes(template)
    live_config=fake_root/'build/GPoliceNative.ini'
    customized=template+b'\n; retained user edit\n';live_config.write_bytes(customized)
    def fake_preflight(*unused):
        return {'snapshot':'strict','data':'unused-test-assets','saves':str(fake_root/'saves'),'binary':str(harness),'binary_sha256':sha}
    notices=[]
    def fake_notice(message,output=None):
        assert output and (output/'result.json').exists() and (output/'crash-summary.txt').exists()
        notices.append(message);return {'requested':True,'method':'test-stub'}
    with mock.patch.object(settings_import,'install',return_value={'synthetic_test':True}),mock.patch.object(launcher.subprocess,'run',return_value=mock.Mock(returncode=0,stderr='')),mock.patch.object(launcher,'ROOT',fake_root),mock.patch.object(launcher,'preflight',fake_preflight),mock.patch.object(launcher,'show_failure',fake_notice),mock.patch.object(sys,'argv',['play_native.py','--controls',str(fake_root/'absent.json')]),contextlib.redirect_stdout(io.StringIO()):
        assert launcher.main()==134
        assert launcher.main()==134
    assert live_config.read_bytes()==customized
    runs=list((fake_root/'local/play-runs').iterdir());assert len(runs)==2 and len(notices)==2
    for directory in runs:
        saved=json.loads((directory/'result.json').read_text())
        assert saved['config_sha256']==hashlib.sha256(customized).hexdigest()
        assert saved['termination']['name']=='SIGABRT' and saved['notification']['requested']
        assert 'ICALL: unresolved' in (directory/'crash-summary.txt').read_text()
    results.append({'test':'launcher-retains-two-crashes-and-requests-visible-errors-after-persistence','passed':True})

    # Check the real notification command construction without showing it.
    fake_process=mock.Mock(pid=1234)
    with mock.patch.dict(os.environ,{'DISPLAY':':private-test'}),mock.patch.object(launcher.shutil,'which',side_effect=lambda name:'/usr/bin/'+name),mock.patch.object(launcher.subprocess,'Popen',return_value=fake_process) as launch,contextlib.redirect_stderr(io.StringIO()):
        notice=launcher.show_failure('Synthetic failure <not markup>',args.output)
        assert notice['requested'] and notice['method']=='zenity'
        assert '--no-markup' in launch.call_args.args[0] and '--text=Synthetic failure <not markup>' in launch.call_args.args[0]
    results.append({'test':'desktop-error-command-without-opening-a-window','passed':True})

    # Invalid inherited descriptors fail explicitly, preserving existing files.
    invalid=subprocess.run([str(harness),'clean'],env=dict(os.environ,GP_CRASH_FD='999999'),capture_output=True,text=True,timeout=5)
    assert invalid.returncode==70 and 'gp_crash_install' in invalid.stderr
    results.append({'test':'invalid-crash-fd-rejected','passed':True})
    evidence={'passed':all(item['passed'] for item in results),'scope':'Synthetic ELF crash and launcher tests only; no game or desktop windows launched','harness_sha256':sha,'results':results}
    (args.output/'result.json').write_text(json.dumps(evidence,indent=2)+'\n')
    print(json.dumps(evidence,indent=2))
    if temporary:temporary.cleanup()

if __name__=='__main__':main()
