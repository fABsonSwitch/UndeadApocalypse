"""Local-only Actions & Stuff 1.13 bridge. Never run for a public build."""
import copy
from tissou import dump, json, entity_path


def bridge(personal, standalone, z):
    models = json.loads(personal.read('models/entity/464e86f5.json'))['minecraft:geometry']
    for family, original in [('zombie','dup'),('husk','dse')]:
        spec=json.loads(personal.read('entity/'+original+'.json'))['minecraft:client_entity']['description']
        client=json.loads(standalone.read(entity_path(family)))
        out=client['minecraft:client_entity']['description']
        assert spec['identifier']==out['identifier']
        model=next(g for g in models if g['description']['identifier']==spec['geometry']['default'])
        desc=model['description']
        assert (desc['texture_width'],desc['texture_height'])==(64,32)
        for key in ['animations','scripts','sound_effects','particle_effects']:
            if key in spec:
                if key=='scripts':
                    for stage in ['initialize','pre_animation']:
                        spec[key].setdefault(stage,[]).extend(s for s in out[key][stage] if 'v.ua_' in s)
                out[key]=spec[key]
        # Only the installed pack supplies the animations. Expand its private rig
        # to the same UV grid and use the same render passes and controller IDs.
        out['materials']={**spec['materials'],**out['materials']}
        out['textures']={**spec['textures'],**out['textures']}
        out['geometry']={**spec['geometry'],**out['geometry']}
        rigs=[]
        for key in ['default','glow']:
            rig=copy.deepcopy(model)
            out['geometry'][key]='geometry.ua_tzp.bridge.'+family+'.'+key
            rig['description'].update(identifier=out['geometry'][key],texture_height=64)
            for bone in rig['bones']:
                if bone['name']=='head8dgo':
                    bone.pop('cubes',None)
                name=bone['name'].lower()
                uv={'body':[16,32],'head':[32,0],'leftarm':[40,32],'rightarm':[40,32],
                    'leftleg':[0,32],'rightleg':[0,32]}.get(name)
                if uv:
                    cube=copy.deepcopy(bone['cubes'][0])
                    cube.update(uv=uv,inflate=.5 if name=='head' else .25)
                    bone['cubes'].append(cube)
                if key=='glow':
                    for cube in bone.get('cubes',[]):
                        cube['inflate']=cube.get('inflate',0)+.018
            rigs.append(rig)
        z.writestr('library/'+family+'.actions.template',dump(client))
        z.writestr('resource_packs/ua_visuals/models/entity/ua_bridge_'+family+'.geo.json',
                   dump({'format_version':'1.12.0','minecraft:geometry':rigs}))
