# v1.0.1 regression checks

Automated tests cover shared ordinary and horde distances, wave grouping, cliff and multiplayer exclusions, fixed cave radii, negative coordinates, upgraded settings, and 2,048-member checkpoint round trips. A test harness registers the packaged settings with the ModMenuBE C interface and resets all 93 sliders through the button callback. It checks linked distance endpoints and retained toggle and animation choices. Gameplay checks remain open for spawn distribution, long-range pursuit and the rendered settings screen.

## v1.0.0 baseline

The release retains the gameplay and resources of dev.23. In-game checks on dev.23 confirmed zombie villager appearance and motion, TNT wall damage, the night warning and blocked sleep. The combined vanilla switch and voice playback, Day 30 hand mining and the manual off setting were inconclusive. Multiplayer remains unverified.

## Changes tested in dev.23

In dev.21, the player confirmed daytime spawning, blood and gunfire investigation, and hand mining. TNT failed at the wall and skins did not animate together.

| Area | Change and check |
| --- | --- |
| Zombie villagers | Both Bedrock IDs pass the Overworld filter at spawn and on recheck. Their biome and job data select Tissou clothing. The audio pack assigns three calls, two hurt clips, two death clips and five footsteps to each ID. Check the vanilla switch removes the event mapping too. |
| Motion | Build only the four undead families from Better Mob Animations. Check all 41 clips, six controllers, aliases, bone names, item parents and atlas bounds. Switch the generated resources to vanilla and back, including both zombie villager definitions. An equipped external pack can still supply its own appearance in vanilla mode. |
| TNT | The dev.21 log reported a missing ExplodeComponent. Native primed TNT now has a separate path when terrain and world rules allow it. Check the targeted wall after the fuse. A primed count alone cannot tell whether the wall broke. |
| Mining | The default start is Day 30. Check the boundary on Days 29 and 30. Turning off Horde Block Breaking still prevents hand mining on subsequent days. |
| Night messages | Show the original sunset text at dusk or on the first delivered night wave if the warning was missed. Check a manual night, skipped dusk and a blocked bed. A single bed click should produce one denial. |

## Earlier checks from dev.21

The dev.20 test log showed Bedrock sending three enabled game rules while the mod reported each disabled. Daytime attempts, TNT priming and successful breaches were all zero. Gunshot decisions alone did not establish movement.

| Area | Change and check |
| --- | --- |
| Spawns | The mod's independent spawning switch defaults on. The first encounter starts with credit, then nearby shortages and normal rolls apply. Peaceful, configuration, eligible Overworld players, loaded terrain and caps remain required. The spawn status distinguishes ordinary, forced and rejected attempts. |
| Overworld filter | Allow zombies, zombie villagers, drowned, husks, frostbite, illagers and ravagers in the current build. The filter leaves other dimensions and existing mobs alone. Custom hostiles must use Bedrock's Monster category to be detected. |
| Calendar | A separate draw starts at tick 1,000 each day, including Day 0. Default probability grows from 15% to 30% over 100 days. Non-scheduled nights get another draw. Scheduled nights start on Day 10 by default. A manual event reserves its current window. |
| Damage | Read named Boolean entries from the host. Unknown rules block damage. Mob griefing gates mining and terrain damage. TNT explosions must be enabled to prime charges. A stalled miner keeps checking its obstruction. Hand mining uses tier 1 by default, so test dirt before stone. |
| Investigation | Gunfire and blood take precedence over low-priority sounds. Stalled paths try shorter lateral goals. Movement counts once after gaining a block on the remembered location. Arrivals count within squared distance 2. Seeing the player can supersede a cue. |
| Appearance | Automatic mode checks the active pack stack by entity identifier, including nonstandard file names. It merges motion aliases and scripts while preserving Tissou renders, masks and geometry. Actions & Stuff has adapted zombie and husk rigs. Custom bones without equivalents may not animate. |
| Packaging | Windows client and server use different SDK targets and a common resource set. Build checks reject missing bridges, mismatched DLLs, source discrepancies and inconsistent platform metadata. The server helper can be exercised on a temporary directory with a dummy level.dat. |

## Evidence limits

Portable tests cover the decision logic, deterministic simulations, settings, checkpoint restoration, resource switching and binding merges. Package checks cover 1,787 registered slots, texture mappings, the bundled audio and blood mark. A compile or an accepted path does not confirm a visible result in Bedrock. Motion under Smooth Moves and Prizma, shader output and multiplayer resource delivery still require separate live checks.
