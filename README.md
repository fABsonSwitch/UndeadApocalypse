# fABs Undead Apocalypse

A native Minecraft Bedrock mod for **LeviLamina 26.60.14 on Windows x64**. Ordinary zombies can appear in daylight from Day 0. Their senses respond to sound, blood and sight. Random hordes grow more likely as time passes, and scheduled Undead Nights bring waves, climbers and TNT carriers.

[Download v1.0.1](https://github.com/fABsonSwitch/UndeadApocalypse/releases/tag/v1.0.1) · [Installation](docs/INSTALL.md) · [Short checklist](docs/TESTING.md) · [Regression notes](docs/REGRESSION.md) · [Java comparison](docs/PARITY.md)

| Choose one build for each installation | Where it runs |
| --- | --- |
| `fABs-Undead-Apocalypse-Client-x64-Windows.zip` | Bedrock 1.26.60.5 with LeviLauncher, including locally hosted worlds |
| `fABs-Undead-Apocalypse-Server-x64-Windows.zip` | Bedrock Dedicated Server with the matching Windows server build of LeviLamina |

Both builds include the same Tissou 2.7 skins, masks and voices, Zombie Awareness blood, Undead Nights scream, animation support and gameplay code. The DLLs target different Bedrock runtimes. Keep the folder `mods/UndeadApocalypse`, DLL name, configuration and `/undead` commands unchanged. No separate resource download is needed.

**Installation matters.** Remove overlapping mob disablers from the world when using the built-in Overworld hostile filter. Mod-driven events run independently of `doMobSpawning` by default. Peaceful, player eligibility and spawn safety checks still apply. Destructive gameplay respects the world's damage rules. Test in a disposable world first.

**Spawn distances.** In ModMenuBE 0.3.0, use **Hordes** for surface hordes (70–75 blocks), underground hordes (50 blocks) and the active limit (80). **Behavior** controls ordinary encounters (32–48 blocks from Day 0). **General → Reset to Defaults** restores sliders across every tab. Select **Done** to save. Run `/undead spawning status` to see the live ranges and last measured distances. Spawn sites require loaded terrain. If a horde has no usable columns, increase simulation distance or adjust its range.

**Resource settings.** Use ModMenuBE on the client or the host JSON configuration. **Better Mob Animations (bundled)** adds motion to Tissou zombies, husks, drowned and zombie villagers by default. Turn on **Use Vanilla Skins, Animations & Sounds** and rejoin to disable all three overrides. Restart if cached. **Automatic external bridge** remains an option for compatible equipped packs. See [visual diagnostics and credits](docs/TISSOU.md). Check [the test scope](docs/REGRESSION.md) for features that still need gameplay verification.

## Build from source

Use PowerShell 7.3+, Visual Studio C++ tools, a Windows SDK, LLVM 22 with llvm-lib, xmake 3.1.3, Python 3, Pillow and CMake. Use short paths for XMAKE_GLOBALDIR and XMAKE_PKG_CACHEDIR.

```powershell
python -m pip install Pillow
python tools/check_tissou.py
./tools/build.ps1 -TaczSource 'C:/references/TACZ-Bedrock-1.2.0-beta.3.zip' -TargetType client
./tools/build.ps1 -TaczSource 'C:/references/TACZ-Bedrock-1.2.0-beta.3.zip' -TargetType server
```

The matching TACZ SDK is used at build time. TACZ is optional at runtime. The bundled assets are already prepared. To refresh them from the originals, use `tools/tissou.py`, `tools/import_assets.py` and `python tools/bake_motion.py --import-pack Better-Mob-Animations-1.18.mcpack`. See [the native workflow](.github/workflows/native.yml) for the three C++ suites and archive checks. The release job compares every shared file and verifies both downloads. It keeps checksums in CI artifacts. Local builds default to 1.0.1. For a stable release, add its notes under `docs/releases/vX.Y.Z.md` and push a matching `vX.Y.Z` tag on a commit titled `Release vX.Y.Z`. Regular pushes to main continue to publish development builds.

This is an unofficial project. Original recordings, art and animation assets belong to their creators. See [credits](docs/TISSOU-CREDITS.txt) and the [Java field inventory](docs/JAVA_FIELDS.md).
