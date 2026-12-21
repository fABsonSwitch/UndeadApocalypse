# Dev.18 in-game checks

Use a disposable Normal Survival Overworld with commands. TNT and breaking can damage builds. If Overworld Mob Disabler is active, allow **Vanilla Zombie**. The mod uses that actor for every horde role. These are expected results, pending in-game verification.

- [ ] **Start** — Run `/undead diagnose` twice. Look for dev.18, advancing ticks, eligible players and no suspension.
- [ ] **Day 0** — Before using spawn commands, check `/undead spawning status` outdoors. Expect an ordinary encounter, then roughly one per minute at stock settings. `/undead test spawning` checks the same route immediately.
- [ ] **Skins and voices** — Try `/undead visual test emissive` in darkness and spawn husks and drowned. Look for complete bodies, different skins and lit details. Switch **Use Vanilla Skins & Sounds** on, rejoin, check ordinary voices and models, then restore off. Restart if cached.
- [ ] **Stealth** — With no horde or fresh cues, crouch on wool outside contact distance. An ordinary zombie should lose live tracking. Approach in clear sight and aim at it with `/undead awareness inspect`.
- [ ] **Blood and gunfire** — Use `/undead test blood` on dry ground. Look for a static mark. Fire a TACZ shot elsewhere and move away quietly. Expect investigation of the old locations.
- [ ] **Random horde** — `/undead horde` should create actors, show one red message and play the personal scream once. Check `/undead status`. Use `/undead stop` if still active, then `/undead clear`.
- [ ] **Horde night** — `/undead next` should show Day 10 on a fresh calendar. `/undead night` tests three waves with about 30 seconds between deliveries. Check status, stop active waves and clear.
- [ ] **Stacking** — Stand on a three-block pillar. Run `/undead test stacking` and check `/undead stacking status` for supported lifts. Use `/undead performance cleanup` between scenarios.
- [ ] **TNT and breaking** — `/undead test demolition` should produce one TNT carrier on Day 0. Maintain clear sight at 3–4 blocks near a low wall. Check `/undead demolition status`. For `/undead test breaking`, enable **Horde Block Breaking** with mob griefing allowed and use a dirt barrier. Restore the setting afterwards.
- [ ] **Performance and multiplayer** — Check `/undead performance status` and `/undead test multiplayer` with a second player. Verify shared actors and one warning each. Finish with `/undead performance cleanup`.
