"""Read-only checks for a built ZIP. Pass --source for byte-level private-pack validation."""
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
    names=set(z.namelist())
    assert len(names)==len(z.namelist()) and z.testzip() is None
    def read(path):
        return json.loads(z.read(path))
    for path in names:
        if path.endswith(('.json','.template')):
            read(path)
    icon=Path('icon.png').read_bytes()
    assert icon.startswith(b'\x89PNG\r\n\x1a\n') and z.read('icon.png')==icon
    for path in names:
        if path.startswith('resource_packs/') and path.endswith('/manifest.json'):
            assert z.read(path.removesuffix('manifest.json')+'pack_icon.png')==icon
    manifest=read('manifest.json')
    assert manifest['platform']=='client' and manifest['type']=='native'
    dll=z.read(manifest['entry'])
    import hashlib
    assert hashlib.sha256(args.file.read_bytes()).hexdigest()==args.file.with_suffix('.zip.sha256').read_text().split()[0]
    assert read('BUILD.json')['version'] in args.file.name
    assert read('BUILD.json')['version']=='v'+manifest['version']
    assert manifest['version'].encode() in dll
    assert re.fullmatch('[a-f0-9]{40}',read('BUILD.json')['commit'])
    assert {'INSTALL.md','TESTING.md','PARITY.md'} <= names
    pe=int.from_bytes(dll[60:64],'little')
    assert dll[pe:pe+6]==b'PE\x00\x00\x64\x86'
    assert dll[:2]==b'MZ' and b'll_mod_load\0' in dll
    assert b'?resolveSymbol@memory@ll@@YAPEAXPEBD@Z\0' in dll, 'Missing LeviLamina runtime symbol resolver'
    assert dll==Path('bin/UndeadApocalypse/UndeadApocalypse.dll').read_bytes()
    opts=[v for group in read('modmenu.json')['config']['files'][0]['sections'] for v in group['options']]
    cfg=read('default-config.json')
    assert len(opts)==len(cfg) and cfg['animationMode']==0 and cfg['vanillaSkins'] is True
    for opt in opts:
        val=cfg[opt['key']]
        if 'min' in opt:
            assert opt['min']<=val<=opt['max']
    if args.actions:
        with ZipFile(args.actions) as pack:
            original=json.loads(pack.read('entity/dup.json'))['minecraft:client_entity']['description']
        bridge=read('library/actions.template')['minecraft:client_entity']['description']
        for key in ('animations','scripts','geometry','particle_effects','sound_effects'):
            assert bridge[key]==original[key]
    if not args.source:
        assert not any(n.startswith(('resource_packs/ua_audio/','resource_packs/ua_visuals/','library/')) for n in names)
    assert 'resource_packs/ua_effects/particles/blood.json' in names
    blood_path='resource_packs/ua_effects/textures/ua/bloodx64.png'
    assert z.read(blood_path)[16:24]==b'\0\0\0@\0\0\0@'
    for variant,extent in [('blood',1.0),('blood_small',.48)]:
        fx=read('resource_packs/ua_effects/particles/'+variant+'.json')['particle_effect']
        assert fx['description']['identifier']=='ua:'+variant
        assert 'resource_packs/ua_effects/'+fx['description']['basic_render_parameters']['texture']+'.png'==blood_path
        components=fx['components']
        bb=components['minecraft:particle_appearance_billboard']
        assert bb['size']==[extent,extent] and bb['facing_camera_mode']=='emitter_transform_xz'
        assert bb['uv']['uv_size']==[64,64] and 'flipbook' not in bb['uv']
        assert components['minecraft:particle_initial_speed']==0
        assert components['minecraft:emitter_rate_instant']['num_particles']==1
    if not args.source:
        from blood import public_mark
        assert z.read(blood_path)==public_mark()
        assert not any(n.endswith(('.ogg','.png')) and n not in ('icon.png','resource_packs/ua_effects/pack_icon.png',blood_path) for n in names)
    else:
        rp='resource_packs/ua_visuals/'
        assert rp+'manifest.json' not in names and read(rp+'manifest.json.off')['header']['uuid']
        assert z.read(rp+'pack_icon.png')==icon
        assert not any(n.startswith(rp+'entity/') and n.endswith('.json') for n in names)
        assert z.read(rp+'textures/entity/zombie/zombie.png')==z.read(rp+'textures/ua/base1633.png')
        if args.awareness:
            with ZipFile(args.awareness) as jar:
                assert z.read('resource_packs/ua_effects/textures/ua/bloodx64.png')==jar.read('assets/zombieawareness/textures/entities/bloodx64.png')
            components=read('resource_packs/ua_effects/particles/blood.json')['particle_effect']['components']
            assert components['minecraft:emitter_rate_instant']['num_particles']==1
            assert 'minecraft:emitter_shape_disc' not in components
        for mob in ('zombie','husk','drowned'):
            spec=read('library/'+mob+'.compact.template')['minecraft:client_entity']['description']
            assert spec['identifier']=='minecraft:'+mob and len(spec['textures'])==33
            assert spec['textures']['default']==spec['textures']['base0']
            assert spec['materials']['default']==mob
            assert spec['geometry']['default'].startswith('geometry.zombie.')
            assert spec['render_controllers']==['controller.render.ua.compact.lit']
            assert spec['materials']['lit']=='entity_emissive_alpha'
            from PIL import Image
            from io import BytesIO
            for index in range(16):
                prefix=rp+'textures/ua/compact/'+mob+'_'
                def pixels(kind):
                    return Image.open(BytesIO(z.read(prefix+kind+str(index)+'.png'))).convert('RGBA')
                base,mask,lit=map(pixels,('base','glow','lit'))
                assert base.size==lit.size==mask.size
                assert lit.getchannel('A').histogram()[255]>850
                for x,y in ((x,y) for y in range(base.height) for x in range(base.width)):
                    body,eye,result=base.getpixel((x,y)),mask.getpixel((x,y)),lit.getpixel((x,y))
                    if eye[3]:
                        assert result[:3]==eye[:3] and 0<result[3]<255
                    else:
                        assert result==body
            assert 'query.is_baby' in spec['scripts']['scale']
            assert all(rp+path+'.png' in names for path in spec['textures'].values())
        rc=read(rp+'render_controllers/ua.render_controllers.json')['render_controllers']
        anim=read(rp+'animations/ua.animation.json')['animations']
        assert len(anim)==9
        desc=read('library/bundled.template')['minecraft:client_entity']['description']
        for template in ('bundled','vanilla'):
            spec=read('library/'+template+'.template')['minecraft:client_entity']['description']
            assert spec['min_engine_version']=='1.26.60'
        assert set(desc['animations'].values())==set(anim)
        assert desc['render_controllers']==['controller.render.ua.lit'] and 'controller.render.ua.base' in rc
        for value in rc.values():
            for table in value['arrays']['textures'].values():
                assert len(table)==1634
                for key in table:
                    assert rp+desc['textures'][key.split('.')[1]]+'.png' in names
        audio='resource_packs/ua_audio/'
        defs=read(audio+'sounds/sound_definitions.json')['sound_definitions']
        for event in defs.values():
            for sound in event['sounds']:
                assert audio+sound['name']+'.ogg' in names
        with ZipFile(args.source) as source:
            files=set(source.namelist())
            from PIL import Image
            from io import BytesIO
            for mob in ('zombie','husk','drowned'):
                path='textures/entity/zombie/'+mob
                assert z.read(rp+path+'.png')==source.read('assets/minecraft/'+path+'.png')
                if mob=='drowned':
                    continue
                mask=Image.open(BytesIO(source.read('assets/minecraft/'+path+'_e.png'))).convert('RGBA')
                mer=Image.open(BytesIO(z.read(rp+path+'_mer.png')))
                assert mer.getchannel('G').tobytes()==mask.getchannel('A').tobytes()
                assert read(rp+path+'.texture_set.json')['minecraft:texture_set']['color']==mob
            count=0
            for path in files:
                m=re.search('/zombie/zombie([0-9]*)[.]png$',path)
                if not m:
                    continue
                slot=int(m[1]) if m[1] else 1632 if '/optifine/' in path else 1633
                mask=next(path[:-4]+tail for tail in ('_e.png','-e.png','_e_e.png') if path[:-4]+tail in files)
                for kind,src in [('base',path),('glow',mask)]:
                    assert z.read(rp+'textures/ua/'+kind+str(slot)+'.png')==source.read(src)
                count+=1
            assert count==1633
            expected={source.read(f) for f in files if f.endswith('.ogg')}
            with ZipFile(args.undead) as jar:
                expected.add(jar.read('assets/undeadnights/sounds/horde_scream.ogg'))
            assert expected=={z.read(f) for f in names if f.endswith('.ogg')}
    print('Verified',len(names),'files,',len(opts),'options, and exact DLL match')
