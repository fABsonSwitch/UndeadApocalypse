# Release requirements
See [the parity audit](PARITY.md) and [v1.0.1 regression notes](REGRESSION.md) for the current scope and remaining checks.
- Undead Nights parity audit: hordes every 10 days by default, waves, progressive difficulty, elite/demolition variants, climbing, swimming, block destruction, daytime hordes, warnings and sleep restrictions.
- Zombie Awareness parity audit: blood/scent, sound, light, group alerts, wandering hordes, variable speed and last known positions.
- TACZ: actual shot events, suppressors, custom gunpacks, impacts, explosions, reloads, configurable noise; no combat changes.
- Tissou: convert original Java UV layouts to Bedrock geometry, preserve white/yellow/single/missing eyes and emissive masks, missing limbs, textures and sounds. Stable appearance across saves and clients.
- Animation modes: bundled Better Mob Animations (default), automatic external bridge, vanilla motion, Actions & Stuff and texture only. Test Actions & Stuff, Prizma Visuals, Smooth Moves and vanilla. See [credits](TISSOU-CREDITS.txt) for bundled assets.
- ModMenuBE controls, per-world persistence, host-authoritative P2P, navigation and behavior budgets, no unnecessary chunk loading or HUD.
- Compatibility: Day Counter, Cinematic Sleep, Playback, TACZ Loot Integration, Arke shaders and Vibrant Visuals. The user will allow vanilla zombies in Overworld Mob Disabler.
- Future optional Mutants and Zombies variant registry; preserve external models and abilities.
- Consolidated releases only. Verify exact Minecraft/LeviLamina ABI, licenses, native hooks and multiplayer before release. No parity claims until tested.
