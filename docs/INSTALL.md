# Windows client installation

This native mod targets Bedrock 1.26.60.5 x64 and LeviLamina 26.60.14 client. Optional integrations target ModMenuBE 0.3.0 and TACZ Bedrock 1.2.0-beta.3.

1. Compare the ZIP with its SHA-256 file. Close Minecraft before updating.
2. Back up the whole existing UndeadApocalypse folder outside the mods directory. Install the new archive in a clean mods/UndeadApocalypse folder, with manifest.json beside UndeadApocalypse.dll. Restore config and data from the backup. Do not merge obsolete visual packs.
3. If Overworld Mob Disabler is active, keep Vanilla Zombie enabled for ordinary and horde actors. For full Tissou rendering set Enable Tissou Textures on and Use Vanilla Skins off, including in any restored config. Keep Publish Skin Id enabled and start in mode 0. Do not activate the standalone mcpack alongside the DLL. See [the visual guide](TISSOU.md) for recovery and renderer checks.
4. Use Vanilla Skins & Sounds switches all Tissou visuals and voices together. Rejoin the world to rebuild the resource stack. Restart the game if cached. Gameplay settings are polled every 40 simulation ticks or on /undead reload. Restart the game after changing other resource options. New attributes apply at spawn. See [TESTING.md](TESTING.md) for operator commands and acceptance checks.
5. Both archives include Tissou 2.7. The public archive uses the Bedrock raid horn and a standalone blood mark and omits the other mods' private media. The personal build includes the original injury texture and horde scream. Keep it private. To build it using the matching release commit, extract the public archive into bin/UndeadApocalypse, run tools/menu.py and follow the personal import instructions in the repository README.

Horde block breaking defaults off. Demolition TNT can damage terrain when enabled and the world rules permit it. Only run destructive scenarios in a disposable world. No world or runtime acceptance tests are performed by the build.
