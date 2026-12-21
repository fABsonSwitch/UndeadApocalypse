"""Reproducible TZP 2.7 audit and Bedrock compiler. No source archive extraction."""
from collections import Counter, defaultdict
from hashlib import sha256
from io import BytesIO
from pathlib import Path, PurePosixPath
import argparse
import json
import re
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
from PIL import Image

FAMILIES = ('zombie', 'husk', 'drowned', 'zombie_villager')
VILLAGER = 'assets/minecraft/textures/entity/zombie_villager/'
AUDIO = 'assets/minecraft/sounds/'
PROFESSIONS = ('unskilled farmer fisherman shepherd fletcher librarian cartographer cleric '
               'armorer weaponsmith toolsmith butcher leatherworker mason nitwit').split()
TYPES = 'plains desert jungle savanna snow swamp taiga'.split()
LEVELS = 'stone iron gold emerald diamond'.split()
TITLE = "UndeadApocalypse \u2014 Tissou Visual Parity"
ROOT = Path('assets')
PACK = ROOT / 'tissou-data.zip'
CHUNK = 64


def dump(data):
    return json.dumps(data, separators=(',', ':'), sort_keys=True).encode()


def digest(data):
    return sha256(data).hexdigest()


def pixels(data):
    with Image.open(BytesIO(data)) as im:
        return im.convert('RGBA')


def png(im):
    out = BytesIO()
    im.save(out, format='PNG')
    return out.getvalue()


def alpha(im):
    h = im.getchannel('A').histogram()
    return dict(clear=h[0], translucent=sum(h[1:255]), opaque=h[255])


def box(im, x, y, w=4, h=12, d=4):
    # Box UV includes two caps and a strip of four faces. Skip padding.
    s = im.width // 64
    def rect(x, y, w, h):
        return im.crop((x*s, y*s, (x+w)*s, (y+h)*s))
    return (rect(x+d, y, 2*w, d), rect(x, y+d, 2*(w+d), h))


def limb(im, x, y):
    return sum(a.width*a.height-alpha(a)['clear'] for a in box(im, x, y))


def appearance(base, mask, family):
    independent = family == 'drowned'
    uv = [(0, 0, 8, 8, 8), (32, 0, 8, 8, 8), (16, 16, 8, 12), (16, 32, 8, 12),
          (40, 16), (40, 32), (0, 16), (0, 32)]
    if independent:
        uv += [(32, 48), (16, 48), (48, 48), (0, 48)]
    key = sha256()
    for im in (base, mask):
        for region in uv:
            for face in box(im, *region):
                face.paste((0, 0, 0, 0), mask=face.getchannel('A').point(lambda a: 255 if not a else 0))
                key.update(face.tobytes())
    right = limb(base, 40, 16)
    left = limb(base, 32, 48) if independent else right
    missing = [side for side, count in [('left', left), ('right', right)] if not count]
    s = base.width // 64
    bounds = mask.getbbox()
    points = [] if not bounds else [
        (x, y, mask.getpixel((x, y))) for y in range(bounds[1], bounds[3])
        for x in range(bounds[0], bounds[2]) if mask.getpixel((x, y))[3]]
    front = [(x, y, color) for x, y, color in points if 8*s <= x < 16*s and 8*s <= y < 16*s]
    flags = ['emissive'] if points else ['none']
    if any(y >= 16*s for x, y, color in points):
        flags.append('body')
    if len({x < 12*s for x, y, c in front}) == 1 and len(front) <= 3*s*s:
        flags.append('single')
    if any(min(r, g) >= 160 and b < min(r, g)*.6 for x, y, (r, g, b, a) in front):
        flags.append('yellow')
    if 'single' not in flags and any(min(r, g, b) > 230 for x, y, (r, g, b, a) in front):
        flags.append('white')
    if missing:
        flags.append('armless' if len(missing) == 2 else missing[0])
    return dict(appearance=key.hexdigest(), missingArms=missing, rightPixels=right, leftPixels=left,
                independent=independent, flags=flags, litPixels=len(points), litBounds=bounds,
                litColors=sorted({bytes(c).hex() for x, y, c in points}))


def audit(z):
    names = z.namelist()
    if len(set(names)) != len(names) or z.testzip():
        raise ValueError('Damaged or ambiguous input')
    entries, groups, sounds = {}, defaultdict(list), {}
    for name in sorted(names):
        data = z.read(name)
        row = entries[name] = dict(sha256=digest(data), entity=None, variant=None, base=None,
            mask=None, overlays=[], conditions=None, weight=None, soundReferences=[], dimensions=None,
            alpha=None, missingArms=None, validation='crc', conversion='unsupported')
        if name.endswith('/'):
            row['conversion'] = 'directory'
        elif name.endswith('.png'):
            im = pixels(data)
            row.update(dimensions=im.size, alpha=alpha(im), validation='decoded')
            if '/villager/' in name:
                row.update(entity='villager', conversion='living villager excluded')
            if name == 'pack.png':
                row['conversion'] = 'original pack icon, UA branding used'
            if name.startswith(VILLAGER):
                path = name[len(VILLAGER):-4]
                row.update(entity='zombie_villager', variant=1, base=VILLAGER+'zombie_villager.png',
                           conditions=path, conversion='villager')
            if '/zombie/' in name:
                match = re.fullmatch(r'(zombie|husk|drowned)(\d*|48 \(2\))', PurePosixPath(name).stem)
                if match:
                    index = int(match[2]) if match[2].isdigit() else 1000000
                    if not match[2] and match[1]!='zombie' and '/optifine/' in name:
                        index = 1
                    groups[match[1]].append((index, name))
                elif name.endswith('/drowned_outer_layer.png'):
                    row.update(entity='drowned', conversion='outer')
                else:
                    row['conversion'] = 'unpaired mask'
        elif name.endswith('.ogg'):
            if data[:4] != b'OggS' or b'\x01vorbis' not in data[:160]:
                raise ValueError('Not Vorbis '+name)
            row.update(entity=name.split('/')[-2] if '/mob/' in name else 'zombie',
                       validation='Ogg Vorbis header', conversion='unmapped audio')
            sounds[name[len(AUDIO):-4]] = name
        elif name.endswith(('.json', '.mcmeta')):
            try:
                row.update(metadata=json.loads(data), validation='parsed', conversion='source metadata')
            except ValueError:
                row.update(validation='invalid JSON', conversion='ignored invalid metadata')
        elif name.endswith('.properties'):
            row.update(metadata=data.decode(), conversion='source rules')
    catalog = {}
    for family in FAMILIES[:3]:
        unique = {}
        catalog[family] = []
        for _, name in sorted(groups[family]):
            mask = next((name[:-4]+s for s in ('_e.png', '-e.png', '_e_e.png') if name[:-4]+s in entries), None)
            base = pixels(z.read(name))
            glow = pixels(z.read(mask)) if mask else Image.new('RGBA', base.size)
            if base.size not in [(64,64), (128,128)] or base.size != glow.size:
                raise ValueError(name)
            info = appearance(base, glow, family)
            first = unique.setdefault(info['appearance'], name)
            variant = len(catalog[family])+1
            outer = [name.rpartition('/')[0]+'/drowned_outer_layer.png'] if family == 'drowned' else []
            info.update(entity=family, variant=variant, base=name, mask=mask, overlays=outer,
                        duplicateOf=first if first != name else None)
            entries[name].update(info, conversion='skin')
            if mask:
                entries[mask].update(entity=family, variant=variant, base=name, mask=mask, conversion='mask')
            catalog[family].append(info)
    vill = VILLAGER+'zombie_villager.png'
    layers = [p for p in entries if p.startswith(VILLAGER) and p.endswith('.png') and p != vill]
    entries[vill]['overlays'] = layers
    catalog['zombie_villager'] = [dict(base=vill, variant=1, entity='zombie_villager', overlays=layers,
        appearance=entries[vill]['sha256'], mask=None, missingArms=[], flags=['none'], duplicateOf=None)]
    events, missing = defaultdict(list), []
    def add(sound, event):
        if sound not in sounds:
            missing.append(sound)
            return
        row = entries[sounds[sound]]
        row.update(conversion='event', target='sounds/ua/'+row['sha256'][:24])
        row['soundReferences'].append(event)
        events[event].append(dict(name=row['target'], volume=1.0))
    for source, event in [('ambient','say'), ('hurt','hurt'), ('death','death')]:
        for ref in entries['assets/minecraft/sounds.json']['metadata']['entity.zombie.'+source]['sounds']:
            add(ref if isinstance(ref, str) else ref['name'], 'mob.zombie.'+event)
    for sound, name in sounds.items():
        if entries[name]['soundReferences']:
            continue
        stem = re.sub(r'\d+$', '', sound.replace('/', '.'))
        if stem in {'mob.zombie.step','mob.zombie.wood','mob.zombie.woodbreak','mob.zombie.hurt',
                    'mob.zombie.remedy','mob.zombie.unfect','mob.husk.idle','mob.husk.step','mob.husk.hurt',
                    'mob.husk.death','mob.zombie_villager.say','mob.zombie_villager.hurt','mob.zombie_villager.death'}:
            add(sound, stem.replace('husk.idle','husk.ambient'))
    for sound,name in sounds.items():
        if not entries[name]['soundReferences']:
            # No matching vanilla event. Preserve for manual positional playback only.
            add(sound, 'ua.tzp.'+re.sub(r'\d+$','',sound.replace('/','.')))
            entries[name]['conversion']='manual audio'
    summary = dict(entries=len(entries), files=sum(not p.endswith('/') for p in names),
        variants={k:dict(slots=len(g), unique=sum(not v['duplicateOf'] for v in g),
                         masks=sum(v['mask'] is not None for v in g),
                         flags=Counter(f for v in g for f in v['flags'])) for k,g in catalog.items()},
        audio=len(sounds), events={k:len(v) for k,v in events.items()}, missingSounds=missing,
        status=Counter(e['conversion'] for e in entries.values()),
        unusual=[p for p in entries if p.endswith(('-e.png','_e_e.png',' (2).png','/_e.png'))])
    return dict(summary=summary, entries=entries), catalog, events


def reference_inputs(path):
    with ZipFile(path) as addon, ZipFile(BytesIO(addon.read('They_March_RP.mcpack'))) as rp:
        model = json.loads(rp.read('models/entity/tm_legacy_zombie.geo.json'))['geometry.zombie_takeover.legacy']
        assert (model['texturewidth'],model['textureheight']) == (64,32)
        classic = json.loads(rp.read('entity/zombie.entity.json'))
        assert classic == json.loads(rp.read('subpacks/classic/entity/zombie.entity.json'))
        client = classic['minecraft:client_entity']['description']
        assert client['geometry']['default'] == 'geometry.zombie_takeover.legacy'
        assert pixels(rp.read('textures/entity/zombie_takeover/variants/zombie_00.png')).size == (64,32)
        enhanced = json.loads(rp.read('subpacks/enhanced/render_controllers/tm_enhanced_zombie.json'))
        assert next(iter(enhanced['render_controllers'].values()))['part_visibility']
        return model, client


def geometry(model, family, lit):
    # Extend the classic UV grid for clothing. Drowned have independent
    # left limbs in different locations from the Bedrock drowned mesh.
    independent = family == 'drowned'
    bones = json.loads(dump(model['bones']))
    outer = {'body':(16,32), 'rightArm':(40,32), 'rightLeg':(0,32),
             'leftArm':(48,48) if independent else (40,32),
             'leftLeg':(0,48) if independent else (0,32)}
    for bone in bones:
        name = bone['name']
        if name == 'hat':
            bone.pop('neverRender',None)
        if independent and name in ('leftArm','leftLeg'):
            bone.pop('mirror', None)
            bone['cubes'][0]['uv'] = [32,48] if name == 'leftArm' else [16,48]
        if name in outer:
            bone['cubes'].append(dict(bone['cubes'][0], uv=outer[name], inflate=.25))
        if lit:
            for cube in bone.get('cubes',[]):
                cube['inflate'] = cube.get('inflate',0)+.018
    return dict(texturewidth=64,textureheight=64,visible_bounds_width=3,
                visible_bounds_height=3.5,visible_bounds_offset=[0,1.25,0],bones=bones)


def motion(classic, family):
    animations, scripts = json.loads(dump([classic['animations'],classic['scripts']]))
    assert all(x.startswith(('animation.humanoid.', 'controller.animation.humanoid.',
                             'animation.zombie.', 'controller.animation.zombie.')) for x in animations.values())
    scripts['initialize'] = [s for s in scripts['initialize'] if 'zt_skin' not in s]
    if family == 'drowned':
        animations.update(attack_controller='controller.animation.drowned.attack.rotations',
            attack_rotations='animation.drowned.attack.rotations',baby_attack_rotations='animation.drowned.attack.baby_rotations',
            look_at_target='controller.animation.humanoid.look_at_target')
        scripts['animate'] = ['look_at_target','move',{'riding.body':'q.is_riding'},{'riding.arms':'q.is_riding'},
            {'riding.legs':'q.is_riding'},'holding',{'charging':'q.is_charging'},'attack_controller',
            {'brandish_spear':'v.is_brandishing_spear'},'bob',{'damage_nearby_mobs':'v.damage_nearby_mobs'},
            {'use_item_progress':'v.use_item_interval_progress > 0 || v.use_item_startup_progress > 0'},
            {'swimming':'v.swim_amount > 0'}]
    if family == 'zombie_villager':
        animations.update(humanoid_base_pose_controller='controller.animation.humanoid.base_pose',
                          humanoid_base_pose='animation.humanoid.base_pose')
        scripts['animate'].insert(0, 'humanoid_base_pose_controller')
    # Full-height skeletons already receive the actor's baby scale.
    scripts['scale'] = '1.0'
    scripts['pre_animation'][0] = 'v.use_dedicated_baby_armor = false;'
    scripts['animate'].insert(0, 'humanoid_big_head_controller')
    return dict(animations=animations,scripts=scripts,enable_attachables=True,
                identifier='minecraft:'+family+('_v2' if family=='zombie_villager' else ''),
                min_engine_version='1.8.0',spawn_egg=dict(texture='spawn_egg_'+family),
                materials=dict(default='zombie' if family=='zombie' else 'entity_alphatest',glow='entity_alphatest'),
                textures={},geometry={},render_controllers=[])


def entity_path(family):
    return 'entity/'+family+('_v2' if family=='zombie_villager' else '')+'.entity.json'


def install_client(files, family, spec, controllers):
    files[entity_path(family)] = dump({'format_version':'1.26.0','minecraft:client_entity':{'description':spec}})
    files['render_controllers/ua_'+family+'.json'] = dump(dict(format_version='1.8.0',render_controllers=controllers))

def skin_client(files, z, family, rows, model, classic, entries):
    spec = motion(classic,family)
    controllers = {}
    geo = dict(format_version='1.8.0')
    for key in ['default','glow']:
        name = 'geometry.ua_tzp.'+family+'.'+key
        spec['geometry'][key] = name
        geo[name] = geometry(model,family,key=='glow')
        # With head-only masks keep the animated skeleton but skip unused faces.
        if key=='glow' and not any('body' in v['flags'] for v in rows):
            for bone in geo[name]['bones']:
                if bone['name'] not in ('head','hat'):
                    bone.pop('cubes',None)
    files['models/entity/ua_'+family+'.geo.json'] = dump(geo)
    scripts = spec['scripts']
    marker = 220000 + 10000*FAMILIES.index(family)
    scripts['initialize'] += [f'v.ua_local = 1 + math.floor(math.random(0.0, {len(rows)-1}.999));','v.ua_limbs = 1;']
    scripts['pre_animation'].append(
        f'v.ua_id = (q.skin_id > {marker} && q.skin_id <= {marker+len(rows)}) ? q.skin_id - {marker} : v.ua_local;')
    for side in ['left','right']:
        absent = [v['variant'] for v in rows if side in v['missingArms']]
        expr = ' || '.join('v.ua_id == '+str(n) for n in absent) or '0'
        scripts['pre_animation'].append(f'v.ua_{side} = !({expr});')
    # Even when the skin slot is occupied, never hide the demolition charge.
    guard = "!v.ua_limbs"
    if family == "zombie":
        guard = "(!v.ua_limbs || q.is_item_name_any('slot.weapon.mainhand', 'minecraft:tnt'))"
    scripts['pre_animation'].append(
        '(' + guard + ' && (!v.ua_left || !v.ua_right)) ? { v.ua_id = 1; v.ua_left = 1; v.ua_right = 1; };')
    assert not rows[0]['missingArms']
    visibility = [{s+part+'*':'v.ua_'+s} for s in ('left','right') for part in ('Arm','Item')]
    for v in rows:
        number = str(v['variant'])
        folder = 'textures/ua_tzp/'+family+'/'
        base = pixels(z.read(v['base']))
        mask = pixels(z.read(v['mask'])) if v['mask'] else Image.new('RGBA',base.size)
        for channel, im in [('base',base),('lit',mask)]:
            name = channel+'_'+digest(im.tobytes())[:24]
            path = folder+name
            spec['textures'][channel+number] = path
            if channel == 'base' or v['mask']:
                entries[v['base' if channel=='base' else 'mask']]['target'] = path
            if path+'.png' in files:
                continue
            files[path+'.png'] = png(im)
            if channel == 'lit' and im.getbbox():
                mers = Image.new('RGBA',im.size,(0,0,245,0))
                zero, _, blue, _ = mers.split()
                mers = Image.merge('RGBA',(zero, im.getchannel('A').point(lambda a:round(a*72/255)), blue, zero))
                files[path+'_mers.png'] = png(mers)
                files[path+'.texture_set.json'] = dump({'format_version':'1.21.30','minecraft:texture_set':
                    dict(color=name,metalness_emissive_roughness_subsurface=name+'_mers')})
    spec['textures']['default'] = spec['textures']['base1']
    for start in range(0,len(rows),CHUNK):
        group = rows[start:start+CHUNK]
        condition = f'v.ua_id > {start} && v.ua_id <= {start+len(group)}'
        for channel, key in [('base','default'),('lit','glow')]:
            rc = f'controller.render.ua.{family}.{channel}_{start}'
            array = f'Array.ua_{family}_{channel}_{start}'
            spec['render_controllers'].append({rc:condition})
            controllers[rc] = dict(geometry='Geometry.'+key,materials=[{'*':'Material.'+key}],
                part_visibility=visibility,arrays=dict(textures={array:['Texture.'+channel+str(v['variant']) for v in group]}),
                textures=[f'{array}[v.ua_id - {start+1}]'])
            if channel == 'lit':
                controllers[rc]['ignore_lighting'] = True
    if family == 'drowned':
        outers = sorted({p for v in rows for p in v['overlays']})
        assert len({pixels(z.read(p)).tobytes() for p in outers}) == 1
        path = 'textures/ua_tzp/drowned/outer'
        for p in outers:
            entries[p]['target'] = path
        files[path+'.png'] = z.read(outers[0])
        spec['textures']['outer'] = path
        if pixels(files[path+'.png']).getbbox():
            rc = 'controller.render.ua.drowned.outer'
            controllers[rc] = dict(geometry='Geometry.glow',materials=[{'*':'Material.default'}],textures=['Texture.outer'])
            spec['render_controllers'].append(rc)
    install_client(files,family,spec,controllers)


def villager_client(files,z,classic,entries):
    family = 'zombie_villager'
    spec = motion(classic,family)
    spec['geometry']['default'] = 'geometry.zombie.villager_v2'
    spec['scripts']['pre_animation'] += ['v.ua_job = math.clamp(q.variant,0,14);']
    controllers = {}
    full = []
    for group,options,index in [('base',['zombie_villager'],'0'),('type',TYPES,'q.mark_variant'),
            ('profession',PROFESSIONS,'v.ua_job'),('profession_level',LEVELS,'math.clamp(q.trade_tier,0,4)')]:
        array = 'Array.ua_'+group
        aliases = []
        for option in options:
            key = 'default' if group=='base' else group+'_'+option
            aliases.append('Texture.'+key)
            out = 'textures/ua_tzp/villager/'+key
            spec['textures'][key] = out
            if option == 'unskilled':
                files[out+'.png'] = png(Image.new('RGBA',(64,64)))
                continue
            src = VILLAGER+('' if group=='base' else group+'/')+option+'.png'
            entries[src]['target'] = out
            files[out+'.png'] = z.read(src)
            if entries.get(src+'.mcmeta',{}).get('metadata',{}).get('villager',{}).get('hat')=='full':
                full.append(PROFESSIONS.index(option))
        name = 'controller.render.ua.villager.'+group
        rule = {'profession':'!q.is_baby && v.ua_job > 0',
                'profession_level':'!q.is_baby && v.ua_job > 0 && v.ua_job < 14'}.get(group)
        spec['render_controllers'].append({name:rule} if rule else name)
        controllers[name] = dict(geometry='Geometry.default',materials=[{'*':'Material.default'}],
            arrays=dict(textures={array:aliases}),textures=[array+'['+index+']'],rebuild_animation_matrices=True)
    visible = 'q.is_baby || !('+' || '.join('v.ua_job == '+str(x) for x in full)+')'
    controllers['controller.render.ua.villager.type']['part_visibility'] = [{'helmet':visible},{'brim':visible}]
    install_client(files,family,spec,controllers)
    # Pre-village-update saves can still contain the five-profession identifier.
    spec['identifier']='minecraft:zombie_villager'
    spec['scripts']['pre_animation'][-1]=('v.ua_job = q.variant == 0 ? 1 : q.variant == 1 ? 5 : '
        'q.variant == 2 ? 7 : q.variant == 3 ? 8 : q.variant == 4 ? 11 : 0;')
    spec['render_controllers'].pop()
    files['entity/zombie_villager.entity.json']=dump({'format_version':'1.26.0',
        'minecraft:client_entity':{'description':spec}})


def save_zip(path,files):
    with ZipFile(path,'w') as out:
        for name,data in sorted(files.items()):
            out.writestr(ZipInfo(name),data,compress_type=ZIP_DEFLATED)


def compile_pack(z,report,catalog,events,reference):
    model, classic = reference_inputs(reference)
    manifest = dict(format_version=2,header=dict(name=TITLE,description="Tissou's Zombie Pack 2.7 | UndeadApocalypse",
        uuid='ad30671d-03db-4292-a006-8cd30c363d7d',version=[2,7,2],min_engine_version=[1,26,40]),
        modules=[dict(type='resources',uuid='08b6e7d7-e82d-4624-9acf-70293db8cd05',version=[2,7,2])])
    files = {'pack_icon.png':Path('icon.png').read_bytes(),'manifest.json':dump(manifest),
        'CREDITS.txt':Path('docs/TISSOU-CREDITS.txt').read_bytes()}
    entries = report['entries']
    for family in FAMILIES[:3]:
        skin_client(files,z,family,catalog[family],model,classic,entries)
    villager_client(files,z,classic,entries)
    for p,row in entries.items():
        if row['conversion'] in ('event','manual audio'):
            files[row['target']+'.ogg'] = z.read(p)
    files['sounds/sound_definitions.json'] = dump(dict(format_version='1.14.0',
        sound_definitions={k:dict(category='hostile',sounds=v) for k,v in events.items()}))
    save_zip(PACK,files)
    registry = {family:[dict(id=v['variant'],flags=v['flags'],unique=not v['duplicateOf'],
        source=v['base'],mask=v['mask']) for v in group] for family,group in catalog.items()}
    (ROOT/'registry.json').write_bytes(dump(registry)+b'\n')
    save_zip(ROOT/'audit.zip',{'assets.json':dump(report)})
    (ROOT/'summary.json').write_text(json.dumps(report['summary'],indent=2)+'\n',newline='\n')

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('archive', type=Path)
    parser.add_argument('--reference', type=Path)
    args = parser.parse_args()
    with ZipFile(args.archive) as source:
        report, catalog, events = audit(source)
        print(json.dumps(report['summary'], indent=2))
        ROOT.mkdir(exist_ok=True)
        Path('build').mkdir(exist_ok=True)
        Path('build/tissou-audit.json').write_bytes(dump(report))
        if args.reference:
            compile_pack(source, report, catalog, events, args.reference)
