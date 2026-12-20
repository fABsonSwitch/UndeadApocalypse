# Windows development build

Read BUILD.json for the revision. Verify the ZIP against its adjacent SHA-256 file. Close Minecraft. Extract the archive into LeviLauncher/Instances/TACZ Instance/mods/UndeadApocalypse so manifest.json sits directly beside UndeadApocalypse.dll. Preserve config.json and world saves. Use Minecraft 1.26.60.5 and LeviLamina 26.60.14 x64 client. Optional ModMenuBE 0.3.0 and TACZ 1.2.0-beta.3 enable their integrations.

Public ZIPs omit private media. To create a personal ZIP from a checkout of the BUILD.json commit, extract the public ZIP into bin/UndeadApocalypse. With Python and Pillow installed, run python tools/menu.py, python tools/import_tzp.py "path/to/TZP_1.20.1_2.7.zip", then python tools/package.py --private --undead "path/to/UndeadNights-3.0.0-Fabric-mc26.4.jar". Install the resulting single local ZIP. Keep it private.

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
