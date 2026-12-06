#!/usr/bin/env python3
"""Queue real keyboard input for an owned private probe using observed time.

This helper only appends ordinary X11 keyboard actions to the probe's JSON
queue. It never opens process memory or invokes a game function.
"""
import argparse
import json
import time
from pathlib import Path


def append_actions(queue, observations, actions, delay=.4):
    lines=Path(observations).read_text().splitlines()
    latest=next(json.loads(line) for line in reversed(lines)
                if line.strip() and '"state"' in line)
    elapsed=latest['at']+time.monotonic()-latest['state']['monotonic_seconds']
    existing=json.loads(Path(queue).read_text())
    scheduled=[]
    for key,hold,offset in actions:
        scheduled.append({'at':round(elapsed+delay+offset,4),
                          'key':key,'hold':hold})
    temporary=Path(str(queue)+'.tmp')
    temporary.write_text(json.dumps(existing+scheduled,indent=2)+'\n')
    temporary.replace(queue)
    return scheduled


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('queue',type=Path)
    parser.add_argument('observations',type=Path)
    parser.add_argument('key')
    parser.add_argument('hold',type=float)
    parser.add_argument('--delay',type=float,default=.4)
    args=parser.parse_args()
    if not 0<args.hold<=30 or args.delay<.3:
        parser.error('hold must be in (0,30] and delay at least 0.3 seconds')
    print(json.dumps(append_actions(args.queue,args.observations,
                                  [(args.key,args.hold,0)],args.delay)))


if __name__=='__main__':main()
