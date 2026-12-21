# Dev.21 regression checks

The dev.20 test log showed Bedrock sending three enabled game rules while the mod reported each disabled. Daytime attempts, TNT priming and successful breaches were all zero. Gunshot decisions alone did not establish movement.

| Area | Change and check |
| --- | --- |
| Spawns | The mod's independent spawning switch defaults on. The first encounter starts with credit, then nearby shortages and normal rolls apply. Peaceful, configuration, eligible Overworld players, loaded terrain and caps remain required. The spawn status distinguishes ordinary, forced and rejected attempts. |
| Overworld filter | Reject new hostile spawns except zombies, drowned, husks, frostbite, illagers and ravagers. The filter leaves other dimensions and existing mobs alone. The explicit allowlist excludes zombie villagers. Custom hostiles must use Bedrock's Monster category to be detected. |
| Calendar | A separate draw starts at tick 1,000 each day, including Day 0. Default probability grows from 15% to 30% over 100 days. Non-scheduled nights get another draw. Scheduled nights start on Day 10 by default. A manual event reserves its current window. |
| Damage | Read named Boolean entries from the host. Unknown rules block damage. Mob griefing gates mining and terrain damage. TNT explosions must be enabled to prime charges. A stalled miner keeps checking its obstruction. Hand mining uses tier 1 by default, so test dirt before stone. |
| Investigation | Gunfire and blood take precedence over low-priority sounds. Stalled paths try shorter lateral goals. Movement counts once after gaining a block on the remembered location. Arrivals count within squared distance 2. Seeing the player can supersede a cue. |
| Appearance | Automatic mode checks the active pack stack by entity identifier, including nonstandard file names. It merges motion aliases and scripts while preserving Tissou renders, masks and geometry. Actions & Stuff has adapted zombie and husk rigs. Custom bones without equivalents may not animate. |
| Packaging | Windows client and server use different SDK targets and a common resource set. Build checks reject missing bridges, mismatched DLLs, source discrepancies and inconsistent platform metadata. The server helper can be exercised on a temporary directory with a dummy level.dat. |

## Evidence limits

Portable tests cover the decision logic, deterministic simulations, settings, checkpoint restoration, resource switching and binding merges. Package checks cover 1,787 registered slots, texture mappings, the bundled audio and blood mark. A compile or an accepted path does not confirm a visible result in Bedrock. Real-world spawns, motion under Smooth Moves and Prizma, shader output, TACZ reactions, wall damage and multiplayer resource delivery still require live checks.
