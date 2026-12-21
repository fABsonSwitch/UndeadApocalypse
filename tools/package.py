"""Make a fresh mod archive from allowlisted build outputs only."""
from pathlib import Path
import json
import argparse
import hashlib
import os
import subprocess
from zipfile import ZipFile,ZIP_DEFLATED
from tissou import FAMILIES,PACK,ROOT,entity_path,pixels,png,dump
from PIL import Image
import shutil

parser=argparse.ArgumentParser()
parser.add_argument('--private',action='store_true',help='Include locally staged skins and voices for personal use only')
parser.add_argument('--undead',type=Path,help='Local Undead Nights 3.0.0 reference JAR')
parser.add_argument('--actions',type=Path,help='Personal Actions & Stuff 1.13 resource archive')
parser.add_argument('--awareness',type=Path,help='Local Zombie Awareness JAR with original blood texture')
args=parser.parse_args()
private=args.private
if private and not (args.undead and args.awareness):
    parser.error('Personal package requires --undead and --awareness JARs')
src=Path('bin/UndeadApocalypse')
manifest=json.loads((src/'manifest.json').read_text())
assert manifest['name']=='UndeadApocalypse' and manifest['platform']=='client'
assert manifest['entry']=='UndeadApocalypse.dll'
menu=Path('build/menu')
out=Path('local' if private else 'dist')/f"UndeadApocalypse-{manifest['version']}-{'personal' if private else 'dev'}-client-windows-x64.zip"
commit = subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip()
version = 'v'+manifest['version']
assert version.startswith('v0.1.0-dev.')
if 'GITHUB_RUN_NUMBER' in os.environ:
    assert version == 'v0.1.0-dev.' + os.environ['GITHUB_RUN_NUMBER']
if private and version != 'v0.1.0-dev.local':
    public=json.loads((src/'BUILD.json').read_bytes()) if (src/'BUILD.json').exists() else None
    if public:
        assert public['commit']==commit and public['version']==version
suffix = '-personal' if private else ''
out = out.with_name(f'UndeadApocalypse-{version}{suffix}-windows-x64.zip')
out.parent.mkdir(exist_ok=True)
keys={v['key'] for section in json.loads((menu/'modmenu.json').read_text())['config']['files'][0]['sections']
      for v in section['options']}
assert keys==set(json.loads((menu/'config.json').read_text()))
with ZipFile(out,'w',compression=ZIP_DEFLATED) as z:
    for path in ('manifest.json',manifest['entry']):
        z.write(src/path,path)
    z.write('icon.png','icon.png')
    for pack in ['ua_effects','ua_audio']:
        z.write('icon.png',f'resource_packs/{pack}/pack_icon.png')
    z.write(menu/'modmenu.json','modmenu.json')
    # The DLL creates defaults on first load. Never replace an existing user's settings.
    z.write(menu/'config.json','default-config.json')
    z.writestr('BUILD.json',json.dumps(dict(version=version,commit=commit,personal=private)))
    z.write('docs/INSTALL.md','INSTALL.md')
    z.write('docs/TESTING.md','TESTING.md')
    z.write('docs/PARITY.md','PARITY.md')
    z.write('docs/REGRESSION.md','REGRESSION.md')
    z.write('docs/JAVA_FIELDS.md','JAVA_FIELDS.md')
    effects='resource_packs/ua_effects/'
    z.write('effects/manifest.json',effects+'manifest.json')
    particle=json.loads(Path('effects/particles/blood.json').read_bytes())
    if private and args.awareness:
        with ZipFile(args.awareness) as jar:
            blood=jar.read('assets/zombieawareness/textures/entities/bloodx64.png')
    else:
        from blood import public_mark
        blood=public_mark()
    z.writestr(effects+'textures/ua/bloodx64.png',blood)
    z.writestr(effects+'particles/blood.json',json.dumps(particle))
    # Narrow surfaces use a separate footprint, never a temporal animation.
    effect=particle['particle_effect']
    effect['description']['identifier']='ua:blood_small'
    effect['components']['minecraft:particle_appearance_billboard']['size']=[.48,.48]
    z.writestr(effects+'particles/blood_small.json',json.dumps(particle))
    for doc in ('TISSOU.md','TISSOU-CREDITS.txt'):
        z.write('docs/'+doc,doc)
    for doc in ('audit.zip','registry.json','summary.json'):
        z.write(ROOT/doc,'library/'+doc)
    visual='resource_packs/ua_visuals/'
    audio='resource_packs/ua_audio/'
    with ZipFile(PACK) as pack:
        for path in pack.namelist():
            if path in ('sounds/sound_definitions.json','CREDITS.txt'):
                continue
            data=pack.read(path)
            if path=='manifest.json':
                header=json.loads(data)
                header['header'].update(name='UndeadApocalypse Tissou (bundled)',uuid='8c72a1a5-2f5c-4107-8e08-9d862443a351')
                header['modules'][0]['uuid']='2cdc95da-ee42-4146-9d04-506b2d86b57a'
                data=dump(header)
            z.writestr((audio if path.startswith('sounds/') else visual)+path,data)
        header['header'].update(name='UndeadApocalypse Voices',uuid='0bd820eb-b1fd-4399-b5ac-efabbe79a9c3')
        header['modules'][0]['uuid']='d66f294e-1c33-4bdb-9300-ab0079330864'
        z.writestr(audio+'manifest.json',dump(header))
        for family in FAMILIES:
            data=pack.read(entity_path(family))
            z.writestr('library/'+family+'.template',data)
            if family=='zombie_villager':
                continue
            texture=json.loads(data)['minecraft:client_entity']['description']['textures']['default']
            im=pixels(pack.read(texture+'.png'))
            if family=='drowned':
                # Static vanilla drowned swaps arms/legs and mirrors left limbs.
                src=im
                im=Image.new('RGBA',src.size)
                im.paste(src.crop((0,0,64,16)))
                im.paste(src.crop((16,16,40,48)),(16,16))
                for x,y,u,v,mirror in [(40,16,0,16,False),(32,48,40,16,True),(0,16,16,48,False),
                    (16,48,32,48,True),(40,32,48,48,False),(48,48,40,32,True),(0,32,0,48,False),(0,48,0,32,True)]:
                    tile=src.crop((x,y,x+16,y+16))
                    if mirror:
                        for a,b,c in [(0,8,4),(4,4,4),(8,0,4),(12,12,4)]:
                            im.paste(tile.crop((a,4,a+c,16)).transpose(Image.Transpose.FLIP_LEFT_RIGHT),(u+b,v+4))
                        for a in [4,8]:
                            im.paste(tile.crop((a,0,a+4,4)).transpose(Image.Transpose.FLIP_LEFT_RIGHT),(u+a,v))
                    else:
                        im.paste(tile,(u,v))
            else:
                im=im.crop((0,0,im.width,im.height//2))
            z.writestr(visual+'textures/entity/zombie/'+family+'.png',png(im))
        definitions=json.loads(pack.read('sounds/sound_definitions.json'))
        if private:
            if args.actions:
                from bridge import bridge
                with ZipFile(args.actions) as personal:
                    bridge(personal,pack,z)
            with ZipFile(args.undead) as jar:
                scream=jar.read('assets/undeadnights/sounds/horde_scream.ogg')
            assert scream.startswith(b'OggS')
            event={'category':'hostile','sounds':[{'name':'sounds/ua/horde_scream'}]}
            z.writestr(effects+'sounds/sound_definitions.json',dump(dict(format_version='1.14.0',sound_definitions={'ua.horde':event})))
            z.writestr(effects+'sounds/ua/horde_scream.ogg',scream)
        z.writestr('library/audio.template',dump(definitions))
        z.writestr(audio+'sounds/sound_definitions.json',dump(definitions))
    z.writestr('library/files.json',dump({f.filename:f.file_size for f in z.infolist()
        if f.filename.startswith(('library/',visual+'textures/ua_tzp/',visual+'models/',visual+'render_controllers/',audio+'sounds/ua/'))}))
if not private:
    standalone=out.parent/f'UndeadApocalypse-Tissou-{version}.mcpack'
    shutil.copyfile(PACK,standalone)
    standalone.with_suffix('.mcpack.sha256').write_text(hashlib.sha256(standalone.read_bytes()).hexdigest()+'  '+standalone.name+'\n')
with ZipFile(out) as z:
    assert z.testzip() is None
out.with_suffix('.zip.sha256').write_text(hashlib.sha256(out.read_bytes()).hexdigest()+'  '+out.name+'\n')
if os.getenv('GITHUB_OUTPUT'):
    with open(os.environ['GITHUB_OUTPUT'],'a') as output:
        print(f'version={version}',file=output)
        print(f'archive={out.as_posix()}',file=output)
print(out,len(keys),'settings')
