"""Stage Tissou's supplied pack for personal use. No network or image resampling."""
import argparse
import hashlib
from collections import Counter
from io import BytesIO
import json
from pathlib import Path, PurePosixPath
import re
from zipfile import ZipFile
from PIL import Image

def save(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj,indent=2,ensure_ascii=False)+'\n',encoding='utf8')

def pixels(data):
    with Image.open(BytesIO(data)) as im:
        if im.size not in [(64,64),(128,128)]:
            raise ValueError(f'Unexpected skin size {im.size}')
        return im.convert('RGBA')

def arm(im, x, y):
    s = im.width//64
    def count(x1,y1,x2,y2):
        alpha = im.crop((x1*s,y1*s,x2*s,y2*s)).getchannel('A')
        return alpha.width * alpha.height - alpha.histogram()[0]
    # Four side faces and two end caps only. Ignore transparent UV padding.
    return count(x,y+4,x+16,y+16)+count(x+4,y,x+12,y+4)

def analyze(z, out):
    rows=[]; used=set(); names=set(z.namelist())
    sources=sorted(n for n in names if '/entity/zombie/' in n and n.endswith('.png'))
    for f in sources:
        name=PurePosixPath(f).stem
        if not re.fullmatch(r'(?:zombie|husk|drowned)\d*',name):
            continue
        raw=z.read(f)
        im=pixels(raw)
        stem=f[:-4]
        mask=next((stem+s for s in ('_e.png','-e.png','_e_e.png') if stem+s in names),None)
        eyes=[]
        if mask:
            glow=pixels(z.read(mask))
            if glow.size!=im.size:
                raise ValueError(f'Mismatched mask {mask}')
            eyes=[[x,y,*glow.getpixel((x,y))] for y in range(im.height)
                  for x in range(im.width) if glow.getpixel((x,y))[3]]
            used.add(mask)
        key=hashlib.sha256(f.encode()+b'\0'+raw).hexdigest()[:24]
        folder=out/'skins'/key
        folder.mkdir(parents=True,exist_ok=True)
        (folder/'base.png').write_bytes(raw)
        if mask:
            (folder/'emissive.png').write_bytes(z.read(mask))
        used.add(f)
        rows.append(dict(id=key,source=f,size=im.width,mask=mask,emissiveRGBA=eyes,
                         rightArmPixels=arm(im,40,16),leftArmPixels=arm(im,32,48),
                         rightSleevePixels=arm(im,40,32),leftSleevePixels=arm(im,48,48)))
    if len(set(r['id'] for r in rows))!=len(rows):
        raise ValueError('Duplicate asset key')
    save(out/'catalog.json',rows)
    return dict(skins=len(rows),masks=sum(bool(r['mask']) for r in rows),
                sizes=dict(Counter(r['size'] for r in rows)),
                noLeftUV=sum(r['leftArmPixels']==0 for r in rows),
                noRightUV=sum(r['rightArmPixels']==0 for r in rows),
                unpaired=sorted(set(sources)-used))

def audio(z, out, volume):
    events=json.loads(z.read('assets/minecraft/sounds.json'))
    defs={}; missing=[]; audio_paths={}
    root=out/'TissouAudio'
    for f in z.namelist():
        if not f.startswith('assets/minecraft/sounds/') or not f.endswith('.ogg'):
            continue
        data=z.read(f)
        if data[:4]!=b'OggS':
            raise ValueError(f)
        # Content-addressed names avoid path traversal and case collisions.
        path='sounds/ua/'+hashlib.sha256(data).hexdigest()[:24]
        audio_paths[f[len('assets/minecraft/sounds/'):-4]]=path
        dest=root/(path+'.ogg')
        dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_bytes(data)
    for java,be in [('ambient','say'),('death','death'),('hurt','hurt')]:
        sounds=[]
        for record in events['entity.zombie.'+java]['sounds']:
            original=record if isinstance(record,str) else record['name']
            if original not in audio_paths:
                missing.append(original)
                continue
            sounds.append(dict(name=audio_paths[original],volume=volume))
        if not sounds:
            raise ValueError('No sounds for '+java)
        defs['mob.zombie.'+be]=dict(category='hostile',sounds=sounds)
    save(root/'sounds/sound_definitions.json',dict(format_version='1.14.0',sound_definitions=defs))
    save(root/'manifest.json',dict(format_version=2,header=dict(name='Undead Apocalypse Personal Audio',
        description='Local Tissou zombie vocalizations',uuid='0bd820eb-b1fd-4399-b5ac-efabbe79a9c3',
        version=[0,1,0],min_engine_version=[1,26,60]),modules=[
        dict(type='resources',uuid='d66f294e-1c33-4bdb-9300-ab0079330864',version=[0,1,0])]))
    save(out/'sounds.json',audio_paths)
    return dict(files=len(audio_paths),references={k:len(v['sounds']) for k,v in defs.items()},missing=missing)

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('archive',type=Path)
    parser.add_argument('--out',type=Path,default=Path('local/tzp'))
    parser.add_argument('--volume',type=float,default=1.0)
    args=parser.parse_args()
    if not 0<=args.volume<=1:
        parser.error('Volume must be between 0 and 1')
    with ZipFile(args.archive) as z:
        summary=dict(textures=analyze(z,args.out),audio=audio(z,args.out,args.volume))
    save(args.out/'report.json',summary)
    print(json.dumps(summary,indent=2))
