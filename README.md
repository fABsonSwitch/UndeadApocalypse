<div align="center">

<img src="icon.png" width="248" alt="Undead Apocalypse">

# fABs Undead Apocalypse

**A zombie survival mod for Minecraft Bedrock on Windows**

[Download client](https://github.com/fABsonSwitch/UndeadApocalypse/releases/latest/download/fABs-Undead-Apocalypse-Client-x64-Windows.zip) · [Download dedicated server](https://github.com/fABsonSwitch/UndeadApocalypse/releases/latest/download/fABs-Undead-Apocalypse-Server-x64-Windows.zip) · [Release notes](https://github.com/fABsonSwitch/UndeadApocalypse/releases/latest)

Bedrock `1.26.60.5`  ·  LeviLamina `26.60.14`  ·  Windows `x64`

</div>

---

A gunshot can bring a crowd to your door. A blood trail can give away your escape route. On an Undead Night, zombies arrive in waves, climb over one another and breach weak spots in your walls.

## New in v1.1.0

- Install either ZIP directly into `mods/`. Both include the mod folder.
- Disable custom zombie animations separately from skins and sounds in ModMenuBE.
- Added a client API for Physics Pro and Epic Fight.
- Renamed the mod folder to `fABsUndeadApocalypse` and the library to `fABsUndeadApocalypse.dll`.

See the [upgrade guide](docs/INSTALL.md#upgrading-from-103-or-earlier) and [client API](docs/COMPATIBILITY.md). The 1.0.3 downloads still use the original `UndeadApocalypse` folder and DLL name.

## Start playing

**LeviLauncher** · Search for **fABs Undead Apocalypse** on a compatible Windows instance. For manual installation, choose the matching ZIP below.

**Dedicated server** · In a compatible server workspace, run `lip install github.com/fABsonSwitch/UndeadApocalypse`. Follow the [resource setup](docs/INSTALL.md#dedicated-server). Use one installation method per instance.

| Where you play | Download | Installation |
| --- | --- | --- |
| Single-player or a world hosted in LeviLauncher | [Client ZIP](https://github.com/fABsonSwitch/UndeadApocalypse/releases/latest/download/fABs-Undead-Apocalypse-Client-x64-Windows.zip) | Extract into your instance’s `mods/` folder. |
| Windows Bedrock Dedicated Server | [Server ZIP](https://github.com/fABsonSwitch/UndeadApocalypse/releases/latest/download/fABs-Undead-Apocalypse-Server-x64-Windows.zip) | Install on the host and follow the [server resource steps](docs/INSTALL.md#dedicated-server). |

1. Close Minecraft or stop the server. Back up your world and the old mod folder.
2. Move the old folder outside `mods/` and extract the matching ZIP into `mods/`. Check that `fABsUndeadApocalypse.dll` sits directly beside `manifest.json`. When upgrading, restore your `config` and `data` folders.
3. Disable overlapping mob disablers. Open a Survival or Adventure world on Easy, Normal or Hard.

**Existing worlds work.** Progression follows the world's current day. Before reopening an established base, review **Horde Block Breaking** and **Demolition terrain**. Both can change terrain permanently.

## Surviving the first month

| When | What to expect |
| --- | --- |
| Day 0 | Ordinary zombies can spawn in daylight. Random hordes can arrive during the day or night. Their chance grows over time. |
| Day 10 | The first scheduled Undead Night brings a sunset warning, waves of attackers and blocked sleep. Scheduled nights repeat every ten days by default. |
| Day 30 | Eligible horde members can mine through obstacles. Turn off **Horde Block Breaking** to keep mining disabled. |

**Stealth** · Move quietly on wool, stay out of sight and break contact after firing. Injuries leave blood that nearby zombies can investigate. TACZ Bedrock `1.2.0-beta.3` enables direct gunfire events.

**Hordes** · Zombies in a wave gather around a shared arrival point for each targeted player. They can stack at obstacles or send in a demolition zombie carrying TNT.

**Appearance** · Both downloads include Tissou’s Zombie Pack 2.7 textures and voices, Better Mob Animations for four undead families, the original horde warning and blood effects. Turn on **Use Vanilla Skins, Animations & Sounds** and rejoin to switch back. Restart if cached.

## Configure your world

Open **ModMenuBE 0.3.0 → fABsUndeadApocalypse → Config → Hordes**, or edit `config/config.json` on the host. Ordinary encounters and hordes share the same distances.

| Setting | Default | Slider range |
| --- | ---: | ---: |
| Minimum surface distance | 70 blocks | 10–256 |
| Maximum surface distance | 75 blocks | 10–256 |
| Cave distance | 50 blocks | 10–100 |
| Maximum active horde mobs | 80 | 1–2,048 |

**General → Reset to Defaults → Done** restores all sliders while keeping your switches and animation choice. The host adapts the ranges to world simulation distance without rewriting your sliders. Run `/undead spawning status` to see the effective distances and how many spawned actors were still present after four ticks.

| Simulation distance | Default surface | Default cave |
| --- | ---: | ---: |
| 4 chunks | 36–40 blocks | 40 blocks |
| 6 chunks | 59–64 blocks | 50 blocks |
| 8+ chunks | 70–75 blocks | 50 blocks |

Custom distances within the simulation limit stay unchanged. Larger ranges are capped for the current world. The mod checks elevation and loaded terrain without forcing chunks to load. Zombies can still despawn over time or when you move away.

## Useful commands

| Command | Result |
| --- | --- |
| `/undead version` | Check the installed build. |
| `/undead spawning status` | See active ranges, last spawn distances and rejected attempts. |
| `/undead next` | Check the next scheduled Undead Night. |
| `/undead status` | Check the current wave and managed population. |
| `/undead stop` | Stop further waves. |
| `/undead clear` | Remove managed horde zombies. |

[Installation and upgrades](docs/INSTALL.md) · [Gameplay checks](docs/TESTING.md) · [Java comparison](docs/PARITY.md) · [Compatibility](docs/TISSOU.md)

<details>
<summary>Build from source</summary>

Use PowerShell 7.3+, Visual Studio C++ tools, a Windows SDK, LLVM 22 with llvm-lib, xmake 3.1.3, Python 3 and CMake. Use short paths for `XMAKE_GLOBALDIR` and `XMAKE_PKG_CACHEDIR`.

```powershell
python -m pip install Pillow
python tools/check_tissou.py
./tools/build.ps1 -TaczSource 'C:/references/TACZ-Bedrock-1.2.0-beta.3.zip' -TargetType client
./tools/build.ps1 -TaczSource 'C:/references/TACZ-Bedrock-1.2.0-beta.3.zip' -TargetType server
```

The matching TACZ SDK is required to build. TACZ is optional at runtime. See the [Windows workflow](.github/workflows/native.yml) for tests and package checks.

</details>

## Credits

Inspired by [Undead Nights](https://github.com/MC-Mods-Pete/UndeadNights) and [Zombie Awareness](https://github.com/Corosauce/ZombieAwareness). Thanks to Tissou, Raboy13 and the other [resource creators](docs/TISSOU-CREDITS.txt). ModMenuBE integration uses its [public interface](src/vendor/modmenu/LICENSE).

This is an unofficial Minecraft project. All artwork, sounds and animations belong to their respective creators.
