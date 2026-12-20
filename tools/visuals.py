"""Generate opt-in zombie-only Bedrock resources using original motion and geometry.
Automatic mode omits the entire client-entity override. All image files remain unchanged.
"""
import json
from pathlib import Path
import re
import shutil
from import_tzp import save

def geometry():
    bones=[]
    def bone(name,pivot,parent=None,origin=None,size=None,uv=None,**extra):
        b=dict(name=name,pivot=pivot)
        if parent:
            b['parent']=parent
        if origin:
            b['cubes']=[dict(origin=origin,size=size,uv=uv,**extra)]
        bones.append(b)
    bone('root',[0,0,0])
    bone('waist',[0,12,0],'root')
    bone('body',[0,12,0],'waist',[-4,12,-2],[8,12,4],[16,16])
    bone('head',[0,24,0],'body',[-4,24,-4],[8,8,8],[0,0])
    bone('hat',[0,24,0],'head',[-4,24,-4],[8,8,8],[32,0],inflate=.45)
    for side,sign in [('left',1),('right',-1)]:
        bone(side+'Arm',[5*sign,22,0],'body',[6*sign-2,12,-2],[4,12,4],[40,16],mirror=sign>0)
        bone(side+'Item',[6*sign,15,0],side+'Arm')
        bone(side+'Leg',[2*sign,12,0],'root',[2*sign-2,0,-2],[4,12,4],[0,16],mirror=sign>0)
    return {'format_version':'1.12.0','minecraft:geometry':[dict(description=dict(
        identifier='geometry.ua.zombie',texture_width=64,texture_height=64,
        visible_bounds_width=3,visible_bounds_height=3,visible_bounds_offset=[0,1.5,0]),bones=bones)]}

def motion():
    clips={}
    def layer(name,weight,rotations,translation=None):
        bones={k:dict(rotation=v) for k,v in rotations.items()}
        if translation:
            bones.setdefault('root',{})['position']=translation
        clips['animation.ua.'+name]=dict(loop=True,blend_weight=weight,bones=bones)
    phase='(query.modified_distance_moved * 38.0)'
    alive='(1.0 - variable.ua_fall)'
    water='query.is_in_water'
    climb='variable.ua_climb'
    gait='math.clamp(query.ground_speed * 1.5, 0.0, 1.0)'
    run='math.clamp((query.ground_speed - 2.6) * 0.8, 0.0, 1.0)'
    layer('idle',alive,{
        'body':['6 + 1.4 * math.sin(query.life_time * 93)',0,'1.5 * math.sin(query.life_time * 63)'],
        'head':['query.target_x_rotation - 6','query.target_y_rotation',-5],
        'rightArm':['-84 + 4 * math.sin(query.life_time * 99)',-6,4],
        'leftArm':['-75 + 5 * math.sin(query.life_time * 83)',7,-3]})
    for name,amp,lean,weight in [('walk',31,3,'(1 - '+run+')'),('run',49,13,run)]:
        swing=f'{amp} * math.sin{phase}'
        layer(name,f'{alive} * (1 - {water}) * (1 - {climb}) * {gait} * {weight}',{
            'rightLeg':[swing,0,0],'leftLeg':['-'+swing,0,0],
            'body':[lean,'6 * math.cos'+phase,0],
            'rightArm':['-0.28 * '+swing,0,0],'leftArm':['0.32 * '+swing,0,0]},
            [0,'0.65 * math.abs(math.sin'+phase+')',0])
    layer('attack',alive+' * math.sin(180 * (variable.attack_time ?? 0.0))',{
        'body':[12,-17,0],'rightArm':[-38,15,0],'leftArm':[-25,8,0]},[0,-.45,-1.2])
    layer('swim',alive+' * '+water,{
        'waist':[35,0,0],'head':[-28,0,0],
        'rightArm':['-32 + 35 * math.sin(query.life_time * 275)',0,30],
        'leftArm':['-32 - 35 * math.sin(query.life_time * 275)',0,-30],
        'rightLeg':['24 * math.cos(query.life_time * 275)',0,0],
        'leftLeg':['-24 * math.cos(query.life_time * 275)',0,0]})
    layer('climb',alive+' * '+climb,{
        'rightArm':['-48 + 32 * math.sin(query.life_time * 260)',0,0],
        'leftArm':['-48 - 32 * math.sin(query.life_time * 260)',0,0],
        'rightLeg':['-26 - 24 * math.sin(query.life_time * 260)',0,0],
        'leftLeg':['-26 + 24 * math.sin(query.life_time * 260)',0,0]})
    layer('breach',alive+' * (query.mark_variant == 31701)',{
        'rightArm':['-24 + 51 * math.cos(query.life_time * 430)',0,10],
        'body':['6 * math.sin(query.life_time * 430)',-8,0]})
    layer('hurt',alive+' * math.clamp(query.hurt_time / 8, 0, 1)',{
        'waist':[-13,8,0],'head':[-20,0,7],'rightArm':[12,0,0]})
    layer('death','variable.ua_fall * variable.ua_fall',{
        'root':[0,0,89],'body':[8,0,0],'head':[13,12,0]},[0,4,0])
    return dict(format_version='1.8.0',animations=clips)

def slot(row):
    path=row['source']
    n=re.search(r'/zombie/zombie(\d*)\.png$',path)[1]
    if n:
        return int(n)
    return 1632 if '/optifine/' in path else 1633

def encode_emission(base,mask,destination):
    # Bedrock entity_emissive_alpha uses partially transparent pixels for emission.
    # Preserve the body, cutouts and UV padding, and change only source mask pixels.
    from PIL import Image
    with Image.open(base) as source, Image.open(mask) as eyes:
        pixels=source.convert('RGBA')
        glow=eyes.convert('RGBA')
        if pixels.size != glow.size:
            raise ValueError('Mismatched base and eye dimensions')
        for y in range(glow.height):
            for x in range(glow.width):
                r,g,b,a=glow.getpixel((x,y))
                if a:
                    pixels.putpixel((x,y),(r,g,b,max(32,255-round(223*a/255))))
        pixels.save(destination)

def compact_variants(stage,root,description):
    rows=json.loads((stage/'catalog.json').read_text())
    controllers={}
    models={'zombie':'geometry.zombie.v1.8','husk':'geometry.zombie.husk.v1.8',
            'drowned':'geometry.zombie.drowned.v1.16'}
    for kind in ('base','lit'):
        table='Array.ua_small_'+kind
        controllers['controller.render.ua.compact.'+kind]=dict(
            geometry='Geometry.default',materials=[{'*':'Material.default' if kind=='base' else 'Material.lit'}],
            arrays=dict(textures={table:['Texture.'+kind+str(i) for i in range(16)]}),
            textures=[table+'[math.clamp(math.floor(v.ua_choice ?? 0), 0, 15)]'])
    save(root/'render_controllers/ua.compact.json',dict(format_version='1.8.0',render_controllers=controllers))
    for mob in ('zombie','husk','drowned'):
        pool=[r for r in rows if '/zombie/'+mob in r['source'] and r['size']==64 and r['mask']
              and r['rightArmPixels'] and r['emissiveRGBA']]
        def rank(row):
            eyes=row['emissiveRGBA']
            paired=any(p[0]<12 for p in eyes) and any(p[0]>=12 for p in eyes)
            return (not paired, abs(len(eyes)-4), -min(min(p[2:5]) for p in eyes), row['source'])
        candidates=sorted(pool,key=rank)[:16]
        if len(candidates)!=16:
            raise ValueError('Incomplete compact catalogue for '+mob)
        textures={}
        for i,row in enumerate(candidates):
            folder=stage/'skins'/row['id']
            prefix='textures/ua/compact/'+mob+'_'
            textures['base'+str(i)]=prefix+'base'+str(i)
            textures['lit'+str(i)]=prefix+'lit'+str(i)
            target=root/(prefix+'base'+str(i)+'.png')
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(folder/'base.png',target)
            shutil.copyfile(folder/'emissive.png',root/(prefix+'glow'+str(i)+'.png'))
            encode_emission(folder/'base.png',folder/'emissive.png',root/(prefix+'lit'+str(i)+'.png'))
        textures['default']=textures['base0']
        spec=dict(description,identifier='minecraft:'+mob,textures=textures,
                  geometry={'default':models[mob]},materials={'default':mob,'lit':'entity_emissive_alpha'},
                  render_controllers=['controller.render.ua.compact.lit'])
        spec['scripts']=dict(description['scripts'],initialize=[
            'v.ua_choice = math.random_integer(0, 15);'])
        spec['scripts']['pre_animation']=[*description['scripts']['pre_animation'],
            'v.ua_choice = q.skin_id > 0 ? math.mod(q.skin_id, 16) : v.ua_choice;']
        save(root/(mob+'.compact.template'),{'format_version':'1.10.0','minecraft:client_entity':{'description':spec}})

def generate(stage,root,emissive=True):
    rows=[r for r in json.loads((stage/'catalog.json').read_text()) if '/zombie/zombie' in r['source']]
    rows.sort(key=slot)
    if [slot(r) for r in rows]!=list(range(1,1634)):
        raise ValueError('This adapter expects the exact 2.7 skin catalogue')
    if any(r['leftArmPixels'] for r in rows):
        raise ValueError('Independent left-arm UVs require a different geometry')
    # Standard texture paths leave models, controllers and animations to the active pack.
    from PIL import Image
    standard=root/'textures/entity/zombie'
    standard.mkdir(parents=True,exist_ok=True)
    for row in json.loads((stage/'catalog.json').read_text()):
        if not row['source'].startswith('assets/minecraft/textures/entity/zombie/'):
            continue
        name=Path(row['source']).stem
        if name not in ('zombie','drowned','husk'):
            continue
        skin=stage/'skins'/row['id']
        shutil.copyfile(skin/'base.png',standard/(name+'.png'))
        if row['mask']:
            with Image.open(skin/'emissive.png') as mask:
                rgba=mask.convert('RGBA')
                mer=Image.new('RGB',rgba.size,(0,0,255))
                mer.paste((0,255,255),(0,0,*rgba.size),rgba.getchannel('A'))
                mer.save(standard/(name+'_mer.png'))
            save(standard/(name+'.texture_set.json'),{
                'format_version':'1.16.100',
                'minecraft:texture_set':{'color':name,'metalness_emissive_roughness':name+'_mer'}})
    dest=root/'textures/ua'
    dest.mkdir(exist_ok=True,parents=True)
    textures={};controllers={};materials={}
    for kind,source,material in [('base','base','entity_alphatest'),
                                 ('lit','emissive','entity_emissive_alpha')]:
        if kind=='lit' and not emissive:
            continue
        array=[]
        for row in rows:
            name=kind+str(slot(row))
            folder=stage/'skins'/row['id']
            if kind=='lit':
                shutil.copyfile(folder/'emissive.png',dest/('glow'+str(slot(row))+'.png'))
                encode_emission(folder/'base.png',folder/'emissive.png',dest/(name+'.png'))
            else:
                shutil.copyfile(folder/(source+'.png'),dest/(name+'.png'))
            textures[name]='textures/ua/'+name
            array.append('Texture.'+name)
        # Slot zero uses the archive's unnumbered base, including its exact eye mask.
        array.insert(0,array[-1])
        materials[kind]=material
        controllers['controller.render.ua.'+kind]=dict(
            arrays=dict(textures={'Array.ua_'+kind:array}),
            geometry='Geometry.default',materials=[{'*':'Material.'+kind}],
            textures=['Array.ua_'+kind+'[math.clamp(query.skin_id > 0 ? query.skin_id : query.variant, 0, 1633)]'])
    animations=motion()
    aliases={k.rsplit('.',1)[1]:k for k in animations['animations']}
    # Bedrock chooses the compatible client definition with the highest
    # min_engine_version. The pack header alone does not set that version.
    desc=dict(identifier='minecraft:zombie',min_engine_version='1.26.60',geometry=dict(default='geometry.ua.zombie'),
              materials=materials,textures=textures,animations=aliases,enable_attachables=True,
              scripts=dict(animate=list(aliases),scale='query.is_baby ? 0.5 : 1.0',
                           pre_animation=[
                               'v.ua_fall = q.is_alive ? 0.0 : math.min(1.0, (v.ua_fall ?? 0.0) + 1.43 * q.delta_time);',
                               'v.ua_climb = (!q.is_on_ground && !q.is_in_water && q.vertical_speed > 0.0) ? math.clamp(q.vertical_speed / 2.0, 0.0, 1.0) : 0.0;']),
              render_controllers=['controller.render.ua.lit' if emissive else 'controller.render.ua.base'])
    save(root/'entity/zombie.entity.json',{'format_version':'1.10.0','minecraft:client_entity':{'description':desc}})
    desc['animations']={'stride':'animation.humanoid.move','look':'animation.humanoid.look_at_target.default',
        'strike':'animation.zombie.attack_bare_hand','swim':'animation.zombie.swimming'}
    desc['scripts'].update(pre_animation=['v.tcos0 = 57.3 * q.modified_move_speed * math.cos(38.17 * q.modified_distance_moved);'],
        animate=['look',{'stride':'!q.is_in_water'},{'strike':'!q.is_in_water'},{'swim':'q.is_in_water'}])
    compact_variants(stage,root,desc)
    save(root/'vanilla.template',{'format_version':'1.10.0','minecraft:client_entity':{'description':desc}})
    save(root/'animations/ua.animation.json',animations)
    save(root/'models/entity/ua.geo.json',geometry())
    save(root/'render_controllers/ua.render_controllers.json',dict(format_version='1.8.0',render_controllers=controllers))
    save(root/'manifest.json',dict(format_version=2,header=dict(name='Undead Apocalypse Bundled',
        description='Private zombie appearance and animation adapter',uuid='e73219a7-2b3b-45b0-8e4f-7ff851655299',
        version=[0,1,7],min_engine_version=[1,26,60]),modules=[
        dict(type='resources',uuid='381edc4e-82cf-4fb7-a370-a85f0e836d91',version=[0,1,7])]))
