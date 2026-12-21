# Undead Apocalypse gameplay checklist

Use a disposable Overworld with commands enabled, Normal difficulty, open terrain and a Survival player. Use the personal package for the original scream and blood image. Leave vanilla zombies enabled. Record the version in BUILD.json and note any other active packs. These are intended results for manual verification. The automated tests do not operate Minecraft.

## Start here

- [ ] Launch the TACZ Instance. Check that the mod loads once, the original icon appears and ModMenuBE shows **Use Vanilla Skins** off with **Enable Tissou Textures** on. Run the [visual checks](TISSOU.md) first. Check player skin and first-person hands while aiming a TACZ gun.
- [ ] Run `/difficulty normal`, `/gamemode survival`, `/undead help`, `/undead status` and `/undead animation status`. Expect the host and standard Tissou mode to respond without an error.
- [ ] In a fresh world run `/undead next`. Expect Day 10 at tick 13000 in chat with stock settings. `/undead day 10` only overrides profile progression, so it does not move the calendar.
- [ ] On a broad dry solid floor run `/undead test blood`, then `/undead blood status`. Expect a stationary, flat splatter, one mark and one injury scent. Walk around it and change camera angle. It should stay fixed on the floor. Narrow supports can produce a smaller mark.
- [ ] Run `/undead blood cleanup`. After about a second the particle should be gone. Take a real hit with `/damage @s 2`. Check visible health loss, a new mark and its scent at the hit site. Move several blocks before the next hit. Blocked damage without health loss should leave no new mark. Stay below six hearts for 30 seconds to check repeat bleeding. Default lifetime is 600 simulation ticks on dry ground. Check rain and floor removal as well.
- [ ] Run `/undead test sound` and `/undead test announcement random` separately. Each plays once. Turn off Tissou voices, restart, and repeat. The private horde scream should still play.

## Ordinary zombies and awareness

- [ ] At noon in open sun, summon an adult with `/summon zombie ~ ~ ~12`. Repeat using an egg. Check visible body, arms and legs, animations, equipment and no new sunlight ignition. Repeat with `/summon husk ~ ~ ~12` and `/summon drowned ~ ~ ~12`. Check ordinary fire still hurts. Reload the world.
- [ ] Check that baby undead are filtered by default. Temporarily switch off Remove baby undead, run `/undead reload`, and check newly spawned babies. Switch it back on. Check unrelated babies remain.
- [ ] At 12 blocks stand exposed and still. Expect pursuit. Compare crouching and walking, then break sight around a corner. Expect investigation of the last observed position and eventual disengagement. A player hidden before spawning should not be visually targeted through a wall.
- [ ] Hide behind a barrier with a walkable route. Test walking, sprinting, jumping and landing separately. Compare `/undead test footsteps`, `/undead test sprinting`, `/undead test jumping`, `/undead test crouch` and `/undead test wool` after each action. Allow previous signals to expire. Compare wool and stone. Crouching and wool suppress movement cues. They should not silence a shot.
- [ ] Place and break wool and stone, open a door and chest, place a torch, hit a mob. Inspect `/undead test mining`, `/undead test light`, `/undead test group` and `/undead awareness radii`. Verify turning and travel to the sound or light.
- [ ] With a fresh isolated zombie out of sight, run `/undead test scent` and sneak away on wool. Repeat with real blood and then a TACZ pistol, from different positions. Compare holding, shooting, suppressed fire, impacts and automatic fire. Use `/undead test gunfire`, `/undead test suppressed`, `/undead performance status` and `/undead status`. Verify arrival at the original site. Signal counts or path acceptance alone do not establish successful pursuit.

## Horde delivery and movement

- [ ] On Day 10 before dusk, run `/undead night` then `/undead stop` and `/undead clear`. Check `/undead next` still reports Day 10. A manual night started inside the due night window counts for that night.
- [ ] Shortly before dusk on an ordinary day, run `/undead horde` and check the event can cross dusk. Stop and check for an immediate random relaunch. The scheduled Day 10 night takes priority over manual delivery.
- [ ] Run `/undead horde`. Expect one red announcement and one scream on first successful delivery. Use `/undead status` to compare attempts, successful spawns and managed members. Check floors, player separation, leaves, water and roof edges. The single wave returns to idle on delivery.
- [ ] Run `/undead clear`. Only loaded managed zombies should disappear. Run `/undead night` or `/undead start` and check the three stock waves, separated by 600 ticks after delivery. Use `/undead test sleep` while active and `/undead test persistence` before quitting mid-wave. Rejoin. Check live counts and no duplicate initial scream.
- [ ] During a second night run `/undead stop` then `/undead clear`. Expect no further waves and no loss of unrelated mobs. The aliases `/randomhorde` and `/undeadnight` should use the same launch rules.
- [ ] In a separate fresh test save run `/time set 0`, then `/time add 253000`. With default rules, verify Day 10, one scheduled event and `/undead next` reporting Day 20. Sleep past a later window or change time backwards. Look for duplicates.
- [ ] Stand on two- and three-block walls, then 3-, 5- and 10-block pillars. Run `/undead test stacking` or `/undead test climbing`. Check gathering, contact-assisted ascent, headroom, no launches, no climbing on flat ground and no sustained lift without support. Move across the platform and compare a narrow entrance. Check `/undead performance status` for supported climbs.
- [ ] Run `/undead test speed`, then `/undead speed inspect` near a test member. The result should include a numeric horde multiplier. Check the applied multiplier across reloads. With dynamic scaling enabled and a positive configured gain, compare newly spawned mobs after an interval at tick 11500. Existing mobs should retain the original bonus. Restore settings afterwards.
- [ ] Run `/undead performance cleanup` between controlled scenarios. It removes loaded tagged test actors and cancels pending test spawns.

## Destructive checks only in a disposable save

- [ ] Run `/undead day 30`, `/gamerule tntexplodes true`, `/gamerule mobgriefing false`, then `/undead test demolition`. Approach within 3–4 blocks with clear sight. Expect a primed TNT throw, audible fuse and decreasing ammo in `/undead demolition status`. Damage to actors is possible even with terrain protection. Test blocked sight, cooldown and empty ammo.
- [ ] Repeat with `/gamerule mobgriefing true` and demolition terrain enabled, well away from anything valuable. Check explosion, terrain, fire detonation and no repeated detonation. Use `/undead performance cleanup`. Already primed TNT can still explode.
- [ ] Temporarily enable Horde block breaking, run `/undead reload`, then `/undead test breaking`. Block the approach with dirt, stone, then deepslate bricks. Check tiers 1, 2 and 3 respectively, progressive cracks, drops and cancellation after leaving range. Verify chests, bedrock, disabled griefing and non-horde zombies remain protected. Repeat around pointed dripstone.
- [ ] Restore defaults and prior gamerules. Run `/undead day reset`, `/undead performance cleanup`, `/undead blood cleanup`, `/undead stop` if active, and `/undead clear`.

## Performance and multiplayer

- [ ] Run `/undead test performance 24` then `/undead performance status`. Check a larger count within the configured cap after cleanup. Look for stalls, leaks, stuck test IDs, repeated sounds and crashes on exit or rejoin.
- [ ] Have a second player join with matching resources. Use `/undead test multiplayer`. Verify independent bleeding, both hearing each event once, target changes, cap sharing and clean disconnect/reconnect. Check that a non-operator cannot start, clear or alter a horde.
