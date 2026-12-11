#!/usr/bin/env python3
"""Generate the selective bloom catalogue (docs/BLOOM.md).

Which world textures glow, how strongly, and which of their texels. Two
reviewed sources, keyed by the sequel's PAL TEX resource numbers:

* FIRST_GAME: 278 sequel textures whose image is the first G-Police's own
  (docs/REUSED-ASSETS.md, verification/evidence/2026-11-26-asset-reuse.json),
  with that game's reviewed bloom class, gain and texel rule copied from its
  catalogue audit (native-recomp evidence/bloom-catalog-audit-20261106.json,
  scripts/bloom_selection.py). The last field is the first game's PC name.
* SEQUEL: the sequel's own art, reviewed on 27 November 2026 from contact
  sheets of every world texture with bright texels: building windows, lamp
  strips, neon signs and adverts, fire and glow sprites. HUD art, fonts,
  planets and asteroid rock are deliberately absent. (27 November 2026:
  cockpit screens were absent too, as the first game kept cockpit surfaces
  dark.)
* COCKPIT (10 December 2026, at the player's request): the cockpit screens
  and indicator lamps of every flyable craft, reviewed from contact sheets
  of each cockpit SHP's materials. Kind "cockpit": their lit texels glow and
  stay out of the cockpit shadows (docs/SHADOWS.md#cockpit-shadows).

An animated material lists its frames on the disc; SEQUEL entries marked as
animated give every frame the same class. Each generated row carries the
image's size and FNV-64 fingerprint (decoded RGB 0..4 read as 0, as the first
game's identity), so the renderer accepts a rule only for the exact reviewed
image. Masks are computed at load time from the rule; no artwork is changed.

Input: imported mission worlds (WOJWLD5 world.bin, default every one under
.local/native-mission). Output: native/mission/bloom_catalog.inc and an audit
JSON. --check compares instead of writing; --preview DIR writes source/mask
sheets.
"""
import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GAINS = {"windows": .55, "lights": .65, "billboards": .35, "effects": 1.0, "barriers": .35, "halos": .25,
         "cockpit": .35}
KINDS = list(GAINS)

# id: (kind, gain, rule, threshold, rects, first-game PC name)
FIRST_GAME = {
    298: ('lights', 0.65, 'bright', 160, None, 'hvside14'),
    1790: ('lights', 0.65, 'bright', 160, None, 'tcarwin2'),
    1828: ('lights', 0.65, 'bright', 160, None, 'tcarwin0'),
    1830: ('lights', 0.65, 'red', 64, None, 'tcbak0'),
    1878: ('lights', 0.65, 'bright', 160, None, 'plorryb0'),
    1887: ('lights', 0.65, 'red', 64, None, 'plorryj0'),
    1911: ('lights', 0.65, 'bright', 160, None, 'plocarf0'),
    1913: ('lights', 0.65, 'red', 64, None, 'plocare0'),
    1929: ('lights', 0.65, 'bright', 160, None, 'tskgbtv1'),
    1950: ('lights', 0.65, 'bright', 160, None, 'cciv1f0'),
    1951: ('billboards', 0.35, 'full', None, None, 'ckrgoa0'),
    1952: ('billboards', 0.35, 'full', None, None, 'ckrgob0'),
    1971: ('lights', 0.65, 'bright', 160, None, 'biktex11'),
    2003: ('lights', 0.65, 'bright', 160, None, 'towrd0'),
    2008: ('billboards', 0.35, 'full', None, None, 'itax30'),
    2031: ('billboards', 0.35, 'full', None, None, 'ifuji20'),
    2056: ('lights', 0.65, 'bright', 160, None, 'cbik1e0'),
    2125: ('lights', 0.65, 'bright', 160, None, 'crdcrt0'),
    2134: ('lights', 0.65, 'bright', 160, None, 'cjeepb1'),
    2182: ('lights', 0.65, 'bright', 160, None, 'tskgbtv2'),
    2188: ('lights', 0.65, 'bright', 160, None, 'cair1k0'),
    2317: ('barriers', 0.35, 'full', None, None, 'iforce10'),
    2330: ('barriers', 0.35, 'full', None, None, 'iforce20'),
    2343: ('barriers', 0.35, 'full', None, None, 'iforce30'),
    2434: ('lights', 0.65, 'red', 64, None, 'hfltbdc0'),
    2448: ('lights', 0.25, 'full', None, None, 'tjetglo0'),
    2474: ('lights', 0.65, 'red', 64, None, 'apcj01'),
    2834: ('lights', 0.65, 'bright', 160, None, 'apcr01'),
    2938: ('effects', 1.0, 'full', None, None, 'ngl16'),
    2972: ('effects', 1.0, 'full', None, None, 'flash2'),
    2973: ('effects', 1.0, 'full', None, None, 'flash1'),
    3132: ('effects', 1.0, 'full', None, None, 'gcruise1'),
    3953: ('lights', 0.65, 'bright', 160, None, 'gprr01'),
    3958: ('lights', 0.65, 'bright', 160, None, 'gprg01'),
    3974: ('lights', 0.65, 'red', 64, None, 'rgngm0'),
    4019: ('lights', 0.65, 'bright', 160, None, 'infytrh0'),
    4068: ('lights', 0.65, 'bright', 160, None, 'hrogh0'),
    4477: ('lights', 0.65, 'signal', 80, None, 'trafmp1'),
    5213: ('effects', 1.0, 'full', None, None, 'expla1'),
    5216: ('effects', 1.0, 'full', None, None, 'expla2'),
    5219: ('effects', 1.0, 'full', None, None, 'expla3'),
    5222: ('effects', 1.0, 'full', None, None, 'expla4'),
    5225: ('effects', 1.0, 'full', None, None, 'expla5'),
    5228: ('effects', 1.0, 'full', None, None, 'expla6'),
    5231: ('effects', 1.0, 'full', None, None, 'expla7'),
    5234: ('effects', 1.0, 'full', None, None, 'expla8'),
    5237: ('effects', 1.0, 'full', None, None, 'expla9'),
    5240: ('effects', 1.0, 'full', None, None, 'expla10'),
    5243: ('effects', 1.0, 'full', None, None, 'expla11'),
    5246: ('effects', 1.0, 'full', None, None, 'expla12'),
    5248: ('effects', 1.0, 'full', None, None, 'expla13'),
    5250: ('effects', 1.0, 'full', None, None, 'expla14'),
    5252: ('effects', 1.0, 'full', None, None, 'expla15'),
    5254: ('effects', 1.0, 'full', None, None, 'xo01'),
    5257: ('effects', 1.0, 'full', None, None, 'xo02'),
    5260: ('effects', 1.0, 'full', None, None, 'xo03'),
    5263: ('effects', 1.0, 'full', None, None, 'xo04'),
    5266: ('effects', 1.0, 'full', None, None, 'xo05'),
    5269: ('effects', 1.0, 'full', None, None, 'xo06'),
    5272: ('effects', 1.0, 'full', None, None, 'xo07'),
    5275: ('effects', 1.0, 'full', None, None, 'xo07'),
    5278: ('effects', 1.0, 'full', None, None, 'xo09'),
    5281: ('effects', 1.0, 'full', None, None, 'xo10'),
    5283: ('effects', 1.0, 'full', None, None, 'xo11'),
    5285: ('effects', 1.0, 'full', None, None, 'xo12'),
    5287: ('effects', 1.0, 'full', None, None, 'xo13'),
    5289: ('effects', 1.0, 'full', None, None, 'expl01'),
    5292: ('effects', 1.0, 'full', None, None, 'expl02'),
    5295: ('lights', 0.25, 'full', None, None, 'hazeorng'),
    5298: ('lights', 0.25, 'full', None, None, 'lasglow'),
    5300: ('lights', 0.25, 'full', None, None, 'hazpip'),
    5302: ('lights', 0.25, 'full', None, None, 'hazgrn'),
    5304: ('lights', 0.25, 'full', None, None, 'hazbgy'),
    5309: ('lights', 0.25, 'full', None, None, 'glo01'),
    5312: ('lights', 0.25, 'full', None, None, 'glo05'),
    5314: ('lights', 0.25, 'full', None, None, 'glo04'),
    5316: ('lights', 0.25, 'full', None, None, 'glo03'),
    5318: ('lights', 0.25, 'full', None, None, 'gloweng'),
    5320: ('lights', 0.25, 'full', None, None, 'hedlit'),
    5322: ('effects', 1.0, 'full', None, None, 'ngl10'),
    5324: ('effects', 1.0, 'full', None, None, 'ngl11'),
    5326: ('effects', 1.0, 'full', None, None, 'ngl12'),
    5328: ('effects', 1.0, 'full', None, None, 'ngl13'),
    5330: ('effects', 1.0, 'full', None, None, 'ngl14'),
    5332: ('effects', 1.0, 'full', None, None, 'ngl15'),
    5334: ('effects', 1.0, 'full', None, None, 'ngl16'),
    5336: ('effects', 1.0, 'full', None, None, 'ngl17'),
    5338: ('effects', 1.0, 'full', None, None, 'ngl18'),
    5340: ('effects', 1.0, 'full', None, None, 'ngl19'),
    5342: ('lights', 0.25, 'full', None, None, 'plshaz'),
    5344: ('lights', 0.25, 'full', None, None, 'iblue0'),
    5346: ('lights', 0.25, 'full', None, None, 'igreen0'),
    5348: ('lights', 0.25, 'full', None, None, 'ired0'),
    5350: ('lights', 0.25, 'full', None, None, 'iyell0'),
    5352: ('lights', 0.25, 'full', None, None, 'sblue0'),
    5354: ('lights', 0.25, 'full', None, None, 'sgreen0'),
    5356: ('lights', 0.25, 'full', None, None, 'sred0'),
    5358: ('lights', 0.25, 'full', None, None, 'syell0'),
    5392: ('effects', 1.0, 'full', None, None, 'spike'),
    5395: ('effects', 1.0, 'full', None, None, 'spike2'),
    5397: ('effects', 1.0, 'full', None, None, 'part'),
    5400: ('effects', 1.0, 'full', None, None, 'part2'),
    5403: ('effects', 1.0, 'full', None, None, 'swrl02'),
    5404: ('effects', 1.0, 'full', None, None, 'swrl01'),
    5409: ('effects', 1.0, 'full', None, None, 'muzf01'),
    5412: ('effects', 1.0, 'full', None, None, 'trac01'),
    5415: ('effects', 1.0, 'full', None, None, 'trac02'),
    5417: ('effects', 1.0, 'full', None, None, 'trac07'),
    5419: ('effects', 1.0, 'full', None, None, 'trac03'),
    5421: ('effects', 1.0, 'full', None, None, 'trac04'),
    5423: ('effects', 1.0, 'full', None, None, 'trac05'),
    5425: ('effects', 1.0, 'full', None, None, 'trac08'),
    5427: ('effects', 1.0, 'full', None, None, 'trac06'),
    5435: ('effects', 1.0, 'full', None, None, 'plsmn'),
    5436: ('effects', 1.0, 'full', None, None, 'plsbod'),
    5441: ('effects', 1.0, 'full', None, None, 'plashock1'),
    5444: ('effects', 1.0, 'full', None, None, 'plashock2'),
    5446: ('effects', 1.0, 'full', None, None, 'plashock3'),
    5448: ('effects', 1.0, 'full', None, None, 'plashock4'),
    5450: ('effects', 1.0, 'full', None, None, 'plashock5'),
    5452: ('effects', 1.0, 'full', None, None, 'epp05'),
    5455: ('effects', 1.0, 'full', None, None, 'laz01'),
    5660: ('lights', 0.65, 'bright', 160, None, 'rgcare0'),
    5661: ('lights', 0.65, 'bright', 160, [[0, 0, 8, 32], [56, 0, 64, 32]], 'rgcarb0'),
    5662: ('lights', 0.65, 'bright', 228, [[48, 0, 64, 32]], 'rgcarc0'),
    5663: ('lights', 0.65, 'bright', 160, None, 'rgcarg0'),
    5665: ('lights', 0.65, 'red', 64, None, 'rgcarf0'),
    5964: ('lights', 0.65, 'red', 64, None, 'brd07'),
    6761: ('windows', 0.55, 'bright', 128, None, 'cnanfj0'),
    7386: ('lights', 0.65, 'red', 64, None, 'rmchtc0'),
    7417: ('billboards', 0.35, 'full', None, None, 'isign10'),
    7418: ('billboards', 0.35, 'full', None, None, 'isign11'),
    7419: ('billboards', 0.35, 'full', None, None, 'isign12'),
    7420: ('billboards', 0.35, 'full', None, None, 'isign13'),
    7421: ('billboards', 0.35, 'full', None, None, 'isign14'),
    7422: ('billboards', 0.35, 'full', None, None, 'isign15'),
    7423: ('billboards', 0.35, 'full', None, None, 'isign19'),
    7432: ('billboards', 0.35, 'full', None, None, 'hsign30'),
    7433: ('billboards', 0.35, 'full', None, None, 'hsign31'),
    7434: ('billboards', 0.35, 'full', None, None, 'hsign32'),
    7435: ('billboards', 0.35, 'full', None, None, 'hsign33'),
    7436: ('billboards', 0.35, 'full', None, None, 'hsign34'),
    7437: ('billboards', 0.35, 'full', None, None, 'hsign35'),
    7438: ('billboards', 0.35, 'full', None, None, 'hsign36'),
    7439: ('billboards', 0.35, 'full', None, None, 'hsign37'),
    7440: ('billboards', 0.35, 'full', None, None, 'hsign38'),
    7441: ('billboards', 0.35, 'full', None, None, 'hsign39'),
    7442: ('billboards', 0.35, 'full', None, None, 'hsign40'),
    7443: ('billboards', 0.35, 'full', None, None, 'hsign41'),
    7444: ('billboards', 0.35, 'full', None, None, 'hsign42'),
    7445: ('billboards', 0.35, 'full', None, None, 'hsign43'),
    7446: ('billboards', 0.35, 'full', None, None, 'hsign44'),
    7447: ('billboards', 0.35, 'full', None, None, 'hsign45'),
    7467: ('billboards', 0.35, 'full', None, None, 'hsign83'),
    7468: ('billboards', 0.35, 'full', None, None, 'hsign84'),
    7469: ('billboards', 0.35, 'full', None, None, 'hsign83'),
    7472: ('billboards', 0.35, 'full', None, None, 'hsign85'),
    7476: ('billboards', 0.35, 'full', None, None, 'hsign86'),
    7478: ('billboards', 0.35, 'full', None, None, 'hsign88'),
    7492: ('billboards', 0.35, 'full', None, None, 'hsign10'),
    7493: ('billboards', 0.35, 'full', None, None, 'hsign10'),
    7494: ('billboards', 0.35, 'full', None, None, 'hsign12'),
    7495: ('billboards', 0.35, 'full', None, None, 'hsign14'),
    7496: ('billboards', 0.35, 'full', None, None, 'hsign14'),
    7497: ('billboards', 0.35, 'full', None, None, 'hsign15'),
    7498: ('billboards', 0.35, 'full', None, None, 'hsign15'),
    7499: ('billboards', 0.35, 'full', None, None, 'hsign17'),
    7511: ('billboards', 0.35, 'full', None, None, 'deslb0'),
    7512: ('billboards', 0.35, 'full', None, None, 'deslb1'),
    7513: ('billboards', 0.35, 'full', None, None, 'deslb2'),
    7514: ('billboards', 0.35, 'full', None, None, 'deslb3'),
    7515: ('billboards', 0.35, 'full', None, None, 'deslb4'),
    7516: ('billboards', 0.35, 'full', None, None, 'deslb5'),
    7517: ('billboards', 0.35, 'full', None, None, 'deslb6'),
    7518: ('billboards', 0.35, 'full', None, None, 'deslb7'),
    7519: ('billboards', 0.35, 'full', None, None, 'deslb8'),
    7520: ('billboards', 0.35, 'full', None, None, 'deslb9'),
    7521: ('billboards', 0.35, 'full', None, None, 'deslb10'),
    7522: ('billboards', 0.35, 'full', None, None, 'deslb11'),
    7523: ('billboards', 0.35, 'full', None, None, 'deslb12'),
    7538: ('billboards', 0.35, 'full', None, None, 'deslb0'),
    7539: ('billboards', 0.35, 'full', None, None, 'desla1'),
    7540: ('billboards', 0.35, 'full', None, None, 'desla2'),
    7541: ('billboards', 0.35, 'full', None, None, 'desla3'),
    7542: ('billboards', 0.35, 'full', None, None, 'desla4'),
    7543: ('billboards', 0.35, 'full', None, None, 'desla5'),
    7544: ('billboards', 0.35, 'full', None, None, 'desla6'),
    7545: ('billboards', 0.35, 'full', None, None, 'desla7'),
    7546: ('billboards', 0.35, 'full', None, None, 'desla8'),
    7547: ('billboards', 0.35, 'full', None, None, 'desla9'),
    7548: ('billboards', 0.35, 'full', None, None, 'desla10'),
    7549: ('billboards', 0.35, 'full', None, None, 'desla11'),
    7550: ('billboards', 0.35, 'full', None, None, 'desla12'),
    7956: ('effects', 1.0, 'full', None, None, 'sprka0'),
    7957: ('effects', 1.0, 'full', None, None, 'sprka1'),
    7958: ('effects', 1.0, 'full', None, None, 'sprka2'),
    7959: ('effects', 1.0, 'full', None, None, 'sprka3'),
    7960: ('effects', 1.0, 'full', None, None, 'sprka4'),
    7961: ('effects', 1.0, 'full', None, None, 'sprka5'),
    8534: ('lights', 0.65, 'bright', 160, None, 'rgpftg0'),
    9297: ('effects', 1.0, 'full', None, None, 'hpnoda0'),
    9298: ('effects', 1.0, 'full', None, None, 'hpnoda1'),
    9299: ('effects', 1.0, 'full', None, None, 'hpnoda2'),
    9300: ('effects', 1.0, 'full', None, None, 'hpnoda3'),
    9301: ('effects', 1.0, 'full', None, None, 'hpnoda4'),
    9302: ('effects', 1.0, 'full', None, None, 'hpnoda5'),
    9303: ('effects', 1.0, 'full', None, None, 'hpnoda6'),
    9304: ('effects', 1.0, 'full', None, None, 'hpnoda7'),
    9305: ('effects', 1.0, 'full', None, None, 'hpnoda8'),
    9377: ('lights', 0.65, 'cool', 80, None, 'iblmpa0'),
    9378: ('lights', 0.65, 'cool', 80, None, 'iblmpa1'),
    9379: ('lights', 0.65, 'cool', 80, None, 'iblmpa2'),
    9380: ('lights', 0.65, 'cool', 80, None, 'iblmpa3'),
    9381: ('lights', 0.65, 'cool', 80, None, 'iblmpa4'),
    9382: ('lights', 0.65, 'cool', 80, None, 'iblmpa5'),
    9383: ('lights', 0.65, 'cool', 80, None, 'iblmpa6'),
    9480: ('billboards', 0.35, 'full', None, None, 'iorbit10'),
    9481: ('billboards', 0.35, 'full', None, None, 'iorbit11'),
    9482: ('billboards', 0.35, 'full', None, None, 'iorbit10'),
    9483: ('billboards', 0.35, 'full', None, None, 'iorbit10'),
    9484: ('billboards', 0.35, 'full', None, None, 'iorbit10'),
    9485: ('billboards', 0.35, 'full', None, None, 'iorbit10'),
    9486: ('billboards', 0.35, 'full', None, None, 'iorbit19'),
    9487: ('billboards', 0.35, 'full', None, None, 'iorbit19'),
    9488: ('billboards', 0.35, 'full', None, None, 'iorbit19'),
    9489: ('billboards', 0.35, 'full', None, None, 'iorbit19'),
    9490: ('billboards', 0.35, 'full', None, None, 'iorbit19'),
    9491: ('billboards', 0.35, 'full', None, None, 'iorbit19'),
    9492: ('billboards', 0.35, 'full', None, None, 'iorbit1e'),
    9493: ('billboards', 0.35, 'full', None, None, 'iorbit1e'),
    9494: ('billboards', 0.35, 'full', None, None, 'iorbit1e'),
    9511: ('billboards', 0.35, 'full', None, None, 'ifuja1'),
    9512: ('billboards', 0.35, 'full', None, None, 'ifuja2'),
    9513: ('billboards', 0.35, 'full', None, None, 'ifuja3'),
    9514: ('billboards', 0.35, 'full', None, None, 'ifuja4'),
    9515: ('billboards', 0.35, 'full', None, None, 'ifuja5'),
    9516: ('billboards', 0.35, 'full', None, None, 'ifuja0'),
    9524: ('billboards', 0.35, 'full', None, None, 'hsign71'),
    9525: ('billboards', 0.35, 'full', None, None, 'hsign72'),
    9526: ('billboards', 0.35, 'full', None, None, 'hsign73'),
    9527: ('billboards', 0.35, 'full', None, None, 'hsign74'),
    9528: ('billboards', 0.35, 'full', None, None, 'hsign75'),
    9529: ('billboards', 0.35, 'full', None, None, 'hsign76'),
    9537: ('billboards', 0.35, 'full', None, None, 'hsign61'),
    9538: ('billboards', 0.35, 'full', None, None, 'hsign62'),
    9539: ('billboards', 0.35, 'full', None, None, 'hsign63'),
    9540: ('billboards', 0.35, 'full', None, None, 'hsign64'),
    9541: ('billboards', 0.35, 'full', None, None, 'hsign65'),
    9542: ('billboards', 0.35, 'full', None, None, 'hsign66'),
    9543: ('billboards', 0.35, 'full', None, None, 'hsign60'),
    9544: ('billboards', 0.35, 'full', None, None, 'hsign67'),
    9554: ('billboards', 0.35, 'full', None, None, 'hsign100'),
    9555: ('billboards', 0.35, 'full', None, None, 'hsign101'),
    9556: ('billboards', 0.35, 'full', None, None, 'hsign102'),
    9557: ('billboards', 0.35, 'full', None, None, 'hsign103'),
    9558: ('billboards', 0.35, 'full', None, None, 'hsign104'),
    9559: ('billboards', 0.35, 'full', None, None, 'hsign105'),
    9560: ('billboards', 0.35, 'full', None, None, 'hsign106'),
    9561: ('billboards', 0.35, 'full', None, None, 'hsign107'),
    9562: ('billboards', 0.35, 'full', None, None, 'hsign108'),
    9563: ('billboards', 0.35, 'full', None, None, 'hsign109'),
    9575: ('billboards', 0.35, 'full', None, None, 'imstar10'),
    9594: ('lights', 0.65, 'cool', 80, None, 'towrb0'),
    9597: ('lights', 0.65, 'cool', 80, None, 'towra0'),
    9598: ('billboards', 0.35, 'full', None, None, 'imontb0'),
    9603: ('billboards', 0.35, 'full', None, None, 'imonta0'),
    9604: ('billboards', 0.35, 'full', None, None, 'imonta1'),
    9740: ('windows', 0.55, 'bright', 184, None, 'pscpr1c0'),
    9741: ('windows', 0.55, 'bright', 184, None, 'pscpr1b0'),
    9742: ('windows', 0.55, 'bright', 128, None, 'pscpr1d0'),
    9875: ('lights', 0.65, 'bright', 160, None, 'ilita1'),
    9876: ('lights', 0.65, 'bright', 160, None, 'ilita2'),
    9877: ('lights', 0.65, 'bright', 160, None, 'ilita3'),
    9878: ('lights', 0.65, 'bright', 160, None, 'ilita4'),
    9879: ('lights', 0.65, 'bright', 160, None, 'ilita5'),
    9880: ('lights', 0.65, 'bright', 160, None, 'ilita6'),
    9881: ('lights', 0.65, 'bright', 160, None, 'ilita7'),
    9958: ('lights', 0.65, 'bright', 160, None, 'cgpbmg0'),
}

# The sequel's own art. id: (kind, rule, threshold, animated). Gains are the
# first game's per kind (GAINS).
SEQUEL = {}


def group(kind, rule, threshold, ids, animated=()):
    for i in ids:
        assert i not in SEQUEL and i not in FIRST_GAME, i
        SEQUEL[i] = (kind, rule, threshold, i in animated)


# Building facades: small lit windows on dark walls. The grey panes are
# from about 104 up in every channel; the walls stay below it, and coloured
# edge highlights fail the all-channel (neutral) test.
group("windows", "neutral", 104, [5767, 5768, 5852, 5853, 5854, 5855, 5856, 5857, 5917, 5921, 5923, 5924, 5925,
      6384, 6528, 6577, 6578, 6580, 6582, 6909, 6910, 6911, 7008, 7009, 7010, 7011, 7015, 7032, 9618, 9619, 9633])
# Brown facades with cream windows.
group("windows", "bright", 104, [8167, 8169, 8170, 8171, 8175, 8177, 8190, 8191])
group("windows", "bright", 96, [6249])
# Orbital station windows: blue panes.
group("windows", "cool", 100, [9155, 9158, 9164])
# Lamp panels, light strips, engine glows and beacons.
group("lights", "bright", 128, [412, 414, 424, 821, 822, 2355, 2408, 4112, 4204, 5549, 6392, 6529, 7195, 7290,
      7601, 7603, 7892, 8002, 8224], animated={6392})
group("lights", "bright", 160, [787, 2197, 2734, 4398, 6651, 6793, 6879, 9048, 9413])
group("lights", "bright", 200, [4229, 8222])
# Light tubes and LED rows with white or pale cores: by brightness.
group("lights", "bright", 128, [660, 675, 2198, 2358, 2424, 5529, 6010, 6011, 6391, 6474, 6596, 6956, 7878,
      8766, 8852, 8876, 9324], animated={6010, 6596, 8766})
# Blue or cyan lights set in coloured panels: the blue texels only.
group("lights", "cool", 80, [2005, 5966, 9365, 9366, 9367, 9368, 9369, 9866], animated={9365, 9367, 9369, 9866})
group("lights", "red", 128, [292, 2199, 8133, 8853])
# Soft glow sprites already drawn as halos: the first game's weak halo gain.
group("halos", "full", 0, [815, 823, 968, 5141, 5360, 5363, 5366, 5369, 5372, 5686, 6356, 6393, 6476, 7241],
      animated={6393, 6476})
# Neon signs, logos and animated adverts (every frame, including fades).
group("billboards", "full", 0, [2373, 2397, 2842, 3111, 3400, 3401, 5567, 6214, 6215, 6217, 6255, 6256, 6257, 6272,
      6284, 6294, 6295, 6296, 6300, 6327, 6337, 6338, 6750, 6807, 6854, 7040, 7283, 7378, 7379, 7413, 7414,
      7465, 7466, 7509, 7510, 7569, 8131, 8132, 8174, 8279, 8280, 8362, 8365, 8368, 9419, 9472, 9473, 9474,
      9475, 9476, 9477, 9578, 9581, 9595, 9723, 9915],
      animated={6255, 6256, 6257, 6327, 6337, 6338, 7413, 7414, 7465, 7466, 7509, 7510, 9472, 9473, 9474, 9475,
                9476, 9477, 9578, 9595})
group("billboards", "warm", 128, [8366])
# The dome force field and gate fields (TEX 2272 and its frames), the
# first game's barrier class.
group("barriers", "full", 0, [2272], animated={2272})
# Fire and fireballs.
group("effects", "full", 0, [963, 976, 977, 978, 979, 5095, 5097, 5099, 5101, 5103, 5105, 5107, 5109, 5111, 5113,
      5115, 5117, 5119, 5121, 5123, 8558, 9290], animated={8558, 9290})
# 9290's frames are the first game's hpnoda plasma frames (effects).
# Cockpit screens and lamps (10 December 2026): the animated displays of the
# Havoc and Venom (SHP 3044), Raptor (3494), Corsair (3851) and Rhino (3658)
# cockpits, and the static panels with indicator LEDs.
# Coloured texels only: the green text and graphs, red, blue and magenta
# indicators. The dark screen backgrounds, grey bezels and panel greys fail
# the chromatic test. Left out: TEX 3508 (a dim grey stripe, peak 77), 3136
# (one white canopy glint), 3143 (three stray texels).
group("cockpit", "chromatic", 64, [3140, 3142, 3145, 3512, 3513, 3735, 3736, 3874, 3471, 3144, 3146, 3509, 3511,
      3514], animated={3140, 3142, 3145, 3512, 3513, 3735, 3736, 3874})


def selected(rule, threshold, rects, x, y, px):
    """The first game's texel rules (scripts/bloom_selection.py selected_pixel)."""
    r, g, b, a = px
    if not a:
        return False
    if rects and not any(l <= x < rr and t <= y < bb for l, t, rr, bb in rects):
        return False
    if rule == "full":
        return True
    if rule == "chromatic":
        return max(r, g, b) >= threshold and max(r, g, b) - min(r, g, b) >= 16
    if rule == "warm":
        return r >= threshold and g >= threshold * .75 and r >= g * .9 and g >= b * 1.15
    if rule == "neutral":
        return min(r, g, b) >= threshold
    if rule == "bright":
        return max(r, g, b) >= threshold
    if rule == "red":
        return r >= threshold and r >= g * 1.8 and r >= b * 1.8
    if rule == "cool":
        return max(g, b) >= threshold and max(g, b) >= r * 1.5
    if rule == "signal":
        return (r >= threshold and r >= g * 1.8 and r >= b * 1.8) or (g >= threshold and g >= r * 1.4 and g >= b * 1.4)
    raise ValueError(rule)


def fnv64(rgba):
    h = 0xcbf29ce484222325
    for i, byte in enumerate(rgba):
        if i % 4 != 3 and byte <= 4:
            byte = 0
        h = ((h ^ byte) * 0x100000001b3) & 0xffffffffffffffff
    return h


def read_worlds(paths):
    """TEX id -> (w, h, rgba) and animated base -> frames from WOJWLD5 caches."""
    textures, animations = {}, {}
    for path in paths:
        with open(path, "rb") as f:
            if f.read(8) != b"WOJWLD5\0":
                continue
            u32 = lambda: struct.unpack("<I", f.read(4))[0]
            f.read(24)
            u32()
            for _ in range(u32()):
                i, w, h = u32(), u32(), u32()
                rgba = f.read(w * h * 4)
                if i in textures and textures[i] != (w, h, rgba):
                    sys.exit(f"TEX {i} differs between imported worlds ({path})")
                textures[i] = (w, h, rgba)
            for _ in range(u32()):
                u32()
                for _ in range(u32()):
                    _, count = struct.unpack("<iI", f.read(8))
                    f.seek(32 * count, 1)
            for _ in range(u32()):
                i = u32()
                u32()
                n = u32()
                animations[i] = [u32() for _ in range(n)]
    return textures, animations


def mask_of(e, w, h, rgba):
    return [selected(e["rule"], e["threshold"], e["rects"], q % w, q // w, rgba[4 * q:4 * q + 4]) for q in range(w * h)]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("worlds", nargs="*", type=Path)
    ap.add_argument("--output", type=Path, default=ROOT / "native/mission/bloom_catalog.inc")
    ap.add_argument("--audit", type=Path, default=ROOT / "verification/evidence/2026-12-10-bloom-catalog.json")
    ap.add_argument("--previous", type=Path, default=ROOT / "verification/evidence/2026-11-27-bloom-catalog.json",
                    help="earlier audit whose rows are carried forward for textures absent from the imported worlds")
    ap.add_argument("--check", action="store_true", help="compare with the committed files instead of writing")
    ap.add_argument("--preview", type=Path, help="write review sheets of sources and masks here")
    a = ap.parse_args()
    worlds = a.worlds or sorted((ROOT / ".local/native-mission").glob("*/world.bin"))
    textures, animations = read_worlds(worlds)
    if not textures:
        sys.exit("no imported WOJWLD5 worlds found; import a mission with ./play first")
    # Rows of an earlier audit stand for reviewed textures that no imported
    # world holds now (the private world cache is rebuilt per mission).
    previous = {}
    if a.previous and a.previous.exists():
        previous = {r["id"]: r for r in json.loads(a.previous.read_text())["rows"]}
    entries = {}
    for i, (kind, gain, rule, threshold, rects, name) in FIRST_GAME.items():
        entries[i] = dict(kind=kind, gain=gain, rule=rule, threshold=threshold or 0, rects=rects or [],
                          origin="first game: " + name)
    for i, (kind, rule, threshold, animated) in SEQUEL.items():
        if animated and i not in animations:
            frames = [r for r, row in previous.items() if row["origin"] == f"sequel review: frame of {i}"]
            assert i in previous, (i, "not animated in the imported worlds or the previous audit")
        else:
            frames = animations.get(i, [])
        members = [i] + (sorted(set(frames) - {i}) if animated else [])
        for m in members:
            if m in entries:   # a frame reviewed on its own or by the first game: keep it
                assert entries[m]["kind"] == kind or entries[m]["origin"].startswith("first"), (m, entries[m])
                continue
            entries[m] = dict(kind=kind, gain=GAINS[kind], rule=rule, threshold=threshold, rects=[],
                              origin="sequel review" + (f": frame of {i}" if m != i else ""))
    rows, missing = [], []
    for i in sorted(entries):
        e = entries[i]
        if i not in textures:
            old = previous.get(i)
            if old and all(old[k] == e[k] for k in ("kind", "gain", "rule", "threshold", "rects", "origin")):
                rows.append(dict(old, carried_from=str(a.previous.relative_to(ROOT))))
                continue
            missing.append(i)
            continue
        w, h, rgba = textures[i]
        rows.append(dict(id=i, width=w, height=h, fnv64=f"{fnv64(rgba):016x}", rgba_sha256=hashlib.sha256(rgba).hexdigest(),
                         selected_texels=sum(mask_of(e, w, h, rgba)), **e))
    lines = ["// Generated by native/mission/bloom_catalog.py; do not edit. See docs/BLOOM.md.",
             "// id, width, height, FNV-64 of the RGBA image (RGB 0..4 as 0), kind, gain, rule, threshold, rects."]
    for r in rows:
        rects = r["rects"] + [[0, 0, 0, 0]] * (2 - len(r["rects"]))
        rect_text = ",".join("{%d,%d,%d,%d}" % tuple(x) for x in rects)
        lines.append(f"{{{r['id']},{r['width']},{r['height']},UINT64_C(0x{r['fnv64']}),Kind::{r['kind']},{r['gain']}f,"
                     f"Rule::{r['rule']},{r['threshold']},{len(r['rects'])},{{{rect_text}}}}}, // {r['origin']}")
    text = "\n".join(lines) + "\n"
    audit = {"generator": "native/mission/bloom_catalog.py", "date": "2026-12-10", "previous_audit": "verification/evidence/2026-11-27-bloom-catalog.json",
             "identity": "FNV-64 of the decoded RGBA image with RGB bytes 0..4 read as 0 (the first game's identity)",
             "gains": GAINS, "worlds_read": len(worlds), "world_textures": len(textures),
             "entries": len(rows), "first_game": sum(r["origin"].startswith("first game") for r in rows),
             "sequel": sum(r["origin"].startswith("sequel") for r in rows),
             "not_in_imported_worlds": missing,
             "carried_forward": sum("carried_from" in r for r in rows),
             "by_kind": {k: sum(r["kind"] == k for r in rows) for k in KINDS},
             "inc_sha256": hashlib.sha256(text.encode()).hexdigest(), "rows": rows}
    if a.check:
        old = a.output.read_text() if a.output.exists() else ""
        print("catalogue", "matches" if old == text else "DIFFERS", f"({len(rows)} entries)")
        return 0 if old == text else 1
    a.output.write_text(text)
    a.audit.write_text(json.dumps(audit, indent=1) + "\n")
    print(f"{len(rows)} entries ({audit['first_game']} first game, {audit['sequel']} sequel); "
          f"{len(missing)} not in the imported worlds; {audit['by_kind']}")
    if a.preview:
        from PIL import Image, ImageDraw
        a.preview.mkdir(parents=True, exist_ok=True)
        ids = [r["id"] for r in rows]
        cell, per = 110, 50
        for s in range(0, len(ids), per):
            chunk = ids[s:s + per]
            im = Image.new("RGB", (10 * cell, ((len(chunk) + 4) // 5) * (cell + 14)), (255, 0, 255))
            d = ImageDraw.Draw(im)
            for k, i in enumerate(chunk):
                e = entries[i]
                w, h, rgba = textures[i]
                src = Image.frombytes("RGBA", (w, h), rgba)
                mask = Image.new("RGB", (w, h))
                mask.putdata([(255, 255, 255) if v else (0, 0, 0) for v in mask_of(e, w, h, rgba)])
                sc = min(100 / w, 100 / h)
                size = (max(1, int(w * sc)), max(1, int(h * sc)))
                bg = Image.new("RGBA", size, (60, 0, 60, 255))
                bg.alpha_composite(src.resize(size, Image.NEAREST))
                x, y = (k % 5) * 2 * cell, (k // 5) * (cell + 14)
                im.paste(bg.convert("RGB"), (x + 5, y + 2))
                im.paste(mask.resize(size, Image.NEAREST), (x + cell + 5, y + 2))
                d.rectangle([x, y + 104, x + 2 * cell, y + cell + 14], fill=(0, 0, 0))
                d.text((x + 3, y + 106), f"{i} {e['kind']} {e['rule']} {e['threshold']}", fill=(255, 255, 255))
            im.save(a.preview / f"catalogue-{s // per:02}.png")
    return 0


if __name__ == "__main__":
    sys.exit(main())
