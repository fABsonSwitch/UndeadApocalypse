# Installing fABs Undead Apocalypse

Use the Windows x64 build of LeviLamina 26.60.14 for the chosen platform. Close the game or stop the server before updating. Back up the existing mod folder outside `mods`. Extract the matching ZIP directly into `mods/`. The archive creates `mods/fABsUndeadApocalypse/` with `manifest.json` beside `fABsUndeadApocalypse.dll`. Restore only `config` and `data`. A clean install creates its configuration on first load.

## Package installation

The package ID is `github.com/fABsonSwitch/UndeadApocalypse`. LeviLauncher selects the Windows client. In an existing compatible Windows server workspace, use `lip install github.com/fABsonSwitch/UndeadApocalypse` and complete the dedicated server resource steps below.

If switching from a manual install, close the game or server, move the old mod directory outside `mods`, then install the package. Restore the backed-up `config` and `data` folders. The package declares both directories for preservation during updates.

## Client and locally hosted worlds

Use **Client** with Bedrock 1.26.60.5. ModMenuBE 0.3.0 is optional. TACZ Bedrock 1.2.0-beta.3 supplies gunfire events. Leave **Use Vanilla Skins, Animations & Sounds** off and choose **Better Mob Animations (bundled)** for the four undead families. This is the default for new installations. Existing configurations retain their mode. The optional **Automatic external bridge** uses compatible equipped packs. Rejoin after switching to vanilla, and restart if cached. Other appearance settings require a restart. See [visual checks](TISSOU.md).

### Spawn controls

Open ModMenuBE 0.3.0 and select **fABsUndeadApocalypse → Config**. **General → Reset to Defaults** restores all 93 numeric sliders and cancels a pending performance preset. Switches, animation selection, world day and saved hordes stay intact. Press **Done** and allow about two seconds of game time for the host to reload. The JSON adapter remains available without the native button if the ModMenuBE API is unavailable.

| Tab | Setting | Default | Range |
|---|---|---:|---:|
| Hordes | Minimum horde spawn distance | 70 | 10–256 blocks |
| Hordes | Maximum horde spawn distance | 75 | 10–256 blocks |
| Hordes | Cave spawn distance | 50 | 10–100 blocks |
| Hordes | Maximum active horde mobs | 80 | 1–2,048 |

Distances are horizontal. Moving a slider past its paired limit moves the other endpoint too. All mod encounters from Day 0 use the same surface distances, including ordinary zombies and random, scheduled and command hordes. Underground encounters use a separate radius when the player has no skylight and is more than 12 blocks below the heightmap. For each targeted player a wave shares one arrival area with up to four blocks of spread on each horizontal axis. If that area stays blocked or falls out of range, a new safe area can be selected. Vanilla spawning, eggs and scripted obstacle tests have separate rules. Higher caps can affect performance.

Existing profiles using the old 18–36 horde pair and stock 100 active limit upgrade automatically. Custom values are retained within the supported range. Use `/undead spawning status` to check the last spawn distances before mobs walked toward you. The mod rejects unloaded columns and keeps the minimum distance. Increase simulation distance or lower the configured range if no legal sites are loaded.

### Existing worlds

Back up your world first. Disable the separate Overworld Mob Disabler in the world's behavior packs and reopen the world through the instance that has the client DLL installed. No new world is required. With the built-in filter on, newly spawning hostiles follow the mod's allowlist. Other hostiles already present may remain until they despawn. Choose a non-Peaceful difficulty and enter Survival or Adventure in the Overworld.

The mod uses the world's current day. On Day 30 or later, hand mining and demolition zombies may already be available. Check **Horde Block Breaking** and **Demolition terrain** before playing near builds. For troubleshooting with commands, use `/undead version`, `/undead spawning status` and `/undead next`.

## Dedicated server

Use **Server** on the Windows Bedrock Dedicated Server version supported by LeviLamina 26.60.14. Install LeviLamina for the server first. This archive ships the server mod, without a copy of Bedrock or the loader. If hosting a new world, allow the server to create it first and then stop the server. Set gameplay options in `mods/fABsUndeadApocalypse/config/config.json` on the host.

To deliver the bundled resources to joining clients, run this command from the stopped server's root in PowerShell 7, using the actual server world directory.

```powershell
./mods/fABsUndeadApocalypse/server_resources.ps1 -World './worlds/Bedrock level'
```

The script puts the enabled resource IDs first in that world's `world_resource_packs.json`. It preserves other entries and backs up the existing file before changing it. Use `-WhatIf` to preview. LeviLamina discovers the pack directories under the mod. Repeat after a pack version change or server appearance switch. Clients must accept the server packs. Automatic local animation bridging requires the Client DLL on the viewing PC and the relevant animation pack enabled there. Check actual downloads, audio and visuals with a second client before using a production world.

## Gameplay

Disable the separate Overworld Mob Disabler to avoid conflicting filters. **Overworld hostile filter** and **Spawn independently of doMobSpawning** start on. The filter allows modern and legacy zombie villagers under normal world spawn rules. The mod's own daytime encounters and hordes keep using ordinary zombies. These settings do not edit world rules. Gameplay values reload about every 40 simulation ticks or with `/undead reload`. Eligible horde members can mine from Day 30 by default. Existing configurations keep their saved day. Turn off **Horde Block Breaking** to disable mining even after that day. TNT and hand mining can permanently damage terrain when enabled. Use a disposable world for [testing](TESTING.md).

## Upgrading from 1.0.3 or earlier

Close Minecraft or stop the dedicated server. Back up the complete old `mods/UndeadApocalypse` directory outside `mods`. Extract the new archive into `mods/` and copy only your previous `config` and `data` directories into `mods/fABsUndeadApocalypse/`. Keep a single copy enabled. Do not put the old DLL in the new directory. The resource pack IDs, package ID and `/undead` command are unchanged.

## Physics Pro and zombie motion

In ModMenuBE, open **Undead Apocalypse → Appearance → Disable custom zombie animations**. Save and rejoin the world. Restart Minecraft if it still shows the previous animations.

The switch is off by default. It uses vanilla movement for zombies, husks, drowned and zombie villagers while keeping the current texture, eye, limb and audio choices. Texture-only mode stays texture-only. Turn the switch off to restore your previous animation selection. Other packs can still supply their own animations. The switch does not require Physics Pro or change horde behaviour.
