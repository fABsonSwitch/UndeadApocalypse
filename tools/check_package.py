"""Read-only checks for a built ZIP. Pass --source for byte-level source validation."""
import argparse
import json
import re
from pathlib import Path
from zipfile import ZipFile

p=argparse.ArgumentParser()
p.add_argument('file',type=Path)
p.add_argument('--source',type=Path)
p.add_argument('--undead',type=Path)
p.add_argument('--actions',type=Path)
p.add_argument('--awareness',type=Path)
args=p.parse_args()
with ZipFile(args.file) as z:
    root = 'fABsUndeadApocalypse/'
    def payload(path):
        return z.read(root + path)
    for name in z.namelist():
        assert name.startswith(root) and not name.startswith(root + root), name
        assert not set(name.split('/')).intersection(('', '.', '..')) and '\\' not in name and ':' not in name, name
    names={name.removeprefix(root) for name in z.namelist()}
    assert len({name.casefold() for name in names}) == len(names)
    assert len(names)==len(z.namelist()) and z.testzip() is None
    def read(path):
        return json.loads(payload(path))
    for path in names:
        if path.endswith(('.json','.template')):
            read(path)
    icon=Path('icon.png').read_bytes()
    assert icon.startswith(b'\x89PNG\r\n\x1a\n') and payload('icon.png')==icon
    for path in names:
        if path.startswith('resource_packs/') and path.endswith('/manifest.json'):
            assert payload(path.removesuffix('manifest.json')+'pack_icon.png')==icon
    uuids=[]
    for pack in ('ua_visuals','ua_audio','ua_effects'):
        spec=read('resource_packs/'+pack+'/manifest.json')
        uuids.extend([spec['header']['uuid']]+[module['uuid'] for module in spec['modules']])
    assert len(set(uuids))==len(uuids)
    for family in ('zombie','husk','drowned'):
        path='resource_packs/ua_visuals/textures/entity/zombie/'+family+'.png'
        data=payload(path)
        assert data[:4]==b'\x89PNG' and int.from_bytes(data[16:20],'big')==64
        assert int.from_bytes(data[20:24],'big')==(64 if family=='drowned' else 32)
        assert path+'.off' not in names
    assert not any('textures/entity/steve' in name or 'entity/player.' in name for name in names)
    manifest=read('manifest.json')
    import tomllib
    package=tomllib.loads(Path('lip.toml').read_text(encoding='utf-8'))
    if '-' not in manifest['version']:
        assert manifest['version'] == package['version']
    variant, = (v for v in package['variants'][''] if v['side'] == manifest['platform'])
    asset, = variant['assets']
    assert asset['type'] == 'zip' and asset['place'] == [{'src':root,'dest':'mods/'+root}]
    assert asset['urls'] == ['https://{{id}}/releases/download/v{{version}}/' + args.file.name]
    assert manifest['platform'] in ('client','server') and manifest['type']=='native'
    assert manifest['name']=='fABsUndeadApocalypse' and manifest['entry']=='fABsUndeadApocalypse.dll'
    assert 'UndeadApocalypse.dll' not in names and 'config/config.json' not in names
    dll=payload(manifest['entry'])
    import hashlib
    assert hashlib.sha256(args.file.read_bytes()).hexdigest()==args.file.with_suffix('.zip.sha256').read_text().split()[0]
    assert read('BUILD.json')['platform']==manifest['platform']
    assert args.file.name==f"fABs-Undead-Apocalypse-{manifest['platform'].capitalize()}-x64-Windows.zip"
    assert ('server_resources.ps1' in names)==(manifest['platform']=='server')
    assert read('BUILD.json')['version']=='v'+manifest['version']
    assert ('fABsUndeadApocalypse '+manifest['version']+' | Tissou 2.7').encode() in dll
    assert ('fABsUndeadApocalypse '+manifest['version']+' | native loaded').encode() in dll
    assert ('Undead Apocalypse '+manifest['version']).encode() in dll
    warning='The sun is starting to set and you feel uneasy about the coming night...'
    denial='You may not rest now; this is a Night of the Undead'
    for line in (warning,denial):
        assert ('\u00a7c'+line).encode('utf-8') in dll
    assert re.fullmatch('[a-f0-9]{40}',read('BUILD.json')['commit'])
    assert {'INSTALL.md','TESTING.md','PARITY.md','REGRESSION.md'} <= names
    pe=int.from_bytes(dll[60:64],'little')
    assert dll[pe:pe+6]==b'PE\x00\x00\x64\x86'
    assert dll[:2]==b'MZ' and b'll_mod_load\0' in dll
    assert b'?resolveSymbol@memory@ll@@YAPEAXPEBD@Z\0' in dll, 'Missing LeviLamina runtime symbol resolver'
    assert dll==Path('bin/fABsUndeadApocalypse/fABsUndeadApocalypse.dll').read_bytes()
    opts=[v for group in read('modmenu.json')['config']['files'][0]['sections'] for v in group['options']]
    cfg=read('default-config.json')
    assert len(opts)==len(cfg) and cfg['animationMode']==1 and not cfg['vanillaSkins'] and cfg['tissouTextures']
    assert cfg['disableCustomAnimations'] is False and any(o['key']=='disableCustomAnimations' for o in opts)
    assert cfg['tissouAudio'] and cfg['emissiveEyes'] and cfg['hordeSound'] and cfg['hordeVolumePercent']==120
    assert cfg['preventSleep'] and cfg['randomizeEncounters'] and cfg['randomGainPoints']==15
    assert cfg['awarenessEndPercent']==125 and set(o['key'] for o in opts)==set(cfg)
    assert 'licenses/ModMenuBE.txt' in names
    if read('BUILD.json')['platform']=='client':
        assert b'fABsUndeadApocalypse_GetApi\0' in dll
        assert b'ModMenu_GetApi' in dll and b'Reset to Defaults' in dll
    controls={o['key']:o for o in opts}
    for key,value,lo,hi in [('minSpawn',70,10,256),('maxSpawn',75,10,256),('caveSpawnDistance',50,10,100),
                            ('activeCap',80,1,2048)]:
        field=controls[key]
        assert (cfg[key],field['min'],field['max'],field['step'])==(value,lo,hi,1)
    assert cfg['daytimeLocalMinimum']==2 and cfg['daytimeRefillSeconds']==20
    assert cfg['hordeBlockBreaking'] and cfg['blockBreakingDay']==30 and cfg['demolition'] and cfg['demolitionAmmo']==5
    for opt in opts:
        val=cfg[opt['key']]
        if 'min' in opt:
            assert opt['min']<=val<=opt['max']
    assert 'resource_packs/ua_effects/particles/blood.json' in names
    blood_path='resource_packs/ua_effects/textures/ua/bloodx64.png'
    assert payload(blood_path)[16:24]==b'\0\0\0@\0\0\0@'
    for variant,extent in [('blood',1.0),('blood_small',.48)]:
        fx=read('resource_packs/ua_effects/particles/'+variant+'.json')['particle_effect']
        assert fx['description']['identifier']=='ua:'+variant
        assert 'resource_packs/ua_effects/'+fx['description']['basic_render_parameters']['texture']+'.png'==blood_path
        components=fx['components']
        assert fx['description']['basic_render_parameters']['material']=='particles_blend'
        assert components['minecraft:particle_lifetime_expression']['max_lifetime']>=1.05
        assert components['minecraft:emitter_shape_disc']['radius']==0
        bb=components['minecraft:particle_appearance_billboard']
        assert bb['size']==[extent,extent] and bb['facing_camera_mode']=='emitter_transform_xz'
        assert bb['uv']['uv_size']==[64,64] and 'flipbook' not in bb['uv']
        assert components['minecraft:particle_initial_speed']==0
        assert components['minecraft:emitter_rate_instant']['num_particles']==1
    assert cfg['independentSpawning'] and cfg['overworldHostileFilter'] and cfg['zombieVillagerTextures']
    rp='resource_packs/ua_visuals/'
    audio='resource_packs/ua_audio/'
    assert {'TISSOU.md','TISSOU-CREDITS.txt','library/audit.zip','library/registry.json','library/summary.json'}<=names
    assert not any(n.startswith(('config/','data/')) for n in names)
    with ZipFile('assets/integration.zip') as common:
        assert len(common.namelist())==6
        for name in common.namelist():
            assert payload(name)==common.read(name),name
    assert payload('resource_packs/ua_effects/sounds/ua/horde_scream.ogg').startswith(b'OggS')
    for family in ('zombie','husk'):
        assert 'library/'+family+'.actions.template' in names
        assert rp+'models/entity/ua_bridge_'+family+'.geo.json' in names
    if args.awareness:
        with ZipFile(args.awareness) as jar:
            assert payload(blood_path)==jar.read('assets/zombieawareness/textures/entities/bloodx64.png')
    if args.undead:
        with ZipFile(args.undead) as jar:
            assert json.loads(jar.read('assets/undeadnights/lang/en_us.json'))['message.undeadnights.horde_night']==warning
            mixin,=[name for name in jar.namelist() if name.endswith('/PlayerEntityBedSleepingMessageMixin.class')]
            assert denial.encode() in jar.read(mixin)
            assert payload('resource_packs/ua_effects/sounds/ua/horde_scream.ogg')==jar.read('assets/undeadnights/sounds/horde_scream.ogg')
    if args.actions:
        with ZipFile(args.actions) as pack:
            for key,family in [('dup','zombie'),('dse','husk')]:
                original=json.loads(pack.read('entity/'+key+'.json'))['minecraft:client_entity']['description']
                bridge=read('library/'+family+'.actions.template')['minecraft:client_entity']['description']
                assert bridge['animations']==original['animations']
                assert bridge['scripts']['animate']==original['scripts']['animate']
                assert bridge['geometry']['default'].startswith('geometry.ua_tzp.bridge.')
    for path,size in read('library/files.json').items():
        assert z.getinfo(root+path).file_size==size
    from tissou import PACK,ROOT,FAMILIES,entity_path
    assert read('library/registry.json')==json.loads((ROOT/'registry.json').read_bytes())
    with ZipFile(PACK) as ref:
        import bake_motion
        data=json.loads(bake_motion.SOURCE.read_bytes())
        baked=bake_motion.bake(ref,data)
        assert bake_motion.validate(ref,data,baked)==(41,6)
        for path,blob in baked.items():
            assert payload(rp+path)==blob,path
        for key,path in bake_motion.STOCK.items():
            assert payload('library/'+key+'.bma.template')==baked[path]
        assert payload('library/legacy.template')==ref.read(bake_motion.LEGACY)
        for path in ref.namelist():
            if path in baked: continue
            if path not in ('manifest.json','CREDITS.txt','sounds/sound_definitions.json'):
                assert payload((audio if path.startswith('sounds/') else rp)+path)==ref.read(path),path
        for family in FAMILIES:
            assert payload('library/'+family+'.template')==ref.read(entity_path(family))
        definitions=read('library/audio.template')
        assert definitions==read(audio+'sounds/sound_definitions.json')
        routes=read(audio+'sounds.json')['entity_sounds']['entities']
        assert set(routes)=={'zombie_villager','zombie_villager_v2'}
        expected={'ambient':('say',3),'hurt':('hurt',2),'death':('death',2),'step':('step',5)}
        for entity,route in routes.items():
            assert set(route['events'])==set(expected)
            for event,(stem,count) in expected.items():
                key=route['events'][event]
                if isinstance(key,dict): key=key['sound']
                assert key==('ua.tzp.' if stem=='step' else '')+'mob.zombie_villager.'+stem
                sounds=definitions['sound_definitions'][key]['sounds']
                assert len(sounds)==count
                assert all(payload(audio+s['name']+'.ogg').startswith(b'OggS') for s in sounds)
        assert 'ua.horde' not in definitions['sound_definitions']
        assert 'ua.horde' in read('resource_packs/ua_effects/sounds/sound_definitions.json')['sound_definitions']
        definitions['sound_definitions'].pop('ua.horde',None)
        assert definitions==json.loads(ref.read('sounds/sound_definitions.json'))
    if args.source:
        with ZipFile(args.source) as source:
            for event,(stem,count) in expected.items():
                key=('ua.tzp.' if stem=='step' else '')+'mob.zombie_villager.'+stem
                sounds=definitions['sound_definitions'][key]['sounds']
                assert sorted(payload(audio+s['name']+'.ogg') for s in sounds)==sorted(
                    source.read(f'assets/minecraft/sounds/mob/zombie_villager/{stem}{i}.ogg') for i in range(1,count+1))
            from check_tissou import validate
            validate(source)
    print('Verified',len(names),'files,',len(opts),'options, and exact DLL match')
