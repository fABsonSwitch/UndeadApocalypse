"""Make a fresh mod archive from allowlisted build outputs only."""
from pathlib import Path
import json
import hashlib
import os
import re
import subprocess
from zipfile import ZipFile,ZIP_DEFLATED
from tissou import FAMILIES,PACK,ROOT,entity_path,pixels,png,dump
from PIL import Image
from pathlib import PurePosixPath
import bake_motion

src=Path('bin/fABsUndeadApocalypse')
manifest=json.loads((src/'manifest.json').read_text())
assert manifest['name']=='fABsUndeadApocalypse' and manifest['platform'] in ('client','server')
assert manifest['entry']=='fABsUndeadApocalypse.dll'
menu=Path('build/menu')
target=manifest['platform'].capitalize()
out=Path('dist')/f'fABs-Undead-Apocalypse-{target}-x64-Windows.zip'
commit = subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip()
version = 'v'+manifest['version']
assert re.fullmatch(r'v[0-9]+\.[0-9]+\.[0-9]+(?:-dev\.[0-9]+)?', version)
if 'UA_VERSION' in os.environ:
    assert version == 'v' + os.environ['UA_VERSION']
out.parent.mkdir(exist_ok=True)
keys={v['key'] for section in json.loads((menu/'modmenu.json').read_text())['config']['files'][0]['sections']
      for v in section['options']}
assert keys==set(json.loads((menu/'config.json').read_text()))
with ZipFile(out,'w',compression=ZIP_DEFLATED) as z:
    root = manifest['name'] + '/'
    def add_file(source, name):
        z.write(source, root + name)
    def add_data(name, data):
        z.writestr(root + name, data)
    for path in ('manifest.json',manifest['entry']):
        add_file(src/path,path)
    add_file('icon.png','icon.png')
    add_file('src/vendor/modmenu/LICENSE','licenses/ModMenuBE.txt')
    for pack in ['ua_effects','ua_audio']:
        add_file('icon.png',f'resource_packs/{pack}/pack_icon.png')
    add_file(menu/'modmenu.json','modmenu.json')
    # The DLL creates defaults on first load. Never replace an existing user's settings.
    add_file(menu/'config.json','default-config.json')
    add_data('BUILD.json',json.dumps(dict(version=version,commit=commit,platform=manifest['platform'])))
    add_file('docs/INSTALL.md','INSTALL.md')
    add_file('docs/COMPATIBILITY.md','COMPATIBILITY.md')
    add_file('include/UndeadApocalypseApi.h','include/UndeadApocalypseApi.h')
    add_file('docs/TESTING.md','TESTING.md')
    add_file('docs/PARITY.md','PARITY.md')
    add_file('docs/REGRESSION.md','REGRESSION.md')
    add_file('docs/JAVA_FIELDS.md','JAVA_FIELDS.md')
    effects='resource_packs/ua_effects/'
    add_file('effects/manifest.json',effects+'manifest.json')
    particle=json.loads(Path('effects/particles/blood.json').read_bytes())
    with ZipFile(ROOT/'integration.zip') as common:
        for path in common.namelist():
            assert path.startswith(('library/','resource_packs/')) and '..' not in PurePosixPath(path).parts
            add_data(path,common.read(path))
    if target=='Server':
        add_file('tools/server_resources.ps1','server_resources.ps1')
    add_data(effects+'particles/blood.json',json.dumps(particle))
    # Narrow surfaces use a separate footprint, never a temporal animation.
    effect=particle['particle_effect']
    effect['description']['identifier']='ua:blood_small'
    effect['components']['minecraft:particle_appearance_billboard']['size']=[.48,.48]
    add_data(effects+'particles/blood_small.json',json.dumps(particle))
    for doc in ('TISSOU.md','TISSOU-CREDITS.txt'):
        add_file('docs/'+doc,doc)
    for doc in ('audit.zip','registry.json','summary.json'):
        add_file(ROOT/doc,'library/'+doc)
    visual='resource_packs/ua_visuals/'
    audio='resource_packs/ua_audio/'
    with ZipFile(PACK) as pack:
        motion_data=json.loads(bake_motion.SOURCE.read_bytes())
        baked=bake_motion.bake(pack,motion_data)
        bake_motion.validate(pack,motion_data,baked)
        for path,data in baked.items():
            add_data(visual+path,data)
        for key,path in bake_motion.STOCK.items():
            add_data('library/'+key+'.bma.template',baked[path])
        add_data('library/legacy.template',pack.read(bake_motion.LEGACY))
        for path in pack.namelist():
            if path in baked:
                continue
            if path in ('sounds/sound_definitions.json','CREDITS.txt'):
                continue
            data=pack.read(path)
            if path=='manifest.json':
                header=json.loads(data)
                header['header']['version']=header['modules'][0]['version']=[2,7,5]
                header['header'].update(name='UndeadApocalypse Tissou (bundled)',uuid='8c72a1a5-2f5c-4107-8e08-9d862443a351')
                header['modules'][0]['uuid']='2cdc95da-ee42-4146-9d04-506b2d86b57a'
                data=dump(header)
            add_data((audio if path.startswith('sounds/') else visual)+path,data)
        header['header'].update(name='UndeadApocalypse Voices',uuid='0bd820eb-b1fd-4399-b5ac-efabbe79a9c3')
        header['modules'][0]['uuid']='d66f294e-1c33-4bdb-9300-ab0079330864'
        add_data(audio+'manifest.json',dump(header))
        for family in FAMILIES:
            data=pack.read(entity_path(family))
            add_data('library/'+family+'.template',data)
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
            add_data(visual+'textures/entity/zombie/'+family+'.png',png(im))
        definitions=json.loads(pack.read('sounds/sound_definitions.json'))
        event={'category':'hostile','sounds':[{'name':'sounds/ua/horde_scream'}]}
        add_data(effects+'sounds/sound_definitions.json',dump(dict(format_version='1.14.0',sound_definitions={'ua.horde':event})))
        add_data('library/audio.template',dump(definitions))
        add_data(audio+'sounds/sound_definitions.json',dump(definitions))
        # Keep vanilla voice events and pitch. Only zombie villagers need their
        # own footstep event instead of sharing the ordinary zombie's five clips.
        villager=dict(volume=1.0,pitch=[.8,1.2],events=dict(
            ambient='mob.zombie_villager.say',hurt='mob.zombie_villager.hurt',
            death='mob.zombie_villager.death',
            step=dict(pitch=1.0,volume=.45,sound='ua.tzp.mob.zombie_villager.step')))
        add_data(audio+'sounds.json',dump(dict(entity_sounds=dict(entities={
            key:villager for key in ('zombie_villager','zombie_villager_v2')}))))
    add_data('library/files.json',dump({f.filename.removeprefix(root):f.file_size for f in z.infolist()
        if f.filename.removeprefix(root).startswith(('library/',visual+'textures/ua_tzp/',visual+'models/',visual+'animations/',visual+'animation_controllers/',visual+'render_controllers/',audio+'sounds/ua/'))}))
with ZipFile(out) as z:
    assert z.testzip() is None
out.with_suffix('.zip.sha256').write_text(hashlib.sha256(out.read_bytes()).hexdigest()+'  '+out.name+'\n')
if os.getenv('GITHUB_OUTPUT'):
    with open(os.environ['GITHUB_OUTPUT'],'a') as output:
        print(f'version={version}',file=output)
        print(f'archive={out.as_posix()}',file=output)
print(out,len(keys),'settings')
