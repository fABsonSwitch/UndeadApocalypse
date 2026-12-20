"""Make a fresh mod archive from allowlisted build outputs only."""
from pathlib import Path
import json
import argparse
from zipfile import ZipFile,ZIP_DEFLATED

parser=argparse.ArgumentParser()
parser.add_argument('--private',action='store_true',help='Include locally staged skins and voices for personal use only')
private=parser.parse_args().private
src=Path('bin/UndeadApocalypse')
manifest=json.loads((src/'manifest.json').read_text())
assert manifest['name']=='UndeadApocalypse' and manifest['platform']=='client'
assert manifest['entry']=='UndeadApocalypse.dll'
menu=Path('build/menu')
out=Path('local' if private else 'dist')/f"UndeadApocalypse-{manifest['version']}-{'personal' if private else 'dev'}-client-windows-x64.zip"
out.parent.mkdir(exist_ok=True)
keys={v['key'] for section in json.loads((menu/'modmenu.json').read_text())['config']['files'][0]['sections']
      for v in section['options']}
assert keys==set(json.loads((menu/'config.json').read_text()))
with ZipFile(out,'w',compression=ZIP_DEFLATED) as z:
    for path in ('manifest.json',manifest['entry']):
        z.write(src/path,path)
    z.write(menu/'modmenu.json','modmenu.json')
    # The DLL creates defaults on first load. Never replace an existing user's settings.
    z.write(menu/'config.json','default-config.json')
    z.write('docs/TESTING.md','TESTING.md')
    z.write('docs/PARITY.md','PARITY.md')
    z.write('docs/JAVA_FIELDS.md','JAVA_FIELDS.md')
    if private:
        stage=Path('local/tzp')
        visual=Path('local/visuals')
        from visuals import generate
        generate(stage,visual)
        z.write(visual/'entity/zombie.entity.json','library/bundled.template')
        z.write(visual/'vanilla.template','library/vanilla.template')
        audio=stage/'TissouAudio'
        z.write(audio/'sounds/sound_definitions.json','library/audio.template')
        for folder,pack in [(audio,'ua_audio'),(visual,'ua_visuals')]:
            for file in sorted(folder.rglob('*')):
                name=file.relative_to(folder).as_posix()
                if file.is_file() and file.suffix in ('.ogg','.json','.png') and name!='entity/zombie.entity.json':
                    z.write(file,'resource_packs/'+pack+'/'+name)
with ZipFile(out) as z:
    assert z.testzip() is None
print(out,len(keys),'settings')
