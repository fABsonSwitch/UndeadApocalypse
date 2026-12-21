# Tissou 2.7 visual test guide

**Prerelease for Bedrock 1.26.60.5 x64 and LeviLamina 26.60.14.** The ZIP includes the DLL, Tissou skins and voices. The repository's **UndeadApocalypse — Tissou Visual Parity** mcpack is for developer comparisons in isolation. Never run both copies together. Offline conversion, registry and package checks cannot confirm what Minecraft draws.

## Internal pack update from dev.16

The mod marks its resource manifests hidden and promotes its own entries in the merged client stack. The **Use Vanilla Skins & Sounds** switch defaults off. Turning it on removes the Tissou visuals and voice packs from the next client stack while retaining blood and the personal horde warning. Other active packs can supply their own skins or sounds in vanilla mode. Remove the temporary priority workaround and Day Guard from the test world's active packs if previously enabled. No world settings are modified by this release.

Use **/undead assets status** after rejoining. The expected merged value is 7 with visuals and voices, 5 with voices muted and 4 in vanilla mode. Unknown or -1 means the hook has not observed that stack. These numbers do not verify rendering. If cached, restart Minecraft. Internal files remain accessible on disk. Menu visibility, priority, switching and every third-party combination require game testing.

Automatic mode checks active client definitions at standard paths for compatible animation scripts and recognizes the supplied Actions & Stuff UUID for the personal bridge. It leaves global animations and player resources untouched. Smooth Moves, Prizma and other packs using different rigs, obfuscated paths or custom controllers can fall back to standard motions. No frostbite override is included. Audio comes from the source's matching events. It contains no distinct drowned recordings.

## First five minutes

Use a disposable, flat Overworld on Normal with commands enabled. Start with other animation and mob texture packs disabled. Use a clear, dry, level floor with at least 8 blocks ahead. Look toward the horizon. For long inspections use Creative, then Survival for combat.

- [ ] Run `/undead version`, `/undead assets status`, `/undead assets count` and `/undead assets validate`. Check for three packs seen, standard mode, masks on, the counts below and a passing registry. The stack hook observes names at resource initialization. Unknown means no observation. Seen cannot establish which pack won a conflicting entity definition.
- [ ] Use the four spawn commands below. Walk around each mob. Check head, body, clothes, hands, legs, feet and back. Reject a floating head, white body, invisible mob, purple texture or wrong limb. Try a normal spawn egg too.
- [ ] Aim at each mob and use **/undead visual inspect**. Confirm the assigned number and published SkinId. A fallback means the server cannot guarantee the requested appearance or multiplayer agreement. Stop the numbered checks if it appears.
- [ ] Use **/undead visual test emissive** in a dark room. Compare against a torch and against the same test with masks disabled after restart. Use **/undead visual test limbs** for an intact and an armless mob.
- [ ] Record **/undead assets errors**, the content log, version, renderer and a front/back screenshot for failures. The error counter measures failed publication attempts. Each actor can contribute several attempts.

~~~text
/undead visual spawn zombie 10
/undead visual spawn husk 1
/undead visual spawn drowned 15
/undead visual spawn zombie_villager 1
~~~

Replace the last number with any slot in the table. IDs are one-based. The final three regular zombie slots are the unnumbered OptiFine skin, the separate zombie48 (2) image and the unnumbered textures skin. For husks and drowned, slot 1 is the unnumbered OptiFine skin and the last slot is the textures copy.

| Family | Source slots | Distinct mapped appearances | Paired masks | With visible mask pixels |
|---|---:|---:|---:|---:|
| Zombie | 1,634 | 1,591 | 1,633 | 1,616 |
| Husk | 101 | 100 | 101 | 92 |
| Drowned | 51 | 50 | 30 | 30 |
| Zombie villager | 1 base | 1 base plus 26 overlays | 0 | 0 |

All 1,787 slots are represented in the generated client definitions. The runtime count of active, correctly rendered appearances is unverified. Standalone uses an initialization roll per client entity. The native selector mixes the persistent actor ID and family, rejects modulo bias and samples distinct mapped appearances uniformly. Duplicate slots remain addressable. The source contains no explicit selection weights or custom animation/model files. Slots are persisted in ua_tzp2_ tags. The DLL only publishes to an available integer SkinId owned by the mod or at the vanilla default. It never writes biome, job or gameplay variant fields. A different family gets a new assignment. An unavailable or occupied slot leaves a local roll that can change on reconnect or chunk reload.

## Operator commands

Run each line separately. Test mobs have the tag ua_visual_test. The last command removes only tagged samples. It will drop any loot allowed by world rules.

~~~text
/undead visual test random
/undead visual test white
/undead visual test yellow
/undead visual test single
/undead visual test none
/undead visual test armless
/undead visual test limbs
/undead visual test emissive
/undead visual test left
/undead visual test right
/undead visual test body
/undead visual inspect
/undead sound test
/kill @e[tag=ua_visual_test]
~~~

White uses zombie 10, gold uses 272, single uses 8, none uses 539 and armless uses 444. Single-eye detection checks one lit half of the face. Colour classes are diagnostic approximations with original pixels unchanged. The supplied zombie and husk layout uses one shared arm box. Eight skins have both arms transparent. The left-only and right-only tests should report no eligible source. The drowned body test should also report no match. All 30 lit drowned masks are confined to the head. Both original drowned outer images are transparent. The identical transparent layer is retained without a draw pass.

## Renderers, animation and persistence

- [ ] Repeat dark-room and daylight tests in Standard, Vibrant Visuals, Arke and Bliss. Record the exact shader version. Check eyes from the front and side, while hurt and underwater. Check for a non-glowing torso and an unlit control. The separate full-bright pass uses the original RGBA mask on slightly expanded geometry. MERS emission uses the They March strength of 72 scaled by mask alpha. Bloom depends on the renderer. No dynamic lights are added.
- [ ] Compare zombie 1, 64, 65, 1021, 1631, 1633 and 1634, husk 101 and drowned 51. Check controller boundaries, high-resolution detail and back faces. Try movement, idle, swimming, trident throws, attacks, climbing, stacking, armour and held items. Check for detached sleeves and weapons on zombie 444. Arm and item bones are hidden where appropriate. Separate third-party armour and attachables may ignore these visibility rules. Equipment and combat are unchanged.
- [ ] Temporarily turn off Remove Baby Undead to test babies. Restore the setting after testing. The standard skeleton uses legacy body proportions and Bedrock baby head animation. The newer dedicated baby mesh and armour proportions may differ.
- [ ] Compare naturally spawned, spawner, command, egg, converted and horde mobs. Name an adult to prevent despawn. Inspect it before and after walking out of range, saving and reopening. Compare skin, clothing and IDs with a joining player using the same build and settings, then reconnect. Verify zombie to drowned, husk to zombie and curing.
- [ ] Compare zombie villager babies, biomes, professions and badges. Biome order is plains, desert, jungle, savanna, snow, swamp, taiga. Profession order is unskilled, farmer, fisherman, shepherd, fletcher, librarian, cartographer, cleric, armorer, weaponsmith, toolsmith, butcher, leatherworker, mason (Bedrock stonemason), nitwit. Trade tiers 0–4 select stone, iron, gold, emerald, diamond for employed adults. Some zombies expose no previous tier and may show stone. Full hats hide the biome helmet and brim. Partial butcher hats retain them. Legacy zombie villagers map farmer, librarian, priest, smith and butcher to farmer, librarian, cleric, armorer and butcher without badges.
- [ ] Test Actions & Stuff 1.13 separately with the original pack active below UA in priority and mode 3 selected, then try Smooth Moves separately. Check first-person TACZ hands and the player skin. The local bridge adapts the zombie and husk base rigs and keeps the owner's animation scripts. Alternate special rigs, death effects, drowned and villager Marketplace motions have no dedicated bridge. The public ZIP and standalone pack use standard motions.
- [ ] Try the diagnostic mcpack alone in a separate unmodded profile at highest priority. Disable overlapping entity packs. Basic textures and sounds must work without the DLL. The standalone profile has no native commands, saved selections or multiplayer synchronization.

## Settings and recovery

The main vanilla switch takes effect on resource stack rebuild. Restart after changing individual presentation settings. Enable Tissou Textures is on by default. Use Vanilla Skins overrides it. Existing saved settings take precedence. Husk, drowned and zombie villager switches work independently. Original emissive masks and Missing Limbs default on. Visual Logging adds rate-limited diagnostic output. Keep Publish Skin Id on for native selection. Mode 0 checks for compatible active animation packs. Modes 1 and 2 use the standard renderer. Mode 3 uses the local bridge if present, otherwise standard. Mode 4 only replaces one static adult texture each for zombie, husk and drowned. Use Vanilla Skins to bypass visual changes while retaining gameplay, audio and blood.

For missing skins check version, pack status, priority and the content log before changing worlds. Restart after changing settings. If the game cannot start, close Minecraft, move the new folder outside mods and restore the previous complete folder. Keep the original backup until load, join and save checks pass.

## Audio and gameplay regression

**/undead sound test** requests a positional zombie voice. Natural voices use Bedrock events, with 195 ambient, 99 hurt and 10 death references for zombies. The Java event list lacks six referenced files (say130, 131, 138, 143, 144 and 145). A separate hurt3 clip is present in the original mob directory. A malformed legacy sounds JSON is excluded. There are 335 source clips assigned to corresponding events and 15 accessible manually with **/playsound** using ua.tzp.mob.husk.wood, ua.tzp.mob.husk.woodbreak, ua.tzp.mob.zombie.infect, ua.tzp.mob.zombie.metal, ua.tzp.mob.zombie.zombiedeath and ua.tzp.mob.zombie_villager.step. No second native voice plays on top of a normal event.

- [ ] Verify each horde announcement, a single warning, counters, stop and clear, night waves and progression. The original Undead Nights scream and Zombie Awareness blood PNG remain personal-only. The separate personal warning uses a native sound packet at the configured 115% default. Check blood, gunfire detection, movement and stacking using [the gameplay checklist](TESTING.md).
- [ ] Compare dev.15 and this build in the same disposable conditions at 1, 10, 24, 100 and 250 mobs within configured limits. Record frame time, memory, loading and remote-player results for one or more waves, after 30 minutes, after chunk unload and after rejoining. Use the cleanup command between runs. Test higher caps only in a separate copy. The offline selector benchmark excludes graphics, AI, network, file loading and engine caches.

~~~text
/undead test announcement random
/undead test announcement warning
/undead test announcement night
/undead test sound
/undead horde
/undead status
/undead stop
/undead clear
/undead night
/undead next
/undead progression awareness
/undead progression spawning
/undead test stacking
/undead test climbing
/undead test performance 24
/undead performance status
/undead performance cleanup
~~~

### Offline timing sample

A local Release build selected appearances for 2,000 batches at each size. The previous 1,633-slot hash and the new regular zombie pool took the following total microseconds on one run. Re-run storage_tests with a staged library directory to reproduce. These figures measure CPU selection only and vary by machine.

| Actors per batch | Previous | New |
|---:|---:|---:|
| 1 | 8 | 8 |
| 10 | 80 | 80 |
| 24 | 196 | 219 |
| 100 | 828 | 847 |
| 250 | 2,019 | 2,168 |
| 500 | 4,204 | 4,205 |

## Conversion and change record from dev.15

The previous small experimental renderer is replaced by four family registries, segmented arrays of at most 64 entries, original masks, layered clothing, a standalone diagnostic pack and native diagnostics. Horde scheduling and gameplay budgets are unchanged. The DLL uses LeviLamina's mod resource directory. It observes the client stack and lets Bedrock resolve animation, materials and textures. No native per-frame disk reads or texture cache are added. Actual GPU residency is controlled by the game.

The converter extends the They March 64×32 top-half rig to a 64×64 UV grid. It binds the bottom clothing boxes separately, mirrors the shared zombie and husk limbs and assigns independent drowned left arm and leg boxes at (32,48) and (16,48). The four 128×128 skins retain their native pixels. Mask and base use the same UV origins. The villager uses the Bedrock v2 rig. Alpha-tested materials can clip semitransparent pixels differently from Java.

The library directory contains registry.json, summary.json and audit.zip with assets.json indexed by every original path. The source has 3,949 files and 20 directory entries. Unmapped content includes an orphan _e.png, seven living-villager images, Thumbs.db and the original pack icon. The alternate zombie48 (2) image has no corresponding mask. Ten -e suffixes and one _e_e suffix are resolved explicitly. Missing masks remain unlit. See [credits](TISSOU-CREDITS.txt).

For a new import install Python 3 and Pillow, then run the following from the repository root. Use the original ZIP and They March archive. Review new unmatched entries, layout and counts, then extend tests before publishing a different revision.

~~~text
python tools/tissou.py TZP_1.20.1_2.7.zip --reference They_March_FINAL_v1.0.0_Video_Ready_Stability_Hotfix.mcaddon
python tools/check_tissou.py --source TZP_1.20.1_2.7.zip
~~~

The compiler never extracts the reference behavior pack. It compares the classic format, checks enhanced visibility bindings and uses compatible rig and animation references. Assets are verified against the archived source by path, digest and decoded pixels. Public packaging consumes the prebuilt diagnostic pack. The optional personal build reads Actions & Stuff only from the owner's supplied archive.
