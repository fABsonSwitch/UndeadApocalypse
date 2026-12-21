# Tissou 2.7 visual test guide

**Prerelease for Bedrock 1.26.60.5 x64 and LeviLamina 26.60.14.** The ZIP includes the DLL, Tissou skins and voices. Both targets use the same bundled resources. Offline conversion, registry and package checks cannot confirm what Minecraft draws.

## Bundled animations in dev.23

Choose **Appearance → Zombie animations → Better Mob Animations (bundled)** and restart if upgrading from an earlier mode. New installations use this automatically. Only the zombie, husk, drowned and zombie villager families receive these motions. The bundled files include 41 clips, six controllers and articulated models fitted to the Tissou textures. Both zombie villager identifiers are covered. The standalone animation pack is unnecessary. The Overworld hostile filter allows both zombie villager identifiers. Use `/undead visual spawn zombie_villager 1` on a clear flat floor. One Tissou base skin combines with seven biome outfits, fourteen profession layers and five badges. This family has no separate Tissou emissive mask.

Demolition zombies use intact arms so the carried charge has a visible hand. The mod marks its resource manifests hidden and promotes its own entries in the merged client stack. The **Use Vanilla Skins, Animations & Sounds** switch defaults off. Turning it on removes the Tissou visuals and voice packs from the next client stack while retaining blood and the original horde warning. Other active packs can supply their own skins or sounds in vanilla mode. No companion pack is required. No world settings are modified by this release.

Use **/undead assets status** after rejoining. The expected merged value is 7 with visuals and voices, 5 with voices muted and 4 in vanilla mode. Unknown or -1 means the hook has not observed that stack. These numbers do not verify rendering. If cached, restart Minecraft. Internal files remain accessible on disk. Menu visibility, priority, switching and every third-party combination require game testing.

The optional **Automatic external bridge** searches the active stack, including nonstandard entity file names, using Bedrock's resource API. It uses the selected animation bindings and can attach Tissou skin geometry to compatible zombie, husk and drowned skeletons. Arbitrary custom skeletons and layouts may be incompatible. The original animation pack provides the motion clips. Use `/undead assets priority` to see the active pack mask (Smooth Moves 1, Prizma 2, Actions & Stuff 4) and family mask (zombie 1, husk 2, drowned 4, villager 8). Bindings on unmatched custom bones may have no visible effect. No frostbite override is included. Audio comes from the source's matching events. It contains no distinct drowned recordings.

## Reading diagnostics

Use [the short checklist](TESTING.md) for game acceptance. The optional commands below isolate a specific appearance. Aim at an exposed actor and run **/undead visual inspect**. A published SkinId reports the requested slot. Fallback means client choice and multiplayer agreement remain unknown.

**/undead assets priority** shows base and merged masks. **/undead assets resolve** also reports cumulative read observations since process startup. The family bits are zombie 1, husk 2, drowned 4, villager v2 8 and legacy villager 16. The separate asset bits represent controller files 1, rigs 2, base PNGs 4, mask resources 8, voices 16 and warning 32. Zero means no observed read on the supported hooks. Engine caches and other loaders may bypass these hooks. The supplied counter covers replacement bytes. The loader counter only covers the exported paired-resource overload. Neither verifies pixels, audible playback or a specific shader.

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
- [ ] Test Actions & Stuff 1.13 separately with the original pack active below UA in priority and mode 3 selected, then try Smooth Moves separately. Check first-person TACZ hands and the player skin. The included bridge adapts the zombie and husk base rigs and keeps the owner's animation scripts. Alternate special rigs, death effects, drowned and villager Marketplace motions have no dedicated bridge.
- [ ] Verify vanilla mode on the same profile, including normal zombie sounds and multiplayer synchronization.

## Settings and recovery

The main vanilla switch takes effect on resource stack rebuild. Restart after changing individual presentation settings. Enable Tissou Textures is on by default. Use Vanilla Skins overrides it. Existing saved settings take precedence. Husk, drowned and zombie villager switches work independently. Original emissive masks and Missing Limbs default on. Visual Logging adds rate-limited diagnostic output. Keep Publish Skin Id on for native selection. Mode 0 checks for compatible active animation packs. Mode 1 uses the bundled animations. Mode 2 pairs the Tissou appearance with standard motion. Mode 3 uses the included bridge with the original Actions & Stuff pack enabled. Mode 4 only replaces one static adult texture each for zombie, husk and drowned. Use Vanilla Skins, Animations & Sounds to bypass Tissou visuals and voices while retaining gameplay, the original scream and blood.

For missing skins check version, pack status, priority and the content log before changing worlds. Restart after changing settings. If the game cannot start, close Minecraft, move the new folder outside mods and restore the previous complete folder. Keep the original backup until load, join and save checks pass.

## Audio and gameplay regression

**/undead sound test** requests a positional zombie voice. Natural voices use Bedrock events, with 195 ambient, 99 hurt and 10 death references for zombies. The Java event list lacks six referenced files (say130, 131, 138, 143, 144 and 145). A separate hurt3 clip is present in the original mob directory. A malformed legacy sounds JSON is excluded. Both zombie villager identifiers use the same twelve Tissou clips, including their own five footsteps. There are 340 source clips assigned to events and ten accessible manually with **/playsound** using ua.tzp.mob.husk.wood, ua.tzp.mob.husk.woodbreak, ua.tzp.mob.zombie.infect, ua.tzp.mob.zombie.metal and ua.tzp.mob.zombie.zombiedeath. No second native voice plays on top of a normal event.

- [ ] Verify one announcement and one warning per delivered wave, counters, stop and clear, night waves and progression. The original warning uses a native sound packet at 120% by default. Check blood, gunfire detection, movement and stacking using [the gameplay checklist](TESTING.md).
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

The previous small experimental renderer is replaced by four family registries, segmented arrays of at most 64 entries, original masks, layered clothing, the shared asset library and native diagnostics. Horde scheduling and gameplay budgets are unchanged. The DLL uses LeviLamina's mod resource directory. It observes the client stack and lets Bedrock resolve animation, materials and textures. No native per-frame disk reads or texture cache are added. Actual GPU residency is controlled by the game.

The converter extends the They March 64×32 top-half rig to a 64×64 UV grid. It binds the bottom clothing boxes separately, mirrors the shared zombie and husk limbs and assigns independent drowned left arm and leg boxes at (32,48) and (16,48). The four 128×128 skins retain their native pixels. Mask and base use the same UV origins. The bundled zombie villager rig uses Bedrock v2 clothing coordinates and the articulated animation skeleton. Alpha-tested materials can clip semitransparent pixels differently from Java.

The library directory contains registry.json, summary.json and audit.zip with assets.json indexed by every original path. The source has 3,949 files and 20 directory entries. Unmapped content includes an orphan _e.png, seven living-villager images, Thumbs.db and the original pack icon. The alternate zombie48 (2) image has no corresponding mask. Ten -e suffixes and one _e_e suffix are resolved explicitly. Missing masks remain unlit. See [credits](TISSOU-CREDITS.txt).

For a new import install Python 3 and Pillow, then run the following from the repository root. Use the original ZIP and They March archive. Review new unmatched entries, layout and counts, then extend tests before publishing a different revision.

~~~text
python tools/tissou.py TZP_1.20.1_2.7.zip --reference They_March_FINAL_v1.0.0_Video_Ready_Stability_Hotfix.mcaddon
python tools/check_tissou.py --source TZP_1.20.1_2.7.zip
~~~

The compiler never extracts the reference behavior pack. It compares the classic format, checks enhanced visibility bindings and uses compatible rig and animation references. Assets are verified against the archived source by path, digest and decoded pixels. Both targets consume the same prebuilt visual library and integration assets.
