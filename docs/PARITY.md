# Undead Apocalypse parity and compatibility

## Development after dev.12

The installed dev.12 hash matched GitHub. The 18.27 MP4 was unavailable. The screenshot shows detached equipment and bright fragments. In New World UA disposable 13 with the visual manifest parked, a summoned vanilla zombie and its helmet rendered correctly. The test world ignored a separate trial pack (log at 18:35:41), so that trial establishes no Tissou result. The original visual manifest was restored and verified. Desktop automation stopped before live acceptance.

The personal renderer now selects one complete texture per actor with entity_emissive_alpha. Only mask pixels receive the source glow RGB and inverted partial alpha. Package tests verify compact body pixels and masks, not client shading. The classic alpha convention follows [Bedrock Wiki](https://wiki.bedrock.dev/visuals/glowing-texture.html). Missing compact emission maps select the base controller. Missing base images disable the affected override.

Undead Nights 3.0.0 references and Bedrock mapping

- HordeConfig sets tnt:5, overriding the entity constructor's three. DemolitionZombieEntity and TntIgniteAndThrowGoal use zero for unlimited ammunition. The saved member tracks remaining ammo, unlimited (-1), legacy initialization (-2) and cooldown. A visible player target must be inside the open squared-distance interval (5,18). Five initial active ticks, 100 cooldown ticks, eye Y minus 1.1, rise 0.2 per horizontal block, velocity 0.8 and triangular spread 12 are ported. The goal throws primed TNT rather than the separate projectile class. Bedrock uses an 80-tick native fuse, swing and proximity sound. The on-fire damage branch queues a single power-five explosion. Terrain and fire require the terrain option and mobGriefing. Native fuse, damage attribution, throws, rule changes mid-flight and rendering await runtime verification.
- BreakBlockGoal is registered by HordeZombieEntity and EliteZombieEntity. The baseline difficulty disables it at tier 1. The setting and unlock day are independent of demolition. Java tests hardness against 0.6, 3 and 20 and increments progress by 0.05 toward hardness times 1.5. The adapter uses explicit block times, an allowlist, vanilla cracking events and the configured breach limit. The full hardness registry, exact dripstone sweep, tier progression tables, claim APIs and Java goal scheduling remain incomplete.
- The offline 256-stimulus lookup test took 6.18, 13.18, 27.99, 67.01, 142.00 and 180.82 microseconds per pass at 10, 24, 50, 100, 150 and 200 queries. Live FPS, OBS and a second multiplayer peer remain unverified.

## Dev.11 recording and renderer changes

Spawn eggs produced visible equipment and missing bodies. The inspection command reported a published slot. The clip also showed fire in daylight. Automatic now references the native per-species geometry and default material with a default texture binding. First discovery checks a small area every five ticks alongside the existing wider sweep. The recording confirms Day 10 output. Runtime body visibility, daylight immunity and overlay alignment on this revision await verification.

## Dev.7 gameplay evidence and follow-up

The host confirmed random and manual night spawning, sound and red text, status, stop and clear. The Day 50 clip shows standard green zombies at the pillar. Smooth Moves was first in the world resource list. Client render precedence is unresolved. The private build now also serves the original unnumbered Tissou texture at the vanilla zombie path. The original Zombie Awareness 64px injury mark replaces the scattered particles in personal builds. Standing sight defaults to eight blocks and stealth contact to two. Path acceptance counters measure native requests, not arrival. Pillar ascent, appearance variation and scent investigation still need runtime evidence.

## Development after dev.5

The native host uses GameEvents.java contact bounds and alternating ticks for managed climbers. Slow falling, progression tuning, live navigation and P2P remain unverified or incomplete. Natural daytime spawning uses provisional limits of 1–6 per minute over 100 days and a tracked population cap of 24. Crouch and wool gate step and jump signals. Wool breaking is filtered. Bounded wool occlusion, native target suppression and blood particles are implemented with gameplay acceptance pending. Private packages import the original horde scream from the local JAR. Audio playback and render compatibility await acceptance.

## Evidence and scope

Development build 0.1.0 for the Windows x64 integrated server. The user confirmed world entry, status and a manual horde. Sounds and daylight protection appeared functional. Skins failed in the reported session. The new client definition version requires live verification. “Native” below means compiled and linked. “Test” means an offline C++ test. “Staged” means files generated and examined locally. Nothing in this table is a 1.0.0 sign-off.

The project started at [16c5f13](https://github.com/fABsonSwitch/UndeadApocalypse/commit/16c5f1381846d51dbbea27a0e3fe97270c3679b2). The original [Windows portable test run](https://github.com/fABsonSwitch/UndeadApocalypse/actions/runs/50557446798) succeeded. The native workflow is new and has only been exercised locally via its build tools.

[Java field inventory](JAVA_FIELDS.md) lists 196 declared configuration and support fields across 19 classes. It is generated from the supplied class files. Unmapped fields remain open. This audit does not establish exhaustive bytecode parity.

| Reference | Evidence | Correspondence and gaps |
|---|---|---|
| [Undead Nights 26.4 Fabric](https://github.com/MC-Mods-Pete/UndeadNights/tree/2bbf639268daeb36fb8ba1507a02e5826f831adc) | Supplied 3.0.0 jar, source at 2bbf639, MainConfig, DifficultySettings*, HordeSpawner, SpawnProcess, CaveSpawnSearchTask, goals, renderers, mixins | Matching version string. Implementations written independently. |
| [Zombie Awareness](https://github.com/Corosauce/ZombieAwareness/tree/8e08a2fba3b08f6771c8613596f9f1f17d720fe8) | Supplied 1.21.0-1.13.2 NeoForge jar, ZAUtil, EntityScent, sound profiles, targeting and path mixins | Source branch declares 1.13.3. The jar controls the field inventory. |
| [CoroUtil](https://github.com/Corosauce/CoroUtil/tree/4aecb95fa6321fe3182f22440978327c9e138516) | Supplied Forge 1.20.1-1.3.7 is the wrong Minecraft/loader pair. Inspected 1.21.0 branch declaring 1.3.8 | No JVM dependency. Exact reference runtime pairing untested. |
| [LeviLamina](https://github.com/LiteLDev/LeviLamina/tree/v26.60.14) | Source archive, pinned client SDK, installed 26.60.14 DLL, Bedrock 1.26.60.5 executable and v26.60.5-client.22 symbol package | Native load/enable/disable, event bus, logging, GameDirectors commands, integrated-server adapter. No claim for Current Version 1.26.71.1, 26.70 or dedicated server. |
| [TaCZ Bedrock](https://github.com/MRUIAW/TACZ-Bedrock/tree/v1.2.0-beta.3) | Supplied and installed 1.2.0-beta.3. Checked SDK, Events.cpp, server/Shooter.cpp, GunOperator.cpp, AttachmentCacheProperty, exported getter | Exact version guard, optional dependency, delay import. Other Reforged builds need ABI review. |
| [ModMenuBE](https://github.com/AFAlimru/ModMenuBE/tree/v0.3.0) | Supplied 0.3.0 schema and Adapter.cpp, installed 0.3.0 | Generated modmenu.json and 128 settings. Rendering, save UI, localized labels and runtime refresh still require testing. |

## Mechanics

| System | Implemented | Still open |
|---|---|---|
| Calendar and history | Native + tests. Overworld day 0 origin. Day 10 then every 10 days. Independent daytime and nighttime windows with scheduled-night priority. Per-world high-water mark. | Compare clock with Day Counter, frozen daylight cycle and long worlds. No multi-dimension calendars or countdown audio. |
| Progression and waves | Native + tests. Three waves starting at 10–24 zombies, 600 world ticks between completed waves, 10% linear growth per scheduled interval, up to 500 per wave. Text warning. | Probabilistic difficulty transitions, per-player stat scaling, previous-wave-clear policy, randomized wave count, all-day events, boss tables, lure and strong-lure effects, potions, stats and original command suite. |
| Spawn search | Native. Rotating eligible players, bounded attempts, vertical ±8 search, loaded region, solid floor, two air blocks, actor overlap and player separation. Active and owner caps. | No full terrain safety classification, cave reachability, visibility preference, roof/tree, hazard, respawn point or protected-area filters. No doMobSpawning integration. |
| Persistence | Native + tests. Actor unique IDs and owner IDs, variant, day, speed, wave and breach state. Stops on rewind, skips missed windows. | IDs absent for over 1,200 simulation ticks age out. A returning entity may then escape the cap. Checkpoint and game save are separate transactions. Unexpected termination can lose up to one save interval. |
| Variants | Native + selection tests. Vanilla zombie for horde, elite and demolition, per-profile health, damage, movement, weight and arrival day. Permanent movement modifiers at spawn. Relative to the Java base of 0.23, 0.30 and 0.27 translate to rounded 130% and 117% Bedrock multipliers. The stock speed spread is zero. External identifier field in registry. | Native TNT requires runtime acceptance. No custom model, independent tracking ranges, boss equipment, third-party entity discovery or mutant behavior. Natural variants are vanilla. |
| Physical behaviors | Native. Ground jump at solid step, underwater movement modifier, daytime extinguishing under open sky. | Contact climbing is implemented but tower acceptance and dedicated swimming pathfinding remain open. Daytime extinguishing can also stop unrelated fire. |
| Breaching | Native, off by default. Horde and elite members use timed tier checks, mobGriefing, cracks and drops. | No arbitrary allow/deny list, SecurityCraft or claim API. Keep off in protected builds. |
| Scent and hearing | Native + signal tests. Injury-scaled independent trails, footsteps, sprint, jump, mining completion, door interactions, melee, explosion damage location. Bounded 512 entries, 32 per cell. | Ground particles and bounded wool checks need runtime acceptance. Missing hit-by-hit mining, landing, piston, note block, all environmental sound profiles or exact explosion origin/fuse detection. |
| Vision, alerts and light | Native. Nearest visible survival target, coordinate memory, navigation component, group signal at last sighting, temporary cues on placing torches, lanterns and glowstone. | No static-light survey, noisy reinforcement sounds, wandering migrations, sophisticated search patterns, configurable mob/player lists, omniscience or cave-extra-spawn pools. Natural zombies are tracked on observed spawns only. |
| TACZ | Native + radius tests. Successful server GunFirePostEvent, GunReloadEvent, GunMeleeEvent and AmmoHitBlockEvent. Cached silence distance and boolean, quieter multiplier, per-tick bounds and short aggregation. | If cache absent uses configured fallback with unknown suppression. Reload/melee events may be cancelled later. Impact source is the projectile. No separate grenade callback. No fired-round, burst, remote shooter or cancellation tests in game. |
| TACZ packs and loot | Elite X and Halo sample archives contained 39 and 14 gun data JSON files. No gun-name whitelist. No ammo, loot, inventory or recoil writes. | Verify runtime pack cache and TACZ Loot Integration 1.0.0-rc.3. Installed loot README describes an older RC. TACZ native gun anger is enabled locally and may independently acquire targets. |
| Sleep and HUD | Native bed interaction cancellation during an active horde, text warnings and no permanent HUD. | Test bypass cases and CinematicSleep 1.0.4 camera handling. MinecraftDayCounter 1.0.8 installed. |
| Multiplayer | ServerLevelTickEvent, server-side filter, no client-predicted shots, shared world file, synced integer data only where defined. | Test join, save, disconnect, host dimension changes and chunk reload. Require matching packages for tests. No world transfer or unmodded client claim. |
| Administration | Compiled registration for the operator reference in INSTALL.md. Config validation, hot file polling and diagnostics. | Runtime registration, authorization, unload/reload, reset and additional appearance / sensor diagnostics. |

## Assets and animation

The supplied TZP 2.7 ZIP has 3,588 PNGs including masks, the icon and non-zombie resources. The personal importer reads 1,785 base images and 1,764 matched masks across zombies, husks and drowned. It recognizes ten hyphen masks and one double suffix. It leaves two drowned outer layers, an unnamed mask and an ambiguous duplicate outside the selection table. Automatic mode selects 16 paired skins per species.

| Area | Evidence | Limits |
|---|---|---|
| Appearance | 1,633 standard slots. Original indices 1–1631, OptiFine unnumbered 1632, base unnumbered 1633. Stable unique-ID selection with frozen v1 catalog, actor tags and guarded SkinId publication. | If no compatible integer data slot exists the adapter does not allocate one. Slot 0 uses one default. No confirmed replay or chunk persistence, live cache, later catalog migration or skin snapshots. |
| UV and limbs | 1,629 standard 64×64 pairs and four 128×128 pairs, unchanged pixels. Original geometry uses 64-unit UVs and mirrored shared arms and legs. Eight standard skins have zero coverage in the shared right-arm box. | No independent left-arm pixels on the standard skins. Do not infer a missing left arm from that unused area. No mesh validation, independently reconstructed missing limbs, attached-item or floating-armor suppression. |
| Emission | The original mask is encoded into the complete body texture for a single draw. Splitting by face midpoint gives 1,413 two-sided masks, 203 one-sided and 17 empty. No generated eye pixels or dynamic lights. | A side count is a coverage statistic. Actual emissivity, colors under darkness, depth, Arke 0.1.9, Vibrant Visuals and bloom need image comparisons. No white override or intensity control. |
| Audio | All 350 source OGG paths indexed, identical content deduplicated. Vanilla mob.zombie.say/hurt/death keys mapped to 195/98/10 available references. Master and category volume. | Missing moreZsounds/say 130, 131, 138, 143, 144 and 145. Other categories staged only. Engine chooses variation and cadence. No repeat filter or separate frequency knob. |
| Automatic | Automatic uses compact 16-entry client arrays for zombie, husk and drowned, with a client random choice if SkinId is unavailable. That fallback can vary across reloads or peers. Texture only (4) keeps the active renderer. Mode 3 uses a private adapter referencing the supplied Actions & Stuff 1.13 pack. No protected animation files copied. | Active third-party pack detection remains open. Actions & Stuff, Prizma Visuals and Smooth Moves are unverified. |
| Bundled | Original skeleton and nine motion layers for idle, walk, run, attack, water, climb, breach, hurt and death. | Must verify pose, animation inputs, transitions, motion events, armor, resource priority and baby scaling. Vertical speed approximates climbing and may also trigger on jumps. |
| Vanilla | Experimental binding to built-in humanoid and zombie animation names from [Mojang's sample](https://github.com/Mojang/bedrock-samples/blob/main/resource_pack/entity/zombie.entity.json). | No guarantee other resource packs preserve the names or stock behavior. Both override modes require testing engine limits on large texture arrays and [skin ID](https://learn.microsoft.com/en-us/minecraft/creator/reference/content/molangreference/examples/molangconcepts/queryfunctions) availability. |
| Other mods | Playback 0.4.4-mc26.60 and Arke present. Overworld Mob Disabler left unchanged by request. | Leave vanilla zombies enabled. Playback metadata/audio and P2P visuals untested. Mutants and Zombies deferred, no dependency. |

## Offline performance

One Windows Release run of director_tests on this workspace. Average microseconds per full pass over synthetic positions, 1,000 passes, 256 submitted signals before cell eviction. These numbers measure only spatial queries. No Bedrock tick, spawn, collision, path, memory, OBS, city or GPU measurements have been taken.

| Agents | 25 | 50 | 100 | 150 | 200 |
|---|---:|---:|---:|---:|---:|
| Microseconds | 13.92 | 27.98 | 55.95 | 89.26 | 117.15 |
