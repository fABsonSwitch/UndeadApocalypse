# Undead Apocalypse

Native Windows x64 development build for the LeviLamina 26.60.14 Bedrock 1.26.60.5 client and integrated server. The native DLL builds locally. Game and multiplayer verification are pending.

- [Development downloads](https://github.com/fABsonSwitch/UndeadApocalypse/releases) — use the highest dev number with a successful native run.
- [Tissou library, renderer diagnostics and test commands](docs/TISSOU.md)
- [Installation and operator commands](docs/INSTALL.md)
- [Installation and test protocol](docs/TESTING.md)
- [Dev.20 changes, regression evidence and known limitations](docs/REGRESSION.md)
- [Parity, limitations and benchmark](docs/PARITY.md)
- [Java reference fields](docs/JAVA_FIELDS.md)

## Build

Use a short checkout path, PowerShell 7.3+, Visual Studio C++ tools, Windows SDK, LLVM 22 including llvm-lib, xmake 3.1.3, Python 3 and CMake. Long xmake package directories may exceed Windows path limits. Use a short XMAKE_GLOBALDIR and XMAKE_PKG_CACHEDIR.

```powershell
python -m pip install Pillow
python tools/check_tissou.py
cmake -S . -B build-tests
cmake --build build-tests --config Release
ctest --test-dir build-tests -C Release --output-on-failure
./tools/build.ps1 -TaczSource 'C:/references/TACZ-Bedrock-1.2.0-beta.3.zip'
python tools/check_package.py dist/UndeadApocalypse-v0.1.0-dev.local-windows-x64.zip
```

Set CMake UA_JSON_INCLUDE to the directory containing nlohmann/json.hpp 3.12.0 for the third suite testing checkpoints, validation and resource-mode switching. The native workflow demonstrates this. The public build extracts only SDK headers from the specified source archive and links a delay import from tools/tacz.def. The native DLL requires LeviLamina. The exact TACZ version is checked before listening to its events. With dumpbin on PATH, tools/check_imports.ps1 -Instance PATH compares the built DLL to an installed test instance without loading either DLL.

## Personal import

Install Pillow for reading UV and mask coverage. Run from the repository root after building. The personal ZIP is self-contained apart from the installed loader and optional mods. Do not upload local/ or private archives.

```powershell
python tools/check_tissou.py --source 'C:/references/TZP_1.20.1_2.7.zip'
$un='C:/references/UndeadNights-3.0.0-Fabric-mc26.4.jar'
$za='C:/references/zombieawareness-neoforge-1.21.0-1.13.2.jar'
python tools/package.py --private --undead $un --awareness $za
python tools/check_package.py local/UndeadApocalypse-v0.1.0-dev.local-personal-windows-x64.zip --undead $un --awareness $za --source 'C:/references/TZP_1.20.1_2.7.zip'
```

The public ZIP includes Tissou's textures and voices with permission supplied by the project owner. Keep Use Vanilla Skins off for the complete visual library. See [the visual guide](docs/TISSOU.md) for regeneration, diagnostic commands and release limitations. For the personal animation bridge, pass the same local Actions & Stuff 1.13 archive with --actions to both package tools. Use Python tools/audit.py with the reference directory and JDK 27 javap on PATH to regenerate the field inventory.

## Changes since 16c5f13

Added a timed wave director, spatial awareness, native world lifecycle and spawn adapter, optional weapon listeners, persistent checkpoints, host controls, generated ModMenuBE configuration, private resource import, three C++ test programs and package checks. See the parity table before using any feature in a recording.
