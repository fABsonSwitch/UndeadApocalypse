# Release requirements
Pre-alpha. Native development builds exist. See [the parity audit](PARITY.md) for verified scope and remaining release gates.
- Undead Nights parity audit: hordes every 10 days by default, waves, progressive difficulty, elite/demolition variants, climbing, swimming, block destruction, daytime hordes, warnings and sleep restrictions.
- Zombie Awareness parity audit: blood/scent, sound, light, group alerts, wandering hordes, variable speed and last known positions.
- TACZ: actual shot events, suppressors, custom gunpacks, impacts, explosions, reloads, configurable noise; no combat changes.
- Tissou: convert original Java UV layouts to Bedrock geometry, preserve white/yellow/single/missing eyes and emissive masks, missing limbs, textures and sounds. Stable appearance across saves and clients.
- Animation modes: automatic (default, active pack), bundled original fallback overriding zombie animations, vanilla. Test Actions & Stuff, Prizma Visuals, Smooth Moves and vanilla. No proprietary Marketplace assets redistributed.
- ModMenuBE controls, per-world persistence, host-authoritative P2P, AI/pathfinding budgets, no unnecessary chunk loading or HUD.
- Compatibility: Day Counter, Cinematic Sleep, Playback, TACZ Loot Integration, Arke shaders and Vibrant Visuals. The user will allow vanilla zombies in Overworld Mob Disabler.
- Future optional Mutants and Zombies variant registry; preserve external models and abilities.
- Consolidated releases only. Verify exact Minecraft/LeviLamina ABI, licenses, native hooks and multiplayer before release. No parity claims until tested.
