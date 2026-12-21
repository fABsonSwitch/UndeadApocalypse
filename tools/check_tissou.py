"""Check the standalone graph, including every selector and optional source pixels."""
import argparse
from tissou import FAMILIES, PACK, ROOT, CHUNK, TITLE, ZipFile, Path, json, pixels, digest, entity_path


def validate(source=None):
    registry = json.loads((ROOT/'registry.json').read_bytes())
    with ZipFile(ROOT/'audit.zip') as z:
        report = json.loads(z.read('assets.json'))
    assert json.loads((ROOT/'summary.json').read_bytes()) == report['summary']
    if source:
        assert set(source.namelist()) == set(report['entries'])
    with ZipFile(PACK) as pack:
        assert pack.testzip() is None and len(pack.namelist()) == len(set(pack.namelist()))
        def read(p):
            return json.loads(pack.read(p))
        assert read('manifest.json')['header']['name'] == TITLE
        for name in pack.namelist():
            assert '..' not in name and not name.startswith('/')
            if name.endswith('.json'):
                read(name)
            if name.endswith('.texture_set.json'):
                tx = read(name)['minecraft:texture_set']
                assert name.endswith('/'+tx['color']+'.texture_set.json')
                root = name.rpartition('/')[0]+'/'
                green = pixels(pack.read(root+tx['metalness_emissive_roughness_subsurface']+'.png')).getchannel('G')
                alpha = pixels(pack.read(root+tx['color']+'.png')).getchannel('A')
                assert green.tobytes() == alpha.point(lambda a:round(a*72/255)).tobytes()
        for p,row in report['entries'].items():
            if source:
                assert digest(source.read(p)) == row['sha256']
            if 'target' not in row:
                continue
            if p.endswith('.ogg'):
                assert digest(pack.read(row['target']+'.ogg')) == row['sha256']
            elif source:
                im = pixels(pack.read(row['target']+'.png'))
                assert list(im.size) == row['dimensions'] and im.tobytes() == pixels(source.read(p)).tobytes(), p
        for family, rows in registry.items():
            assert len(rows) == report['summary']['variants'][family]['slots']
            client = read(entity_path(family))['minecraft:client_entity']['description']
            assert client['min_engine_version']=='1.8.0'
            if family!='zombie_villager':
                assert any('v.ua_local = 1 + math.floor(math.random(' in s for s in client['scripts']['initialize'])
                assert any('q.skin_id' in s for s in client['scripts']['pre_animation'])
            if family == 'zombie':
                assert any("q.is_item_name_any('slot.weapon.mainhand', 'minecraft:tnt')" in s and 'v.ua_id = 1;' in s
                           for s in client['scripts']['pre_animation'])
            tex = client['textures']
            for path in set(tex.values()):
                assert path+'.png' in pack.namelist(),path
            for anim in client['scripts']['animate']:
                assert (anim if isinstance(anim,str) else next(iter(anim))) in client['animations'],anim
            rc = read('render_controllers/ua_'+family+'.json')['render_controllers']
            assert {x if isinstance(x,str) else next(iter(x)) for x in client['render_controllers']} == set(rc)
            for control in rc.values():
                for arr in control.get('arrays',{}).get('textures',{}).values():
                    assert len(arr)<=CHUNK and all(key.split('.')[1] in tex for key in arr)
                assert control['geometry'].split('.')[1] in client['geometry']
            if family=='zombie_villager':
                legacy=read('entity/zombie_villager.entity.json')['minecraft:client_entity']['description']
                assert legacy['identifier']=='minecraft:zombie_villager' and legacy['textures']==tex
                assert len(tex)==28 and len(rc)==4
                continue
            geo = read('models/entity/ua_'+family+'.geo.json')
            for name in client['geometry'].values():
                m = geo[name]
                assert (m['texturewidth'],m['textureheight']) == (64,64)
                bones = {b['name']:b for b in m['bones']}
                for bone, uv in [('head',[0,0]),('hat',[32,0]),('body',[16,16]),('rightArm',[40,16]),
                                 ('rightLeg',[0,16]),('leftArm',[32,48] if family=='drowned' else [40,16]),
                                 ('leftLeg',[16,48] if family=='drowned' else [0,16])]:
                    if 'cubes' not in bones[bone]:
                        assert name.endswith('.glow') and bone not in ('head','hat')
                        continue
                    assert bones[bone]['cubes'][0]['uv']==uv and not bones[bone].get('neverRender')
                    assert bool(bones[bone].get('mirror')) == (bone.startswith('left') and family!='drowned')
            for i,row in enumerate(rows):
                assert row['id']==i+1
                start = i//CHUNK*CHUNK
                for channel in ('base','lit'):
                    control = rc[f'controller.render.ua.{family}.{channel}_{start}']
                    assert bool(control.get('ignore_lighting')) == (channel=='lit')
                    array, values = next(iter(control['arrays']['textures'].items()))
                    assert control['textures']==[f'{array}[v.ua_id - {start+1}]']
                    key = values[i-start].split('.')[1]
                    p = row['source' if channel=='base' else 'mask']
                    if p:
                        assert tex[key]==report['entries'][p]['target']
                    else:
                        assert not pixels(pack.read(tex[key]+'.png')).getbbox()
        for event, definition in read('sounds/sound_definitions.json')['sound_definitions'].items():
            assert len(definition['sounds']) == report['summary']['events'][event]
            for sound in definition['sounds']:
                assert sound['name']+'.ogg' in pack.namelist()
        print('Validated',sum(map(len,registry.values())),'slots and',len(pack.namelist()),'pack files',
              'against all source bytes and pixels' if source else 'offline')


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--source',type=Path)
    args=parser.parse_args()
    if args.source:
        with ZipFile(args.source) as z:
            validate(z)
    else:
        validate()
