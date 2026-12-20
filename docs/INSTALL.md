# Windows development build

Read BUILD.json for the revision. Verify the ZIP against its adjacent SHA-256 file. Close Minecraft. Extract the archive into LeviLauncher/Instances/TACZ Instance/mods/UndeadApocalypse so manifest.json sits directly beside UndeadApocalypse.dll. Preserve config.json and world saves. Use Minecraft 1.26.60.5 and LeviLamina 26.60.14 x64 client. Optional ModMenuBE 0.3.0 and TACZ 1.2.0-beta.3 enable their integrations.

Public ZIPs omit private media. To create a personal ZIP from a checkout of the BUILD.json commit, extract the public ZIP into bin/UndeadApocalypse. With Python and Pillow installed, run python tools/menu.py, python tools/import_tzp.py "path/to/TZP_1.20.1_2.7.zip", then python tools/package.py --private --undead "path/to/UndeadNights-3.0.0-Fabric-mc26.4.jar". For the original static blood mark add --awareness "path/to/zombieawareness-neoforge-1.21.0-1.13.2.jar". For Actions & Stuff 1.13 append --actions "path/to/Actions Stuff 1.13 (resources).mcpack" to the packaging command. Mode 3 requires that original pack active. Install the resulting single local ZIP. Keep it private.

## Operator checks for this revision

Use a disposable Overworld with cheats, Normal difficulty, open ground and a Survival player. Run each row separately. These checks await gameplay verification.

| Command | Pass | Failure |
|---|---|---|
| /undead spawning rate | Configured daytime target per minute | Missing or incorrect rate | 
| /undead help then /undead status | Command list and world counters appear | Unknown command or missing counters |
| /undead next | Fresh Day 0 reports Day 10 | Wrong milestone |
| /undead horde then /undead status | One group, red message on first success, spawned rises and pending falls | Message at zero successes or no visible group |
| /undead night or /undead start | Multiple queued waves following successful deliveries | Wave advances with outstanding slots |
| /undead stop | Further waves cease and existing mobs remain | More waves from stopped event |
| /undead debug twice | Host logging switches on then off | Toggle fails |

Attempts count calls into spawn. Spawned counts accepted actors since event start. Managed includes saved members until pruning. Unavailable counts missing tracked members awaiting pruning. Tracked includes ordinary zombies.

## Development status

Automated coverage includes independent daytime and guaranteed scheduling, pending slots, resource template generation and checkpoint tests. Random rolls use 15 percent per eligible half-day, with daytime starting at noon. Java cooldown parity remains pending. Existing customized wave limits can reduce group size. Legacy zero daytime chance migrates to 15 percent and legacy 50 wave size to 24 on first upgrade. Automatic uses standard animation channels. Rendering, native actor survival, multiplayer, stacking, full demolition, sound cues, blood, stealth, performance and third-party pack acceptance remain open. TESTING.md contains longer-term acceptance scenarios.

## Texture compatibility and babies

Automatic uses 16 Tissou variants per family with single-pass emissive body textures and baby scaling. Texture only (4) keeps the active client animations with one standard image per family and renderer-dependent MER emission. Horde volume defaults to 115 percent of the previous gain. A higher-priority pack can supply its own textures. Restart after resource changes. Remove baby undead in Behavior defaults on and removes loaded Overworld babies of those species plus minecraft:frostbite when available. Switching it off allows future babies.

## New operator checks after dev.12

Use only a disposable world for explosive tests. No live acceptance is claimed.

| Setup and command | Pass | Failure |
|---|---|---|
| Automatic, emissive eyes on, restart. Summon zombie, husk and drowned in daylight and darkness | Full textured bodies and correctly aligned eyes and equipment | Detached armor, glowing fragments, missing body or full-body glow |
| Survival, /undead day 100 then /undead test tnt and /undead demolition status | Tagged demolition member carries five TNT. At three blocks with clear sight, ammo decreases after a throw. Cooldown resumes after reload | Duplicate explosions, missing TNT or consumption on a rejected launch |
| Repeat with mobGriefing disabled | No terrain or fire damage | Blocks lost |
| Enable Horde block breaking in Behavior, mobGriefing on, /undead test breaking | A blocked horde zombie can breach dirt at tier 1. Stone requires tier 2. Diamond blocks stay intact | Protected blocks break, or cracks continue after losing the target |
| /undead test blood then /undead blood status | A stationary mark fades while scent expires | Repeated bursts or airborne marks |
| /undead performance cleanup then /undead day reset | Loaded test mobs removed and natural progression restored | Other mobs removed or override retained |

Additional commands include /undead spawning status, /undead progression awareness, /undead progression spawning, /undead test announcement warning, /undead test announcement night, /undead test announcement random, /undead test sleep, /undead test persistence and /undead test multiplayer. The last three report host state. Apply budget preset writes editable budgets then switches to Custom. The Extreme horde preset raises the tracked cap to 250.

## Current operator reference and acceptance scope

Each entry below follows /undead. Alternatives separated by commas are individual literals. All checks require operator access. Use a disposable Normal Survival Overworld. These are development checks pending runtime acceptance.

| Command | Acceptance criterion |
|---|---|
| day 100, day reset | Profile selection, climbing, awareness and daytime rate switch and restore. World time and saved scaling history stay independent. |
| clear | Only loaded tagged horde members disappear. Stop first to prevent further waves. |
| test blood, test scent, blood status, blood cleanup | Ground marks and injury scent share the injury location, counts expire or clear. Other sound and scent sources survive cleanup. |
| test sound | Personal horde scream plays for the caller. |
| awareness radii, animation status | Current scaled distances and configured mode appear. Client rendering requires separate visual acceptance. |
| skin inspect, speed inspect | Nearest tracked zombie within 16 blocks reports intended slot, metadata publication and current mob speed. |
| test performance 100, performance status, performance cleanup | Host queues at most one test mob per tick for 120 seconds within the configured tracked cap. Cleanup removes loaded tagged test mobs for the session. Unresolved IDs require loaded chunks. |
| test demolition, test stacking, test climbing, test navigation | Actual managed mobs use configured behaviour. Demolition requires its unlock day. Test on protected and permitted materials with mobGriefing on and off. |
| test appearance, test textures, test emissive, test daylight, test blindness, test contact, test investigation, test targetloss, test speed | Queue ten ordinary subjects under current conditions. Appearance selection follows normal distribution. Use performance cleanup for these scenarios. |
| test footsteps, test sprinting, test jumping, test mining, test gunfire, test suppressed, test wool, test woolplacement, test woolbreaking, test woolocclusion, test crouch, test crouchjump, test light, test group | Live signal counts reflect real actions within record expiry. Counts are world-wide and cannot establish pathfinding or shader acceptance. |
| test horde daytime, test horde nighttime | Immediate random group in the current world window. Neither alias changes the clock. |

/randomhorde and /undeadnight use the same event pipelines as /undead horde and /undead night. Benchmark IDs are session-local. Gameplay, multiplayer and renderer acceptance remain pending.
