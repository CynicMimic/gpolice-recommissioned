"""Owned-disc success debrief text and narration; private mission-cache only."""
import json
import struct
from catalog import FRONT_HASH, word, cstring
from remaster_assets import write_pair
from pal_disc import BOOT_NAME, BOOT_SIZE, BOOT_HASH, checked_member


def debrief_source(disc, mission):
    if mission.category not in ('story','bonus'):
        return dict(text='',voice=None)
    with disc.track.open('rb') as stream:
        front=checked_member(stream,disc.files,'FRONT.BIN',255084,FRONT_HASH)
        boot=checked_member(stream,disc.files,BOOT_NAME,BOOT_SIZE,BOOT_HASH)
    # FRONT60b98: a successful story debrief is record5 in the NEXT briefing.
    # Bonus selectors retain their own group. The final story uses Credits' group.
    selector=mission.selector+1 if mission.category=='story' else mission.selector
    group=(word(front,0x23894+4*selector)-0x80040874)//4
    resource=(word(front,0x23988+4*selector)-0x80040874)//4
    raw=disc.resource(group,resource)
    records={word(raw,word(raw,word(raw,4)+i*4)+4):word(raw,word(raw,word(raw,4)+i*4)) for i in range(word(raw,0))}
    text=cstring(raw,word(raw,records[5])) if 5 in records else ''
    voice=None
    if mission.category=='story':
        bank,channel,number=struct.unpack_from('<hBB',front,0x8007edbc-0x8005c20c+4*(mission.number-1))
        if number!=mission.number:raise ValueError('Unexpected PAL debrief voice table')
        base=word(boot,24)-2048
        filename=cstring(boot,word(boot,0x304ac+4*bank)-base).lstrip('\\').replace('\\','/').split(';')[0]
        voice=dict(file=filename,channel=channel,bank=bank)
    return dict(text=text,voice=voice,selector=selector,group=group,resource=resource)


def export_debrief(disc,mission,directory,track,files,pack):
    from presentation_assets import read_xa
    source=debrief_source(disc,mission)
    (directory/'debrief.txt').write_text(source['text'],encoding='latin1')
    (directory/'debrief.json').write_text(json.dumps(source,indent=2)+'\n', encoding="utf-8")
    if source['voice']:
        voice=source['voice']
        original=read_xa(track,files[voice['file']],voice['channel'])
        write_pair(directory/'audio/debrief.pcm', original, pack.speech(voice['file'],voice['channel'],original))
