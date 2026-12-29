# Forensics and Tracking

Deaths leave marks. Player remains, NPC graves and bloodied ground can be inspected to learn **how long ago** someone died, **by what** (arrows, a blade, a beast's teeth, hunger), whether the **Rootrot** was there and **which way the killer's tracks lead**, never who it was. How much a reading shows depends on the **Tracking** skill and on many conditions at once. This page is an overview; the design is in [TDD 16: Forensics](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Forensics.md).

---

## How it plays

1. **Find a death site.** Player remains, an NPC's grave, or a marker where something died.
2. **Inspect it.** Use Inspect in the loot window, or press E on a grave or marker.
3. **Read the answer.** It comes as a notice and a chat line: an age, a cause, signs of the Rootrot, and a direction for the tracks. The compass can follow the trail.
4. **Skill shows more.** A skilled reader sees the exact time, the weapon class and family, how many attackers there were, the direction and distance, and trail signs only they can see. Each detail has its own threshold.
5. **Learn by doing.** Inspecting trains Tracking, fresh and hard sites most.

---

## Rules and numbers

How much a reading shows comes from many things together, with no flat odds: the Tracking skill, the site's age, rain and snow since, the ground, people who walked over it, the light, the killer's armour and stealth, and the Rootrot. Every weight and table is in Project Settings > DarkAge Forensics (`DAForensicsSettings.h`).

---

## How it works

- `UDADeathSiteSubsystem` records player deaths; `UDANpcDeathSiteRecorder` records NPC deaths (which become graves); `UDAEnemyForensicsSubsystem` records creature kills.
- `DAForensicsReading.h` turns a site and a reader into what they learn. `ADADeathMarker` and `ADATrailSign` are the things in the world a player can inspect and follow.
- The skill is `Skill_Tracking`.

---

## Saving

Death sites are saved in the `DADeathSites` world section, version 2 ([Server Persistence](Server-Persistence)).

---

## Tests

`DA.Gameplay.Forensics` (`WeaponsLeaveTheirWounds`, `DescriptionReadsTheSite`, `CompassFollowsTheMap`, `LedgerFindsPrunesAndCaps`, `SaveKeepsAgesAndRefusesDamage`), `DA.Gameplay.Forensics.Tracking`, `DA.Simulation.Graves.DeathBecomesAGrave` and `DA.Encounters.Forensics.CreaturesLeaveTheirMark`.

---

## Known gaps and open work

- Not yet tried in a running game.

---

## Related pages

- [Justice, Jail and Prison](Justice-Jail-and-Prison)
- [Skills and Progression](Skills-and-Progression)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
