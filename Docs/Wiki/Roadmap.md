# Roadmap

This page lists what is genuinely left to do on `master`: work the code or the design documents still call open, steps that can only be done in the editor on the PC, and known bugs. It replaces the old list of open pull requests: on 2026-12-24 [#221](https://github.com/Raio-Core/DA/pull/221) brought every open pull request onto `master` in one built merge, so that list emptied. Snapshot: 2026-12-29, `master` at [`ceb524d`](https://github.com/Raio-Core/DA/commit/ceb524d). Pull requests opened since then are on [GitHub](https://github.com/Raio-Core/DA/pulls). What has already landed is in the [Version History](Version-History) and the [Changelog](Project-Changelog).

---

## Where things stand

- Every system on this wiki is on `master`. `DAEditor` and `DA` build on Windows with Unreal Engine 5.9, and the last stated run of `Automation RunTests DA.` passed 895 of 895 (on #225's build, 2026-12-28).
- Not tried yet: a packaged `DAServer` with `DAClient`, several players at once, and playing the combined game from start to end. Many systems were written and tested in code but have not been walked through in a running game since #221. A playtest is the most useful next step.

---

## Known bugs

- **Market stalls drop maker's marks and quality.** Crafted gear listed at a stall loses its maker's mark and craft quality, even if the seller takes it back. It comes from stall wear and quality effects meeting in #221 and needs its own fix before players use stalls ([Player Market Stalls](Player-Market-Stalls)).

---

## Editor steps to do on the PC

These need the editor and the purchased packs, which are not in the repository.

1. **Re-run `place_settlements.py`** in `Lvl_SunderedReach` so the placed settlements match the current site file (75 sites). Don't use `scripts/run-editor-scripts.ps1` for this on the current map: it reruns the script with the level open and can undo map work.
2. **Spent-state art:** run `scripts/editor/dress_spent.py make`, then `scan` and `apply`, and commit the six `SM_DA_` spent meshes. Placeholder art and living stations are already applied; re-run `dress_placeholders.py scan` and `apply` after adding packs ([Placeholder and Living Art](Placeholder-and-Living-Art)).
3. **Pack materials:** run `scripts/editor/mark_pack_materials.py` once, or some scenery stays grey and players stay mannequins.
4. **Public works:** place `ADAPublicWorkSite` actors (bridges, fords, mills, wells, salt trenches) on the map ([Public Works and Sabotage](Public-Works-and-Sabotage)).
5. **Village tells:** place `ADAVillageTellAnchor` actors and assign their smoke effects, bell sound and the cross and salt ring meshes (the code marks these `TODO(art)`) ([Village Health Tells](Village-Health-Tells)).
6. **Data assets made by scripts:** run `build_combat_feedback.py`, `build_renown_settings.py` and `build_music_set.py` with the editor closed, then commit the assets they create. Until they exist the code uses its built-in defaults.
7. **World Partition:** `scripts/partition-world.ps1` converts the Sundered Reach to streamed chunks; it has not been run on the current map.

---

## Open work in code and design

### Law, crime and PvP

- **NPC guards don't fight or arrest yet.** There is no guard combat AI, so the law can't take anyone in by itself. `GetLawResponse` and `TryArrest` are ready for it (`Docs/TDD/26-Justice-Jail-and-Prison.md`).
- **Sabotage doesn't raise infamy yet.** Each kind of sabotage has a base infamy value and reports its result, but nothing passes it to `RecordCrime` ([Public Works and Sabotage](Public-Works-and-Sabotage)).
- **Justice questions still open** in TDD 26: how long is too long in prison and whether repeat offenders get more; whether players can work as prison guards; whether underworld standing ever goes down; what happens to a prisoner who logs out. Prison sites, gear, arrest instead of kill and assault are now designer options.
- **PvP skill gains past about level 50:** players are rated partly by health, so PvP stops teaching skills high up ([Skills and Progression](Skills-and-Progression)).

### Death and permadeath

- Permanent death and deathwards are design and data only. `UDADeathWardSubsystem` is a stub, and the places to hook it in are marked `TODO(Permadeath)` in `DACombatHit.cpp`, `DACharacterBase.cpp` and `DADeathWardSubsystem.cpp` (`Docs/TDD/20-Permadeath-And-Wards.md`).
- Shade, Scars and the novice shield from `Docs/TDD/24-Death-As-Currency.md` are not built. The Scars replace the flat stat loss in TDD 20 and should ship with it.

### Anti-cheat

- `UDAAntiCheatSubsystem` has stub checks that always allow. The places that should call them are marked `TODO(AntiCheat)`: hits, market orders, bag changes, skill gains and client moves (`Docs/TDD/19-AntiCheat.md`).

### World and content

- The site file has no `ruin` sites, so the four lore bosses never spawn in the Sundered Reach on their own ([Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)).
- No market region assets or volumes are placed in content, so regional markets can't open on the map ([Regional Markets and Coin](Regional-Markets-and-Coin)).
- No territory or siege objective actors are placed, so sieges can't happen on the current map ([Guild Territory and Sieges](Guild-Territory-and-Sieges)).
- Horses can't be ridden yet ([Wildlife and Animals](Wildlife-and-Animals)).
- The one-year world test numbers in the docs need a fresh run on the 75-site world ([One-Year World Test](One-Year-World-Test)).

### Long-term design (documents only)

These are proposals, not decisions: [player authority](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/22-Player-Authority.md) (offices and laws), the [forever game](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/21-Forever-Game.md), [long-tail progression](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/23-Long-Tail-Progression-And-Persistence.md) (study branches and heirs) and [soul of the maker](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/18-Soul-Of-The-Maker.md).

---

## Direction

The owner's design for DarkAge is described in [Vision and Design Pillars](Vision-and-Design-Pillars). With the open branches merged, the broad order now is:

1. **Playtest the combined game** on the PC, with a dedicated server and two clients, and fix what breaks.
2. **Finish the editor steps** above so the map shows what the code can already do.
3. **Close the loops the code leaves open:** guard AI and arrests, sabotage infamy, the stall quality bug, permadeath and deathwards, anti-cheat checks.
4. **Fill the world:** boss lairs, market regions, siege objectives.

---

## Related pages

- [Version History](Version-History)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Build and Test Guide](Build-and-Test-Guide)
- [Home](Home)
