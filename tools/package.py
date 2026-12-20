"""Make a fresh mod archive from allowlisted build outputs only."""
from pathlib import Path
import json
import argparse
import hashlib
import os
import subprocess
from zipfile import ZipFile,ZIP_DEFLATED

parser=argparse.ArgumentParser()
parser.add_argument('--private',action='store_true',help='Include locally staged skins and voices for personal use only')
parser.add_argument('--undead',type=Path,help='Local Undead Nights 3.0.0 reference JAR')
parser.add_argument('--actions',type=Path,help='Personal Actions & Stuff 1.13 resource archive')
parser.add_argument('--awareness',type=Path,help='Local Zombie Awareness JAR with original blood texture')
args=parser.parse_args()
private=args.private
if private and not args.undead:
    parser.error('Personal package requires --undead <Undead Nights JAR>')
src=Path('bin/UndeadApocalypse')
manifest=json.loads((src/'manifest.json').read_text())
assert manifest['name']=='UndeadApocalypse' and manifest['platform']=='client'
assert manifest['entry']=='UndeadApocalypse.dll'
menu=Path('build/menu')
out=Path('local' if private else 'dist')/f"UndeadApocalypse-{manifest['version']}-{'personal' if private else 'dev'}-client-windows-x64.zip"
commit = subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip()
number = os.getenv('GITHUB_RUN_NUMBER', commit[:10])
version = f"v{manifest['version']}-dev.{number}"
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
    for pack in (['ua_effects','ua_visuals','ua_audio'] if private else ['ua_effects']):
        z.write('icon.png',f'resource_packs/{pack}/pack_icon.png')
    z.write(menu/'modmenu.json','modmenu.json')
    # The DLL creates defaults on first load. Never replace an existing user's settings.
    z.write(menu/'config.json','default-config.json')
    z.writestr('BUILD.json',json.dumps(dict(version=version,commit=commit,personal=private)))
    z.write('docs/INSTALL.md','INSTALL.md')
    z.write('docs/TESTING.md','TESTING.md')
    z.write('docs/PARITY.md','PARITY.md')
    z.write('docs/JAVA_FIELDS.md','JAVA_FIELDS.md')
    effects='resource_packs/ua_effects/'
    z.write('effects/manifest.json',effects+'manifest.json')
    particle=json.loads(Path('effects/particles/blood.json').read_bytes())
    if private and args.awareness:
        with ZipFile(args.awareness) as jar:
            blood=jar.read('assets/zombieawareness/textures/entities/bloodx64.png')
        z.writestr(effects+'textures/ua/bloodx64.png',blood)
        effect=particle['particle_effect']
        effect['description']['basic_render_parameters']={'material':'particles_blend','texture':'textures/ua/bloodx64'}
        components=effect['components']
        components['minecraft:emitter_rate_instant']['num_particles']=1
        components.pop('minecraft:emitter_shape_disc')
        components['minecraft:particle_appearance_tinting']={'color':[1,1,1,1]}
        components['minecraft:particle_lifetime_expression']={'max_lifetime':1.0}
        components['minecraft:particle_appearance_billboard'].update(
            size=[.95,.95],uv=dict(texture_width=64,texture_height=64,uv=[0,0],uv_size=[64,64]))
    z.writestr(effects+'particles/blood.json',json.dumps(particle))
    if private and args.awareness:
        for step in range(1,10):
            fraction=step/10
            effect['description']['identifier']='ua:blood_'+str(step)
            components['minecraft:particle_appearance_tinting']['color']=[1,1,1,fraction]
            components['minecraft:particle_appearance_billboard']['size']=[.7+.25*fraction]*2
            z.writestr(effects+f'particles/blood_{step}.json',json.dumps(particle))
    if private:
        stage=Path('local/tzp')
        visual=Path('local/visuals')
        from visuals import generate
        generate(stage,visual)
        # Standard Bedrock texture path for packs retaining vanilla zombie geometry.
        assert (visual/'textures/entity/zombie/zombie.png').is_file()
        z.write(visual/'entity/zombie.entity.json','library/bundled.template')
        z.write(visual/'vanilla.template','library/vanilla.template')
        for mob in ('zombie','husk','drowned'):
            name=mob+'.compact.template'
            z.write(visual/name,'library/'+name)
        if args.actions:
            with ZipFile(args.actions) as pack:
                original=json.loads(pack.read('entity/dup.json'))['minecraft:client_entity']['description']
            assert original['identifier']=='minecraft:zombie'
            client=json.loads((visual/'vanilla.template').read_bytes())
            spec=client['minecraft:client_entity']['description']
            for key in ('animations','scripts','sound_effects','particle_effects'):
                spec[key]=original[key]
            spec['geometry']=original['geometry']
            for key in ('materials','textures'):
                spec[key]={**original[key],**spec[key]}
            z.writestr('library/actions.template',json.dumps(client))
        audio=stage/'TissouAudio'
        definitions=json.loads((audio/'sounds/sound_definitions.json').read_bytes())
        with ZipFile(args.undead) as jar:
            scream=jar.read('assets/undeadnights/sounds/horde_scream.ogg')
        assert scream.startswith(b'OggS')
        definitions['sound_definitions']['ua.horde']={'category':'hostile','sounds':[{'name':'sounds/ua/horde_scream'}]}
        z.writestr('library/audio.template',json.dumps(definitions))
        z.writestr('resource_packs/ua_audio/sounds/ua/horde_scream.ogg',scream)
        for folder,pack in [(audio,'ua_audio'),(visual,'ua_visuals')]:
            for file in sorted(folder.rglob('*')):
                name=file.relative_to(folder).as_posix()
                if file.is_file() and file.suffix in ('.ogg','.json','.png') and name!='entity/zombie.entity.json':
                    if name=='sounds/sound_definitions.json':
                        z.writestr('resource_packs/'+pack+'/'+name,json.dumps(definitions))
                    else:
                        z.write(file,'resource_packs/'+pack+'/'+name)
with ZipFile(out) as z:
    assert z.testzip() is None
out.with_suffix('.zip.sha256').write_text(hashlib.sha256(out.read_bytes()).hexdigest()+'  '+out.name+'\n')
if os.getenv('GITHUB_OUTPUT'):
    with open(os.environ['GITHUB_OUTPUT'],'a') as output:
        print(f'version={version}',file=output)
        print(f'archive={out.as_posix()}',file=output)
print(out,len(keys),'settings')
