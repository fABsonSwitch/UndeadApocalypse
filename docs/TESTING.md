# Dev.19 in-game checks

Use a disposable Normal Survival Overworld with commands. TNT and breaking can damage builds. If Overworld Mob Disabler is active, allow **Vanilla Zombie**. The mod uses that actor for every horde role. These are expected results, pending in-game verification.

- [ ] **Start** — Run `/undead diagnose` twice. Look for dev.19, advancing ticks, eligible players and no suspension.
- [ ] **Day 0** — Before using spawn commands, check `/undead spawning status` outdoors. Expect a first attempt immediately, then an average of one per eligible minute. Use `/undead spawning rate` for the chance. `/undead test spawning` checks the same route immediately.
- [ ] **Skins and voices** — Try `/undead visual test emissive` in darkness and spawn husks and drowned. Look for complete bodies, different skins and lit details. Switch **Use Vanilla Skins & Sounds** on, rejoin, check ordinary voices and models, then restore off. `/undead assets status` should show merged 7 → 4 → 7. Restart if cached.
- [ ] **Stealth** — With no horde or fresh cues, crouch on wool outside contact distance. An ordinary zombie should lose live tracking. Approach in clear sight and aim at it with `/undead awareness inspect`.
- [ ] **Blood and gunfire** — Use `/undead test blood` on dry ground. Look for a static mark. Fire a TACZ shot elsewhere and move away quietly. Expect investigation of the old locations.
- [ ] **Random horde** — `/undead horde` should create actors, show red **A horde has appeared!** and play the personal scream once (public build uses the raid horn). Check `/undead status`. Use `/undead stop` if still active, then `/undead clear`.
- [ ] **Horde night** — `/undead next` should show Day 10 on a fresh calendar. Preview sunset with `/undead test announcement warning`. At night use `/undead night` for three waves about 30 seconds apart. Expect one red arrival and warning sound per wave. Try a bed after the last wave. `/undead test sleep` should still show blocked until dawn or `/undead stop`.
- [ ] **Stacking** — Stand on a three-block pillar. Run `/undead test stacking` and check `/undead stacking status` for supported lifts. Use `/undead performance cleanup` between scenarios.
- [ ] **TNT and breaking** — `/undead test demolition` should produce one TNT carrier with visible hands even on Day 0. Maintain clear sight at 3–4 blocks near a low wall. Check `/undead demolition status`. For `/undead test breaking`, enable **Horde Block Breaking** with mob griefing allowed and use a dirt barrier. Restore the setting afterwards.
- [ ] **Performance and multiplayer** — Check `/undead performance status` and `/undead test multiplayer` with a second player. Verify shared actors and one warning each. Finish with `/undead performance cleanup`.
