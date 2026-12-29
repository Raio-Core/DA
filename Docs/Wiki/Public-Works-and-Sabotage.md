# Public Works and Sabotage

Bridges, fords, watermills, wells and salt trenches are **public works** that wear down and break, and that anyone can help mend. Players and villagers give materials and coin toward a repair; a standing work keeps a crossing open, makes bread cheaper, keeps a well clean or holds the Rootrot back. Outside sieges, players can also **sabotage** them, with every rule a designer option. Everything is decided on the server. This page is an overview; the design is in [TDD 17: Public Works](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/17-Public-Works.md).

---

## How it plays

1. **A work wears down.** Everyday wear (faster in winter), seeded floods, raids and sieges cost it integrity. A worn work still works, but weaker.
2. **It breaks.** A broken bridge or ford closes the crossing; a broken well fouls the region's water and makes villagers feel unsafe.
3. **A repair round opens.** The site asks for materials and coin. Players give from their bags and purse through `UDAPublicWorksComponent`; villagers chip in from their own spare coin and goods but keep a reserve.
4. **A full round restores it.** A broken work only comes back when a repair round is finished; partial gifts never lift it part of the way.
5. **Standing works help the region.** A watermill lets households get more bread from their grain, so bread is cheaper there; a salt trench holds the Rootrot back.

### Sabotage

1. **Choose what to do** (`EDAPublicWorkSabotageKind`): smash it (loud, integrity lost now), steal materials or coin pledged to an open repair, poison it (a well by default; needs a poison), secretly weaken its supports so wear and floods hit harder until villagers find it, or jam it so it stops for some hours.
2. **The place decides if it is allowed** (`EDAPublicWorkSabotageAccess`): forbidden, allowed and a crime when seen, or allowed and no crime (lawless wilds, your own guild's works, a declared siege). This is set per zone tier, per faction land, for the guild holding the territory and during a running siege.
3. **Two contests decide how it went and who saw.** Smooth curves over the saboteur's skills, tools, care, light, weather, people about, guards, the village's alertness, the work's material and soundness, armour noise and the saboteur's name. There are no flat odds.
4. **The world answers.** Harm moves faction standing and shakes villagers. Villagers clear jams, cleanse poison and in time find hidden weakening.

---

## How it works

- `ADAPublicWorkSite` is a work placed in the level; `UDAPublicWorksSubsystem` (server) keeps every work's integrity, repair rounds and effects; `FDAPublicWorks` holds the pure rules. Kinds: Bridge, Ford, Watermill, Well, SaltTrench and Other (`EDAPublicWorkKind`).
- `UDAPublicWorksSabotageSubsystem`, `UDAPublicWorksSabotageComponent` and `FDAPublicWorksSabotage` handle sabotage. Materials (Timber, Stone, Earthwork, Iron) change how hard each kind is.
- Coin and items are checked by the server and conserved: they only move between players, villagers and the work, and thefts are counted.

---

## Data assets, settings and content

- Project Settings > DarkAge Public Works (`UDAPublicWorksSettings`).
- Project Settings > DarkAge Public Works Sabotage (`UDAPublicWorksSabotageSettings`).

---

## Saving

`DAPublicWorks` world section, version 2, and `DAPublicWorksSabotage`, version 1 ([Server Persistence](Server-Persistence)).

---

## Tests

`DA.Livelihoods.PublicWorks` (for example `BrokenBridgeIsRepairedOnlyByAFullRound`, `VillagersPayTowardRepairsAndKeepTheirReserve`, `WearFollowsSeasonsAndFloodsAreSeeded`, `MillWellAndTrenchEffects`, `SaveRoundTripsAndRefusesDamage`) and `DA.Livelihoods.PublicWorks.Sabotage`.

---

## Known gaps and open work

- **Sabotage doesn't raise infamy yet.** The sabotage subsystem builds a crime report with a suggested infamy and offers a crime sink for it (`SetCrimeSink`), but nothing connects that sink to `UDAInfamySubsystem::RecordCrime`, so seen sabotage only reaches the log and the `OnSabotageNative` event.
- No public work sites are placed on the map yet; they need placing in the editor.
- Not yet tried in a running game.

---

## Related pages

- [Justice, Jail and Prison](Justice-Jail-and-Prison)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Village Health Tells](Village-Health-Tells)
- [Farms and Food](Farms-and-Food)
- [Living Towns](Living-Towns)
