"""Reviewed additions from the complete OEM texture/shape audit (2026-11-06).

IDs select artwork, never live registration slots. Rules create offline binary
masks; the renderer accepts them only with an exact normalized image identity.
Rectangle bounds are source texels, left/top inclusive and right/bottom exclusive.
"""
import re

ADDITIONS = {}
def group(ids, kind, rule, threshold=128):
    for rid in ids:
        assert rid not in ADDITIONS, rid
        ADDITIONS[rid] = dict(kind=kind, rule=rule, threshold=threshold)

# Every frame of the reviewed city video-ad sequences, including fades.
VIDEO_AD = re.compile(r'(?:airx\d+|mole\d+|asr\d+|as206|desl\w+|die\d+|boom\w+|flyby\w+|gd\d+|grec\d+|mam\d+|mpg\w+|wanted\d+|webad\d+|wizz\d*)')
SIGN_AD = re.compile(r'(?:imonta[01]|imontb0|iorbit\w+|ifuja\w+|imstar\w+|ideel\w+|giant\d+|iburg\d+)')
NEW_EFFECT = re.compile(r'(?:WRKFLM\d+|wave\d+|plashock\d+|hpnoda\d+|hngena\d+|part2?|swrl0[12]|epp05)')
NEW_HALOS = {'hazpip','hazgrn','hazbgy','iblue0','igreen0','ired0','iyell0','sblue0','sgreen0','sred0','syell0','ttaxhot0','tjetglo0'}
BARRIERS = {7563,7576,9621,9972}

# Reviewed mixed atlases. Masks keep housing, paint, logos and dark panes out.
group([9063, 9064, 9065, 9066, 9067, 9068, 9069, 9070, 9071, 9072, 9073], 'lights', 'bright', 32)
group([6372, 6535, 6598, 6897, 6959, 6991, 6996, 7014, 7021, 7600, 7631, 7649, 7699, 7732, 8045, 8047, 8541, 8635, 8636, 8638, 9405, 9456, 9781, 9791, 10655, 10733, 10758, 10823, 10827, 11004, 11005, 11015, 11495, 11831, 11898, 11918, 11955, 12021, 12033, 12054, 12077, 12175, 12193, 12879, 13263, 13264, 13347, 13528, 13625, 13629, 13630, 13631, 13634, 13921], 'lights', 'bright', 160)
group([9794], 'lights', 'bright', 220)
group([8637], 'lights', 'bright', 228)
group([5174, 5177, 5427, 5433, 5434, 5435, 5436, 5437, 5438, 5439, 5440, 5441, 5454, 5455, 5456, 5457, 5458, 5459, 5460], 'lights', 'cool', 80)
group([6766, 6768, 6958, 7015, 7624, 7651, 7708, 7734, 8041, 8307, 8458, 8582, 8584, 8586, 8591, 8617, 8618, 8626, 8640, 9554, 9797, 9953, 10048, 10252, 10415, 10446, 10447, 11089, 11103, 11104, 11115, 11458, 11459, 11460, 11463, 11464, 11465, 11466, 12679, 13418, 13437, 13438, 13439, 13663, 13862, 13900, 13901, 13902, 13903, 13904, 13920, 14092, 14101], 'lights', 'red', 64)
group([8495, 8496, 8503, 8504, 9350], 'lights', 'signal', 80)
group([6800, 6801, 6815, 6816, 6836, 6837, 8513, 8797, 8912, 9090, 9092, 9184, 9186, 9187, 9188, 9190, 9194, 9196, 9310, 10688, 10689, 10690, 10691, 10703, 10705, 10710, 10730, 11087, 11088, 11122, 11606, 11607, 12554, 12558, 12560, 12790, 12792, 12793, 12795, 12797, 12820, 12824, 12848, 12849, 12850, 13002, 13005, 13006, 13291, 13497], 'windows', 'bright', 128)
group([13933, 13934, 13936, 13960, 13972, 13973, 13974, 13975, 13976, 13977, 13978, 14008, 14030, 14041], 'windows', 'bright', 184)
group([9010], 'windows', 'neutral', 160)
ADDITIONS[8636]['rects']=[[0, 0, 8, 32], [56, 0, 64, 32]]
ADDITIONS[8637]['rects']=[[48, 0, 64, 32]]
ADDITIONS[9791]['rects']=[[0, 32, 12, 54], [52, 32, 64, 54]]
ADDITIONS[9794]['rects']=[[0, 0, 32, 6]]
ADDITIONS[9797]['rects']=[[3, 5, 61, 14]]
ADDITIONS[11458]['rects']=[[0, 0, 14, 32], [50, 0, 64, 32]]
ADDITIONS[13263]['rects']=[[17, 0, 64, 32]]

# Plain-colour source faces. Palette indices are retained through clipping;
# all other faces of these models remain non-emissive. Archive variants are
# generated from every mission table, not inferred from resident handles.
PLAIN_SOURCES = {
    **{rid: ([0],1.0,'tracer core') for rid in range(7202,7210)},
    7214: ([2],.65,'missile engine'), 7217: ([2],.65,'missile engine'),
    7588: ([0],.65,'tanker headlights'),
    7884: ([3],.65,'vehicle lamps'),
    7948: ([0],.65,'streetlamp bulb'),
    10382: ([2,3],.65,'car front and rear lamps'),
    10386: ([0],.55,'building luminous panels'),
    12155: ([0],.65,'three-headed streetlamp bulbs'),
}

def extra_selection(rid,name):
    if rid in BARRIERS:return dict(kind='barriers',rule='full',gain=.35)
    if rid in ADDITIONS:return ADDITIONS[rid]
    if VIDEO_AD.fullmatch(name) or SIGN_AD.fullmatch(name):return dict(kind='billboards',rule='full')
    if NEW_EFFECT.fullmatch(name):return dict(kind='effects',rule='full')
    if name in NEW_HALOS:return dict(kind='lights',rule='full',gain=.25)
    return None

def selected_pixel(selection,x,y,rgba):
    r,g,b,a=rgba
    if not a:return False
    if 'rects' in selection and not any(l<=x<rr and t<=y<bb for l,t,rr,bb in selection['rects']):return False
    rule=selection['rule'];threshold=selection.get('threshold',128)
    if rule=='chromatic':return max(r,g,b)>=threshold and max(r,g,b)-min(r,g,b)>=16
    if rule=='warm':return r>=threshold and g>=threshold*.75 and r>=g*.9 and g>=b*1.15
    if rule=='neutral':return min(r,g,b)>=threshold
    if rule=='bright':return max(r,g,b)>=threshold
    if rule=='red':return r>=threshold and r>=g*1.8 and r>=b*1.8
    if rule=='cool':return max(g,b)>=threshold and max(g,b)>=r*1.5
    if rule=='signal':return (r>=threshold and r>=g*1.8 and r>=b*1.8) or (g>=threshold and g>=r*1.4 and g>=b*1.4)
    raise ValueError(rule)

# Separately coloured window texels on these atlases include dim green, cyan
# and amber rooms. Brightness alone incorrectly selected only some rooms.
HIGHRISE = re.compile(r'b\d+[ab]')
def window_selection(rid,name):
    if HIGHRISE.fullmatch(name) or rid in {10703,10705,10710}:
        return dict(kind='windows',rule='chromatic',threshold=64)
    if rid in {13933,13934,13936,13960,13972,13973,13974,13976,13977,13978}:
        return dict(kind='windows',rule='warm',threshold=100)
    return None
