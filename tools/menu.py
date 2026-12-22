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
        opt['description']='Requires a game restart.'
    if key=='tissouTextures':
        opt.update(label='Enable Tissou textures',description='Requires restart. Use Vanilla Skins overrides this switch.')
    if key=='emissiveEyes':
        opt.update(label='Original emissive masks',description='Requires restart. Uses only the supplied glowing pixels.')
    if key=='vanillaSkins':
        opt.update(label='Use Vanilla Skins, Animations & Sounds',description='Turns off Tissou skins, Better Mob Animations and Tissou voices together. Rejoin to rebuild resources. Restart if cached. Horde warnings and blood stay enabled.')
    if key=='hordeSound':
        opt.update(description='Play a warning on the first spawn of each wave. Uses the original Undead Nights sound.')
    if key=='hordeVolumePercent':
        opt.update(description='120 sends 1.2 times the original sound volume. Applies live.')
    if key=='volumePercent':
        opt.update(label='Tissou voice volume percent',description='Applies to the Tissou voices on reload. Horde warnings have separate volume.')
    if key=='independentSpawning':
        opt.update(label='Spawn independently of doMobSpawning',description='Allow mod encounters and hordes without editing the world rule. Peaceful and population caps still apply.')
    if key=='overworldHostileFilter':
        opt.update(label='Overworld hostile filter',description='Only zombies, zombie villagers, husks, drowned, frostbite, illagers and ravagers may spawn as hostiles. Leaves existing mobs and other dimensions alone.')
    spawn_labels={
        'minSpawn': ('Minimum horde spawn distance', 'Blocks from every player for surface hordes. Default 70.'),
        'maxSpawn': ('Maximum horde spawn distance', 'Surface hordes require loaded terrain in this range. Default 75 blocks.'),
        'caveSpawnDistance': ('Cave spawn distance', 'Horizontal distance in blocks for underground hordes. Default 50.'),
        'activeCap': ('Maximum active horde mobs', 'Total loaded horde members across players. Default 80. Large values can reduce performance.'),
        'playerCap': ('Horde limit per player', 'Additional personal limit within the global cap. Default 2048.'),
        'ordinaryMinSpawn': ('Minimum ordinary spawn distance', 'Blocks from players for mod encounters, including Day 0. Default 32.'),
        'ordinaryMaxSpawn': ('Maximum ordinary spawn distance', 'Maximum horizontal range for ordinary encounters. Default 48 blocks.'),
    }
    if key in spawn_labels:
        opt.update(label=spawn_labels[key][0],description=spawn_labels[key][1])
    if key=='firstDay':
        opt.update(label='First scheduled Undead Night',description='Random hordes roll separately starting on Day 0.')
    if key=='daytimeLocalMinimum':
        opt.update(description='Daytime target for nearby ordinary zombies. Zero uses only the regular rate. Respects the population cap and Peaceful.')
    if key=='daytimeRefillSeconds':
        opt.update(description='Minimum time after a successful encounter before filling a daytime shortage. Regular rolls continue.')
    if key=='randomizeEncounters':
        opt.update(description='After the first encounter, roll once per eligible second using the configured rate. Off uses regular intervals.')
    if key=='randomGainPoints':
        opt.update(description='Percentage points added to each nonzero random horde chance with progression. Capped at 100%.')
    if key=='randomProgressDays':
        opt.update(description='Days to reach the full random horde chance increase.')
    if key=='awarenessEndPercent':
        opt.update(description='Final hearing, scent and ordinary vision scale. Crouch contact range stays fixed.')
    if key=='preventSleep':
        opt.update(description='Block beds on scheduled Undead Nights through dawn, including after the last wave. Random hordes allow sleep.')
    if key=='standingSight':
        opt.update(description='Ordinary zombie range for an exposed, stationary player. Movement extends it up to Sight radius.')
    if key=='applyPreset':
        opt=dict(key=key,label='Apply budget preset',choices=[
            dict(value=i,label=v) for i,v in enumerate(['Custom','Maximum performance','Balanced','High quality','Extreme horde'])],
            description='Applies the selected budgets once. Reopen the menu to see and edit the values.')
    if key=='demolitionAmmo':
        opt.update(label='TNT per demolition zombie',description='Zero supplies unlimited throws. Applies at first equipment.')
    if key=='demolitionTerrain':
        opt.update(description='Allow TNT terrain damage when mobGriefing and TNT explosions are enabled.')
    if key=='hordeBlockBreaking':
        opt.update(label='Horde Block Breaking',description='Allow hand mining from the configured day. Off remains off after the unlock and after restarts. Requires mobGriefing. TNT is separate.')
    if key=='blockBreakingDay':
        opt.update(label='Hand mining start day',description='Day 30 by default. Zero starts immediately when Horde Block Breaking is on.')
    if key=='removeBabyUndead':
        opt.update(label='Remove baby undead',description='Removes baby zombies, drowned, husks and frostbites in the Overworld. Removed mobs cannot be restored.')
    if key=='animationMode':
        opt=dict(key=key,label='Zombie animations (restart game)',choices=[
            dict(value=i,label=v) for i,v in enumerate(['Automatic external bridge','Better Mob Animations (bundled)','Vanilla motions + Tissou','Actions & Stuff 1.13','Texture only'])],
            description='Bundled uses the four undead families only. Automatic tries the equipped pack. Actions & Stuff needs its original pack. Texture only replaces static textures.')
    if key in ('breakDoors','breakGlass'):
        opt['description']='Uses the dedicated breach timer for these blocks once hand mining is active. No land-claim integration.'
    if key=='publishSkinId':
        opt['description']='Host publishes a stable skin number if the zombie supports it. Restart to change. Without it appearances are client-local.'
    if key=='daylightBurning':
        opt['description']='When off, tracked vanilla zombies lose their daylight ignition component.'
    groups.setdefault(section, []).append(opt)
adapter = {'icon':'icon.png','config': {'files': [dict(path='config/config.json', title='Host settings',
    sections=[dict(title=k, options=v) for k,v in groups.items()])]}}
out = root/'build/menu'
out.mkdir(parents=True,exist_ok=True)
for path, data in [('modmenu.json',adapter), ('config.json',defaults)]:
    (out/path).write_text(json.dumps(data, indent=2)+'\n')
