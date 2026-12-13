"""Index source locations by operand role, including forward declarations."""
from mission import ACTIONS,TESTS,statement


def index(source):
    declarations={}
    uses={}
    event_lines={0:(0,"deployment"),1:(0,"start"),2:(0,"handoff")}
    for number,line in enumerate(source.splitlines(),1):
        try:words=statement(line)
        except ValueError:continue
        if not words:continue
        op=words[0]
        if op=="start":event_lines[1]=(number,"start")
        if op in ("group","team","when","objective","message") and len(words)>=2:
            kind={"group":"e","team":"e","when":"t","objective":"o","message":"m"}[op]
            declarations[(kind,words[1])]=number
        if op=="group":
            args=words[2:];spec="e"*len(args)
        elif op=="when" and len(words)>=3:
            event_lines[len(event_lines)]=(number,words[1])
            spec=TESTS.get(words[2],(0,""))[1];args=words[3:]
        elif op == "transfer":
            args=words[2:];spec="e"
        elif op in ACTIONS:
            spec=ACTIONS[op][1];args=words[1:]
        else:continue
        for kind,value in zip(spec,args):
            if kind in "eEtTmo" and value!="-":
                locations=uses.setdefault((kind.lower(),value),[])
                if not locations or locations[-1]!=number:locations.append(number)
    return declarations,uses,event_lines
