"""Build ModMenuBE's JSON adapter from the same constraints used by C++."""
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
groups = {}
defaults = {}
for line in (root/'src/Settings.def').read_text().splitlines():
    m = re.fullmatch(r'(FLAG|NUMBER)\((.+)\)', line)
    if not m:
        continue
    section, key, default, *limits = m[2].split(', ')
    defaults[key] = json.loads(default)
    label = re.sub('([A-Z])', r' \1', key).capitalize().replace('Tacz', 'TACZ')
    opt = dict(key=key, label=label)
    if limits:
        opt.update(min=int(limits[0]), max=int(limits[1]), step=1)
    if section in ('Appearance','Audio') and key!='publishSkinId':
        opt['description']='Requires a game restart and locally imported Tissou assets.'
    if key=='animationMode':
        opt=dict(key=key,label='Zombie animations (restart game)',choices=[
            dict(value=i,label=v) for i,v in enumerate(['Automatic (active pack)','Undead Apocalypse','Vanilla'])],
            description='Automatic leaves the client entity untouched. Other modes require local textures.')
    if key in ('breakDoors','breakGlass'):
        opt['description']='Permanently destroys eligible blocks during hordes. No land-claim integration.'
    if key=='publishSkinId':
        opt['description']='Host publishes a stable skin number if the zombie supports it. Required by private visual modes.'
    if key=='daylightBurning':
        opt['description']='When off, managed zombies can be extinguished outdoors even after other sources of ignition.'
    groups.setdefault(section, []).append(opt)
adapter = {'config': {'files': [dict(path='config/config.json', title='Host settings',
    sections=[dict(title=k, options=v) for k,v in groups.items()])]}}
out = root/'build/menu'
out.mkdir(parents=True,exist_ok=True)
for path, data in [('modmenu.json',adapter), ('config.json',defaults)]:
    (out/path).write_text(json.dumps(data, indent=2)+'\n')
