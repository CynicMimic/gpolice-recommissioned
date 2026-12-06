#!/usr/bin/env python3
"""Package approved SVG artwork; source archives and review masters are read-only."""
import argparse, hashlib, json, os, struct, subprocess, tempfile, sys
import xml.etree.ElementTree as ET
from copy import deepcopy
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
def fnv(data):
    h = 0xcbf29ce484222325
    for c in data: h = ((h ^ c) * 0x100000001b3) & 0xffffffffffffffff
    return h

def font_jobs(review, a, source, tmp, jobs):
    """Render each reviewed path alone: never crop glow from a shared atlas."""
    ns = {'s':'http://www.w3.org/2000/svg'}
    ET.register_namespace('', ns['s'])
    tree = ET.fromstring((review/'phosphor'/f'{a["key"]}.svg').read_text())
    defs = tree.find('s:defs', ns)
    shapes = list(tree.find('s:g', ns))
    code = json.loads((review/'source-code-findings.json').read_text())['fonts']
    size = 'small' if a['width']==64 else 'large'
    cells = code['hud_glyph_rectangles'] + code['segment_rectangles']
    original = Image.open(review/'originals'/source['file']).convert('RGBA')
    # Every non-empty original cell contributed exactly one reviewed element.
    assert len(shapes)==sum(bool(original.crop((x,y,x+w,y+h)).getbbox())
                            for x,y,w,h in (c[size] for c in cells))
    tilew=max(c[size][2] for c in cells)+8
    tileh=max(c[size][3] for c in cells)+8
    a['packed_size']=(8*tilew*8, ((len(cells)+7)//8)*tileh*8)
    result=[]; shape_index=0
    for i,c in enumerate(cells):
        x,y,w,h=c[size]
        shape=''
        if original.crop((x,y,x+w,y+h)).getbbox():
            shape=ET.tostring(shapes[shape_index],encoding='unicode');shape_index+=1
        # userSpaceOnUse avoids SVG object-bounds clipping on narrow glyphs.
        cell_defs=deepcopy(defs)
        is_digit=i>=len(code['hud_glyph_rectangles']) and c['char'] in '0123456789'
        if is_digit and shape:
            # Strengthen only segmented digits. Work on copied vector paths;
            # retain the original visible envelope and cell advance.
            element=ET.fromstring(shape)
            element.set('stroke','#fcfcfc');element.set('stroke-width','4')
            element.set('stroke-linejoin','miter');element.set('stroke-miterlimit','2')
            bx0,by0,bx1,by1=original.crop((x,y,x+w,y+h)).getbbox()
            clip=ET.SubElement(cell_defs,'{'+ns['s']+'}clipPath',{'id':'digit-envelope','clipPathUnits':'userSpaceOnUse'})
            ET.SubElement(clip,'{'+ns['s']+'}rect',{'x':str(x+bx0),'y':str(y+by0),'width':str(bx1-bx0),'height':str(by1-by0)})
            shape='<g clip-path="url(#digit-envelope)">'+ET.tostring(element,encoding='unicode')+'</g>'
            for blur in cell_defs.findall('.//s:feGaussianBlur',ns):
                blur.set('stdDeviation','0.30' if blur.get('result')=='broad' else '0.10')
            for transfer in cell_defs.findall('.//s:feComponentTransfer',ns):
                alpha=transfer.find('s:feFuncA',ns)
                if alpha is not None:alpha.set('slope','0.18' if transfer.get('result')=='halo' else '0.24')
        filt=cell_defs.find('s:filter',ns)
        filt.attrib.update(filterUnits='userSpaceOnUse',x=str(x-4),y=str(y-4),width=str(w+8),height=str(h+8))
        prefix=f'<svg xmlns="{ns["s"]}" width="{(w+8)*8}" height="{(h+8)*8}" viewBox="{x-4} {y-4} {w+8} {h+8}">'
        path=tmp/f'{a["key"]}-{i}.svg'
        path.write_text(prefix+ET.tostring(cell_defs,encoding='unicode')+'<g filter="url(#phosphor)">'+shape+'</g></svg>')
        core=path.with_name(path.stem+'-core.svg');core.write_text(prefix+ET.tostring(cell_defs,encoding='unicode')+shape+'</svg>')
        for f in (path,core):jobs.append({'input':str(f),'output':str(f.with_suffix('.png'))})
        result.append(dict(source=[x,y,w,h],tile=[(i%8)*tilew*8,(i//8)*tileh*8,(w+8)*8,(h+8)*8],
                           image=str(path.with_suffix('.png')),core=str(core.with_suffix('.png'))))
    return result

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--review', type=Path, default=ROOT/'outputs/hud-phosphor-review-v1')
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--node', required=True)
    ap.add_argument('--sharp', required=True)
    args = ap.parse_args()
    review = args.review.resolve()
    source = {r['id']:r for r in json.loads((review/'source-manifest.json').read_text())['textures']}
    sys.path.insert(0,str(review/'tools'))
    from resources import Resources
    resources=Resources(ROOT/'local/oem-disc')
    excluded = set(json.loads((review/'scope.json').read_text())['excluded_texture_ids'])
    entries = [a for a in json.loads((review/'reconstruction-manifest.json').read_text())['assets'] if a['kind'] in ('texture','font')]
    packed = bytearray(b'GPHUD004' + struct.pack('<I', len(entries)))
    report = []
    with tempfile.TemporaryDirectory(prefix='gp-hud-build-') as tmp:
        jobs = []; artwork = {}
        for a in entries:
            rid, = a['source_ids']; assert rid not in excluded and 7064 <= rid <= 7122
            w,h = a['width'],a['height']; scale = 8; pad = a['padding_source_units']
            if a['kind']=='font':
                artwork[rid]=font_jobs(review,a,source[rid],Path(tmp),jobs)
                continue
            # Render reviewed vectors directly at eight times source resolution.
            # Full canvas and halo are retained; runtime compensates the padding.
            import re
            svg = (review/'phosphor'/f'{a["key"]}.svg').read_text()
            svg = re.sub(r'width="\d+" height="\d+"', f'width="{(w+2*pad)*scale}" height="{(h+2*pad)*scale}"', svg, count=1)
            p = Path(tmp)/f'{rid}.svg'; p.write_text(svg)
            jobs.append({'input':str(p),'output':str(p.with_suffix('.png'))})
            core_svg=(review/'core'/f'{a["key"]}.svg').read_text()
            core_svg=re.sub(r'width="\d+" height="\d+"', f'width="{(w+2*pad)*scale}" height="{(h+2*pad)*scale}"', core_svg,count=1)
            core_path=p.with_name(p.stem+'-core.svg');core_path.write_text(core_svg)
            jobs.append({'input':str(core_path),'output':str(core_path.with_suffix('.png'))})
            artwork[rid]=(str(p.with_suffix('.png')),str(core_path.with_suffix('.png')))
        jobfile = Path(tmp)/'jobs.json'; jobfile.write_text(json.dumps(jobs))
        js = 'const fs=require("fs"),sharp=require(process.argv[1]);(async()=>{for(const j of JSON.parse(fs.readFileSync(process.argv[2])))await sharp(j.input).png().toFile(j.output);})();'
        subprocess.run([args.node,'-e',js,args.sharp,str(jobfile)],check=True)
        for a in entries:
            rid, = a['source_ids']; s = source[rid]
            original = Image.open(review/'originals'/s['file']).convert('RGBA').tobytes()
            glyphs=[]
            if a['kind']=='font':
                im=Image.new('RGBA',a['packed_size']);core_im=Image.new('RGBA',a['packed_size'])
                for cell in artwork[rid]:
                    tile=Image.open(cell['image']).convert('RGBA'); x,y,tw,th=cell['tile'];im.paste(tile,(x,y))
                    core_tile=Image.open(cell['core']).convert('RGBA');core_im.paste(core_tile,(x,y))
                    bbox=core_tile.getchannel('A').point(lambda v:255 if v>=128 else 0).getbbox()
                    ink=[v/8-4 for v in bbox] if bbox else [0,0,0,0]
                    glyphs.append(cell['source']+cell['tile']+ink)
            else:
                im = Image.open(artwork[rid][0]).convert('RGBA')
                core_im = Image.open(artwork[rid][1]).convert('RGBA')
            assert im.size==core_im.size
            pixels = im.tobytes()
            # Exact owner handle + decoded image identity excludes reused art elsewhere.
            bitmap,_=resources.get(s['bitmap_id'])
            assert hashlib.sha256(bitmap).hexdigest()==s['bitmap_sha256']
            handle = 0x514af0 + (rid & 255)*4
            packed.extend(struct.pack('<Q10I',fnv(bitmap[12:]),handle,a['width'],a['height'],s['flags'],*im.size,4,int(a['kind']=='font'),len(pixels),len(glyphs)))
            for g in glyphs: packed.extend(struct.pack('<8I4f',*g))
            packed.extend(pixels);packed.extend(core_im.tobytes())
            report.append(dict(id=rid,key=a['key'],handle=hex(handle),source_size=[a['width'],a['height']],size=im.size,padding=4,atlas=a['kind']=='font',isolated_glyphs=len(glyphs),source_bitmap_sha256=s['bitmap_sha256'],source_rgba_sha256=hashlib.sha256(original).hexdigest(),review_svg_sha256=hashlib.sha256((review/'phosphor'/f'{a["key"]}.svg').read_bytes()).hexdigest()))
    args.output.parent.mkdir(parents=True,exist_ok=True)
    temp=args.output.with_suffix('.tmp');temp.write_bytes(packed);os.replace(temp,args.output)
    args.output.with_suffix('.json').write_text(json.dumps({'signature':'GPHUD004','sha256':hashlib.sha256(packed).hexdigest(),'bytes':len(packed),'planes':['phosphor','core'],'entries':report,'segmented_digit_style':{'stroke_width_design_units':4,'join':'miter','miter_limit':2,'clip':'original ink envelope','broad_sigma':0.30,'broad_opacity':0.18,'near_sigma':0.10,'near_opacity':0.24}},indent=2)+'\n')
    print(f'Packed {len(entries)} approved HUD textures, {len(packed)/1048576:.1f} MiB')
if __name__=='__main__': main()
