"""Build zombie-only Better Mob Animations resources on Tissou UV layouts."""
from copy import deepcopy
import argparse
import json
from pathlib import Path
import re
from zipfile import ZipFile
from tissou import FAMILIES, ROOT, PACK, dump, entity_path

SOURCE = ROOT/'undead-motion.json'
FILES = ('zombie.v1.0','husk.v1.0','drowned','zombie_villager_v2')
LEGACY = 'entity/zombie_villager.entity.json'
SHARED = {'animation.common.look_at_target','animation.humanoid.big_head'}
STOCK = dict(zip(FAMILIES, map(entity_path,FAMILIES)))
STOCK['legacy'] = LEGACY

def extract(path):
    """Keep the four client bindings and their motion graph, without foreign textures or renderers."""
    with ZipFile(path) as z:
        base, = [p[:-len('manifest.json')] for p in z.namelist() if p.endswith('manifest.json')]
        def read(name):
            text=z.read(base+name).decode('utf-8-sig')
            # The villager definition contains comments and trailing commas.
            text=re.sub(r'(?m)^\s*//[^\n]*','',text)
            return json.loads(re.sub(r',\s*([\]}])',r'\1',text))
        assert read('manifest.json')['header']['uuid']=='d3c62154-bb75-4828-89e9-36183acacf9c'
        bindings={}
        refs=set()
        for family,name in zip(FAMILIES,FILES):
            d=read('entity/'+name+'.entity.json')['minecraft:client_entity']['description']
            assert d['identifier']=='minecraft:'+family+('_v2' if family=='zombie_villager' else '')
            refs.update(d['animations'].values())
            bindings[family]=dict(animations=d['animations'],animate=d['scripts']['animate'],
                attack=next(s for s in d['scripts']['pre_animation'] if 'variable.zombie.attack' in s))
        animations={}
        for family in ('zombie','drowned'):
            animations.update(read('animations/'+family+'.animation.json')['animations'])
        controllers=read('animation_controllers/zombie.animation_controllers.json')['animation_controllers']
        assert refs-animations.keys()-controllers.keys()==SHARED
        def skeleton(model):
            return [{k:v for k,v in b.items() if k in ('name','parent','pivot','rotation','locators')} for b in model['bones']]
        zombie=read('models/entity/zombie.geo.json')['geometry.zombiev1']
        drowned,=[r for r in read('models/entity/drowned_v1.0.geo.json')['minecraft:geometry']
                  if r['description']['identifier']=='geometry.drowned']
        return dict(bindings=bindings,animations={k:v for k,v in animations.items() if k in refs},
                    controllers={k:v for k,v in controllers.items() if k in refs},
                    skeletons=dict(zombie=skeleton(zombie),drowned=skeleton(drowned)))

def scoped(key):
    if key in SHARED: return key
    assert key.startswith(('animation.','controller.animation.'))
    return key.replace('animation.','animation.ua_bma.',1)

def villager_skin(bones):
    # Preserve the tall head, nose, clothing and profession hat atlas. The
    # zombie-villager entry in BMA points to a stock, unsegmented model.
    def box(origin,size,uv,inflate=0):
        return dict(origin=origin,size=size,uv=uv,inflate=inflate)
    bones['head']['cubes']=[box([-4,24,-4],[8,10,8],[0,0],.25),box([-1,23,-6],[2,4,2],[24,0],.25)]
    bones['helmet']=dict(name='helmet',parent='head',pivot=[0,24,0],cubes=[box([-4,24,-4],[8,10,8],[32,0],.5)])
    bones['brim']=dict(name='brim',parent='head',pivot=[0,24,0],rotation=[-90,0,0],
                       cubes=[box([-8,16,-6],[16,16,1],[30,47],.1)])
    bones['body']['cubes']=[box([-4,12,-3],[8,12,6],[16,20]),box([-4,6,-3],[8,18,6],[0,38],.5)]
    for side,x in [('left',0),('right',-4)]:
        bones[side+'Leg'].update(mirror=side=='left',cubes=[box([x,0,-2],[4,12,4],[0,22])])
        bones[side+'Arm'].update(mirror=side=='left',cubes=[box([4 if side=='left' else -8,12,-2],[4,12,4],[44,22])])

def rig(data,family,skin,layer):
    drowned=family=='drowned'
    joints=deepcopy(data['skeletons']['drowned' if drowned else 'zombie'])
    if drowned:
        # Death and shared clips also address the zombie root.
        joints.insert(0,dict(name='root',pivot=[0,12,0]))
    bones={b['name']:b for b in joints}
    if drowned: bones['body']['parent']='root'
    if family=='zombie_villager':
        villager_skin(bones)
    else:
        for part in skin['bones']:
            if not part.get('cubes'): continue
            name=part['name']
            if drowned and name=='body': name='torso'
            bones[name]['cubes']=deepcopy(part['cubes'])
            if part.get('mirror'): bones[name]['mirror']=True
    # Each articulated half gets its own six rows on the same atlas.
    for upper,lower in [('leftArm','elbow'),('rightArm','elbow2'),('leftLeg','knee'),('rightLeg','knee2')]:
        segment=bones[upper]
        if 'cubes' not in segment: continue
        distal=bones[lower]
        distal['cubes']=deepcopy(segment['cubes'])
        if segment.get('mirror'): distal['mirror']=True
        for top,bottom in zip(segment['cubes'],distal['cubes']):
            assert top['size']==[4,12,4]
            top['origin'][1]+=6
            top['size'][1]=bottom['size'][1]=6
            bottom['uv'][1]+=6
    desc=dict(identifier=f'geometry.ua_bma.{family}.{layer}',texture_width=64,texture_height=64,
              visible_bounds_width=6,visible_bounds_height=4,visible_bounds_offset=[0,1.5,0])
    return dict(description=desc,bones=list(bones.values()))

def bake(pack,data):
    assert set(data['bindings'])==set(FAMILIES)
    out={}
    for key,kind,version in [('animations','animations','1.8.0'),('controllers','animation_controllers','1.10.0')]:
        out[f'{kind}/ua_bma.{kind}.json']=dump({'format_version':version,kind:{scoped(k):v for k,v in data[key].items()}})
    for family in FAMILIES:
        models=[]
        for layer in ('default','glow'):
            if family=='zombie_villager':
                if layer=='glow': continue
                skin=None
            else:
                stock=json.loads(pack.read(f'models/entity/ua_{family}.geo.json'))
                skin=stock[f'geometry.ua_tzp.{family}.{layer}']
            models.append(rig(data,family,skin,layer))
        out[f'models/entity/ua_bma_{family}.geo.json']=dump({'format_version':'1.12.0','minecraft:geometry':models})
    for key,path in STOCK.items():
        family='zombie_villager' if key=='legacy' else key
        binding=data['bindings'][family]
        client=json.loads(pack.read(path))
        desc=client['minecraft:client_entity']['description']
        desc['animations']={k:scoped(v) for k,v in binding['animations'].items()}
        scripts=desc['scripts']
        scripts['animate']=binding['animate']
        scripts['pre_animation'].append(binding['attack'])
        for layer in desc['geometry']:
            desc['geometry'][layer]=f'geometry.ua_bma.{family}.{layer}'
        if family!='zombie_villager':
            # The elbow joints render separately. Hide the lower arm in both
            # the base and emissive passes for a missing-arm skin.
            rc=json.loads(pack.read('render_controllers/ua_'+family+'.json'))
            active={}
            for name,entry in rc['render_controllers'].items():
                entry.setdefault('part_visibility',[]).extend([{'elbow':'v.ua_left'},{'elbow2':'v.ua_right'}])
                active[name.replace('.ua.','.ua_bma.')]=entry
            rc['render_controllers']=active
            out['render_controllers/ua_bma_'+family+'.json']=dump(rc)
            desc['render_controllers']=json.loads(json.dumps(desc['render_controllers']).replace('.ua.','.ua_bma.'))
        out[path]=dump(client)
    return out

def validate(pack,data,out):
    def keys(rows):
        return {s if isinstance(s,str) else next(iter(s)) for s in rows}
    animations=json.loads(out['animations/ua_bma.animations.json'])['animations']
    controllers=json.loads(out['animation_controllers/ua_bma.animation_controllers.json'])['animation_controllers']
    assert all(k.startswith(('animation.ua_bma.','controller.animation.ua_bma.')) for k in (*animations,*controllers))
    used=set()
    for key,path in STOCK.items():
        family='zombie_villager' if key=='legacy' else key
        spec=json.loads(out[path])['minecraft:client_entity']['description']
        original=json.loads(pack.read(path))['minecraft:client_entity']['description']
        assert json.loads(json.dumps(spec['render_controllers']).replace('.ua_bma.','.ua.'))==original['render_controllers']
        for field in ('identifier','textures','materials'):
            assert spec[field]==original[field]
        if family!='zombie_villager':
            passes=json.loads(out['render_controllers/ua_bma_'+family+'.json'])['render_controllers']
            assert keys(spec['render_controllers'])==set(passes)
            for render in passes.values():
                visibility={k:v for entry in render['part_visibility'] for k,v in entry.items()}
                assert visibility['elbow']==visibility['leftArm*']=='v.ua_left'
                assert visibility['elbow2']==visibility['rightArm*']=='v.ua_right'
        aliases=spec['animations']
        assert keys(spec['scripts']['animate'])<=aliases.keys()
        models=json.loads(out[f'models/entity/ua_bma_{family}.geo.json'])['minecraft:geometry']
        assert {m['description']['identifier'] for m in models}==set(spec['geometry'].values())
        for model in models:
            bones={b['name']:b for b in model['bones']}
            assert len(bones)==len(model['bones'])
            assert all(b.get('parent') in bones or 'parent' not in b for b in bones.values())
            for b in bones.values():
                for box in b.get('cubes',[]):
                    x,y,z=box['size']
                    u,v=box['uv']
                    assert min(u,v)>=0 and u+2*x+2*z<=64 and v+y+z<=64
            for ref in aliases.values():
                used.add(ref)
                if ref in SHARED: continue
                if ref in controllers:
                    states=controllers[ref]['states']
                    assert controllers[ref].get('initial_state','default') in states
                    for state in states.values():
                        assert keys(state.get('animations',[]))<=aliases.keys()
                        assert keys(state.get('transitions',[]))<=states.keys()
                else:
                    assert set(animations[ref].get('bones',{}))<=bones.keys(),(family,ref)
            if model['description']['identifier'].endswith('.default'):
                for part in ('head','leftArm','rightArm','elbow','elbow2','leftLeg','rightLeg','knee','knee2'):
                    assert bones[part]['cubes']
                assert bones['rightItem']['parent']=='elbow2' and bones['leftItem']['parent']=='elbow'
    assert used-SHARED==set(animations)|set(controllers)
    return len(animations),len(controllers)

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('--import-pack',type=Path)
    cli.add_argument('--compare',type=Path)
    args=cli.parse_args()
    data=extract(args.import_pack) if args.import_pack else json.loads(SOURCE.read_bytes())
    if args.compare: assert data==extract(args.compare)
    with ZipFile(PACK) as pack:
        print('Verified animation clips and controllers',validate(pack,data,bake(pack,data)))
    if args.import_pack: SOURCE.write_bytes(dump(data))
