# Undead Apocalypse 0.1.0 development build

**Private test build. No Minecraft session has verified loading or gameplay.** Use a separate test instance and a disposable world. Keep production worlds, recordings and resource packs backed up. The personal ZIP includes local Tissou assets and is for personal use only. Do not redistribute it.

## Target and installation

1. Use a test copy of the **TACZ Instance** profile, Minecraft.Windows.exe 1.26.60.5 x64, LeviLamina 26.60.14 client. Do not install on Current Version 1.26.71.1. Keep dependencies for the instance in place. The tested build inputs include TACZ Bedrock 1.2.0-beta.3 and ModMenuBE 0.3.0.
2. With the game closed, extract this one ZIP into the test instance's `mods/UndeadApocalypse/`. The first files at that level should include manifest.json, UndeadApocalypse.dll and modmenu.json. Avoid a double folder. No earlier builds are needed. This is a native mod, not an mcaddon. Leave vanilla zombies enabled in Overworld Mob Disabler.
3. Launch via LeviLauncher. Check for load, settings or event errors before entering a disposable world. Quit and relaunch after changing resource settings. If the instance fails, close the game and move only this mod's folder outside mods. Do not hot-unload the DLL during play.
4. Keep config and data together if retaining progress. The DLL creates `config/config.json`. Per-world checkpoints live in `data/` under a hash of the world ID. To restore settings, with the game closed rename the config file to a backup and reopen the game. That leaves the horde ledger intact.

## Settings and expected behavior

ModMenuBE defaults to F8. Open Undead Apocalypse and use its JSON adapter. `default-config.json` records the initial values. The host polls gameplay edits every 40 simulation ticks. Invalid edits retain the last valid settings in a running session. Invalid startup settings prevent loading. Change wave rules before the event. Attributes are applied at spawn. Resource settings and disabling already applied resource overrides require a full restart. Client and host resource preferences are local.

Automatic is the initial animation mode. It preserves the active zombie renderer and supplies one standard-path Tissou fallback. Skin selection and custom glow require an explicit renderer mode. Third-party controller merging remains pending. On a personal build, select **Undead Apocalypse** for the generated skeleton, motion and textures or **Vanilla** for the built-in animation references. Keep Publish skin ID enabled on the host. Missing metadata may leave all zombies on the same skin. The private audio replacement is enabled initially. The asset-free CI build has no Tissou resources.

Distances are blocks. Most delays and durations are ticks, nominally 20 per second. Scheduled time uses world time, including command changes. Day zero begins at time 0. The default window is [253000, 263000) for Day 10. A first eligible player arriving late starts within the remaining window. Skipped windows are not replayed. Rewind cancels an active event and retains the highest started day. A completed wave waits 600 world ticks. A full population budget defers pending spawns. Existing members still count after dawn. The event remains active through its window even if all waves have spawned.

Block destruction is opt-in. It can permanently remove blocks. Leave Break doors and Break glass disabled outside isolated tests. Daylight burning off can extinguish other outdoor fire too. See [the matrix](PARITY.md) for scope.

## Acceptance checks still pending

- **Lifecycle** — Start, load, leave, reopen, then switch worlds. Check logs for no unresolved imports or event failures. Compare with TACZ absent in a separate clean profile. Do not remove dependencies from the original instance.
- **Hordes** — In a fresh normal-difficulty flat survival world, enable cheats and debug. Use first day 10, two waves of six, cap eight, per-player cap six and a 100-tick delay. Set time to 252980 and observe Day Counter at 253000. Confirm the first wave, ground clearance and cap. Kill two and check the pending count advances. Test bed refusal, save mid-wave, reload, rewind, skip dawn, then day 20.
- **Operator probes** — The DLL contains GameDirectors registration code for `/undead status`, `/undead start` and `/undead stop`. Verify command discovery before relying on them. Start records that day. Operators can repeat after stopping. See INSTALL.md for current commands. Stop prevents subsequent waves and leaves existing mobs. Verify rejection for non-operators. Runtime registration is unconfirmed.
- **Awareness** — Break a block out of sight and leave the location. Check investigation at the old position. Repeat with sprint, placed torch, two injured players, cover, healing and memory expiry. Confirm the event limits with sustained fire.
- **Weapons** — Compare the same weapon with and without a suppressor from fixed positions, then Elite X, Halo, bursts, a remote shooter, reload and impact behind cover. Record reaction counts. TACZ's own enable_gun_sound_anger is enabled on the inspected profile. Control for it in an isolated test. Check ammo, recoil, ADS, crafting and loot.
- **Visuals** — Test Automatic, Bundled and Vanilla on separate launches. Compare the same actor across a chunk reload, save and replay. Inspect slots 444 and 450 for arm transparency, 1021–1024 for UV scaling and 1025 for an empty mask. Check equipment, attack, death, baby, swimming, sunset, full darkness, shaders and resource-pack order. Test licensed Actions & Stuff, Smooth Moves and Prizma packs separately.
- **Multiplayer** — Begin with the same native build and compatible local assets on both peers. Check joining mid-wave, widely separated players, dimension switches, host save/restart and gunshot attribution. No vanilla-client support is established.
- **Stress** — Repeat 25/50/100/150/200 managed mobs in a copy of the city. Record frame times, server tick time, memory, path rates and OBS dropped frames with and without shaders. Stop on persistent lag or a rising memory trend.
