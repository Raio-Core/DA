# Living Chronicle

The Living Chronicle is the Sundered Reach's memory of what players have done. When a party brings down a boss, a hunter collects the price on an outlaw's head, a guild plants its banner on unowned land, or a siege ends, the server writes a short entry into a world-wide log. Townsfolk then retell those deeds in their dialogue ("Folk still speak of Aldric and 3 others bringing down ... in ..."), own region first, so the world talks about real player-made history rather than only scripted rumours.

The system is split across two modules because of module boundaries: `UDAChronicleSubsystem` in **DASimulation** holds the log, saves it and serves story lines to dialogue, but cannot see enemies, guilds or infamy; `UDAChronicleRecorder` in **DALivelihoods** sees those systems and does the writing. Everything is server-only.

---

## How it plays

1. **A deed happens** on the server:
   - a boss (an enemy whose definition is a `UDABossDefinition`) dies with at least one player among the participants,
   - an eligible hunter claims a bounty on another player,
   - a guild claims unowned territory,
   - a siege ends (attackers take the keep, or defenders throw them back).
2. **The recorder writes it**, unless that kind is switched off in Project Settings, or the same deed by the same people was already written within the last 72 world hours.
3. **Place and faction** are filled in: the boss's spawn region if it had one, otherwise the nearest settlement to where it happened, and that settlement's faction.
4. **Townsfolk retell it.** When a player talks to an NPC, the server picks the two chronicle entries that best fit that NPC (same region first, then same faction, then milestones, then newest). If the NPC has fewer than two personal memories left to tell, one of those two lines is spoken as a Memory topic line.
5. **The log remembers.** Up to 256 deeds are kept and saved with the world. When the log is full, the oldest ordinary entry is forgotten first; milestone deeds (by default boss kills, fallen keeps and wars won) are forgotten only when nothing else is left.

Example lines (from `FDAChronicleLog::FormatStoryLine`):

| Kind | Line |
| --- | --- |
| `BossSlain` | "Folk still speak of {actor} bringing down {subject} in {place}." |
| `KeepClaimed` | "{actor} raised their banner over {subject} in {place}." |
| `KeepFallen` | "Word came from {place} that {subject} fell to {actor}." |
| `MasterworkForged` | "The forges of {place} rang when {actor} stamped {subject}." |
| `BountyClaimed` | "{actor} collected the price on {subject}'s head near {place}." |
| `TownFallen` | "Dark news: {subject} in {place} was lost to {actor}." |
| `TownReclaimed` | "{actor} cleared {subject} and relit the hearths of {place}." |
| `WarWon` | "At {place}, {actor} carried the field against {subject}." |
| `HeroicFeat` | "Travellers tell of {actor} and {subject} in {place}." |

`{place}` is the region's display name from `FDAWorldNames` (World.json), or "the Reach" when the entry has no region.

---

## Rules and numbers

### What is recorded

From [`DAChronicleRecorder.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Chronicle/DAChronicleRecorder.cpp) and [`DAChronicleSettings.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Chronicle/DAChronicleSettings.cpp):

| Source event | Kind | Actor | Subject | Region / location | Switch |
| --- | --- | --- | --- | --- | --- |
| `ADAEnemyCharacter::OnEnemyKilledNative`, only when `DAEnemyPresets::FindDefinition(EnemyId)` is a `UDABossDefinition` and a player killed it or took part | `BossSlain` | Killing-blow player (or, if an NPC or a fall landed it, the first player participant), via `DescribeParty`: "Aldric", "Aldric and another", "Aldric and 3 others" | Boss display name (or its id) | The enemy's spawn region (`FDAEnemyKillEvent::Region`); else nearest settlement to the kill location | `bRecordBossKills` |
| `UDAInfamySubsystem::OnBountyClaimedNative` | `BountyClaimed` | Hunter's player name | Target's player name | Nearest settlement to the hunter's pawn (or the target's) | `bRecordBountyClaims` |
| `UDAGuildSubsystem::OnTerritoryEventNative`, type `Claimed` | `KeepClaimed` | Guild name | Territory display name (or its id) | Nearest settlement to the territory volume | `bRecordTerritoryClaims` |
| same, type `SiegeWonByAttackers` | `KeepFallen` | Attacking guild name | Territory display name | same | `bRecordSieges` |
| same, type `SiegeWonByDefenders` | `WarWon` | Defending guild name | Attacking guild name | same | `bRecordSieges` |

Notes:
- The kill delegate is static, so with several worlds in one process (PIE) the recorder only takes kills in its own world.
- A bounty claim is written only if **both** hunter and target are still connected ("if one is gone already there is no name to tell the story with").
- A territory event is ignored if its guild no longer exists. Other territory events (upkeep, window changes, objectives, cancellations, releases) are never retold.
- `KeepFallen` is written "even when the winners hold too much land to keep it".
- The kinds `MasterworkForged`, `TownFallen`, `TownReclaimed` and `HeroicFeat` exist in `EDAChronicleKind` and have story lines, but nothing records them on master.

### Repeat quiet period

`FDAChronicleRules::IsRepeat`: a deed is skipped when the log already holds an entry of the same kind, same actor and same subject from less than `RepeatQuietWorldHours` ago, measured on the NPC simulation clock (`UDANpcSimulationSubsystem::GetSimTimeSeconds`). The default is **72 world hours**. With the simulation's default 4:1 time ratio (`FDANpcSimContext::TimeRatio = 4.0`, four sim seconds per real second) that is 18 real hours. 0 writes every one. This "stops farming one boss or claiming and dropping the same land from pushing everyone else's stories out".

### The log (`FDAChronicleLog`)

From [`DAChronicle.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAChronicle.h):

| Number | Value |
| --- | --- |
| `DefaultMaxEntries` | 256 |
| `SectionVersion` | 1 |
| Actor name length | trimmed, cut to 64 characters |
| Subject name length | trimmed, cut to 96 characters |
| Entries accepted when loading | at most 4096 (then evicted down to 256) |
| Section size limit when loading | 16 MiB |

- `Record` refuses (returns 0) an empty actor or subject, or a sim time that is negative or not finite. Ids start at 1 and only grow.
- **Eviction** (`EvictIfNeeded`): while over the cap, remove the oldest entry that is not a milestone; if every entry is a milestone, remove the oldest.
- **Query** (`QueryRecent(Region, Faction, MaxCount)`): score each entry +4 for the same region, +2 for the same faction, +1 for a milestone; sort by score, then newest (highest id) first; return up to `MaxCount` (default 8).

### Milestones

`FDAChronicleRules::MilestoneKinds` default: `BossSlain`, `KeepFallen`, `WarWon`. The recorder passes `bMilestone = MilestoneKinds.Contains(Kind)` with each deed. (The comment on `FDAChronicleEntry::bMilestone` mentions "keep captures, town falls" as examples; `KeepClaimed` is not a milestone by default, and town falls are not recorded yet.)

### Dialogue use

From [`DAQuestSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Private/DAQuestSubsystem.cpp) and [`DADialogue.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Private/DADialogue.cpp):

1. `UDAQuestSubsystem::BuildDialogue` asks `UDAChronicleSubsystem::GetRecentStoriesForNpc(NpcHomeRegion, NpcFaction, 2)` and puts the lines in `FDADialogueContext::ChronicleLines`.
2. `FDADialogueBuilder::Build`, step 4 ("the stories that matter most to them right now"), first speaks up to `MaxMemoryLines` (2) of the NPC's own untold memories.
3. If the NPC has fewer than 2 untold memories, it adds **one** line picked from `ChronicleLines` (seeded by the sim hour the player asks in, so the words change each visit but are repeatable from the log). Only when there are no chronicle lines does it fall back to a World.json rumour for the NPC's faction.
4. Personal memories always come first; the Chronicle fills the gap.

---

## How it works

| Piece | Module | File | Job |
| --- | --- | --- | --- |
| `EDAChronicleKind`, `FDAChronicleEntry`, `FDAChronicleLog` | DASimulation | [`World/DAChronicle.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAChronicle.h) | Pure, actor-free log: record, evict, query, format, serialize |
| `UDAChronicleSubsystem` | DASimulation | [`World/DAChronicleSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAChronicleSubsystem.h) | World subsystem that owns the log, saves it, serves dialogue, and the dump command |
| `FDAChronicleFeat`, `FDAChronicleRules`, `UDAChronicleSettings` | DALivelihoods | [`Chronicle/DAChronicleSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Chronicle/DAChronicleSettings.h) | What counts, as pure rules and Project Settings |
| `UDAChronicleRecorder` | DALivelihoods | [`Chronicle/DAChronicleRecorder.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Chronicle/DAChronicleRecorder.h) | World subsystem that listens to enemies, infamy and guilds and writes deeds |
| `FDADialogueContext::ChronicleLines` | DAQuests | [`DADialogue.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Public/DADialogue.h) | Where the lines enter NPC dialogue |

```mermaid
flowchart LR
    E[ADAEnemyCharacter::OnEnemyKilledNative] --> R[UDAChronicleRecorder]
    B[UDAInfamySubsystem::OnBountyClaimedNative] --> R
    T[UDAGuildSubsystem::OnTerritoryEventNative] --> R
    R -->|rules, repeat check, place and faction from ADASettlement| C[UDAChronicleSubsystem::RecordFeat]
    C --> L[FDAChronicleLog]
    L -->|DAChronicle world section| P[UDAPersistenceSubsystem]
    Q[UDAQuestSubsystem::BuildDialogue] -->|GetRecentStoriesForNpc region, faction, 2| C
    Q --> D[FDADialogueBuilder: one chronicle line if memories leave room]
```

### `UDAChronicleSubsystem` (DASimulation)

- Created in every game world (`ShouldCreateSubsystem`: `IsGameWorld()`); does its work only off clients. `GetServer(WorldContext)` returns null on clients.
- `OnWorldBeginPlay` (server): registers the `DAChronicle` world section with `UDAPersistenceSubsystem`, and (outside Shipping) registers `DA.Chronicle.Dump`.
- `RecordFeat(Kind, Actor, Subject, Region, Faction, bMilestone)` (Blueprint callable, authority only): stamps the current NPC sim time (0 if there is no simulation) and calls `FDAChronicleLog::Record`. Returns the new id, or 0.
- `QueryRecentEntries(Region, Faction, MaxCount = 8)` (Blueprint pure) and `GetRecentStoriesForNpc(Region, Faction, MaxCount = 2)` (C++; formatted lines).
- `GetLog()` for tools and tests.

### `UDAChronicleRecorder` (DALivelihoods)

- Created only in game worlds that are not clients.
- `OnWorldBeginPlay`: binds `ADAEnemyCharacter::OnEnemyKilledNative`, `UDAInfamySubsystem::OnBountyClaimedNative` and `UDAGuildSubsystem::OnTerritoryEventNative`. `Deinitialize` unbinds them.
- `Write(Feat, Region, Location)`: reads the rules from `GetDefault<UDAChronicleSettings>()` each time (so a settings change applies to the next deed), refuses when disabled, when there is no chronicle subsystem, or when it is a repeat; finds the settlement by region (`ADASettlement::FindByRegion`) or nearest to the location (`ADASettlement::FindNearest`); takes the region from that settlement if none was given; uses the settlement's faction; then calls `RecordFeat` with the milestone flag. Logs `Chronicle #<id>: <actor> / <subject> at <region>` at Verbose.

---

## Server authority and replication

- Recording and querying happen on the server only. Nothing a client sends creates a chronicle entry.
- The log itself is not replicated. Players hear it through NPC dialogue, which the server builds (`UDAQuestSubsystem::BuildDialogue`) and sends with the dialogue result.
- Names in entries are player display names and guild names as the server knew them at the time of the deed.

---

## Data assets, settings and content

### Project Settings > Game > DarkAge Chronicle

`UDAChronicleSettings` (`UDeveloperSettings`, `Config = Game`, `DefaultConfig`, category "Game", display name "DarkAge Chronicle"), holding `FDAChronicleRules`:

| Setting | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | true | Off = nothing new is written. Old stories are still saved and still told |
| `bRecordBossKills` | true | Boss kills |
| `bRecordBountyClaims` | true | Bounty claims |
| `bRecordTerritoryClaims` | true | A guild taking unowned land |
| `bRecordSieges` | true | How a siege ended, whoever won |
| `MilestoneKinds` | `BossSlain`, `KeepFallen`, `WarWon` | Kinds kept longest |
| `RepeatQuietWorldHours` | 72 (world hours, min 0) | Same deed by the same people written once in this many world hours |

Saved in `Config/DefaultGame.ini` under `[/Script/DALivelihoods.DAChronicleSettings]` when changed in the editor; the repo's config does not set it on master, so the defaults apply.

### Content it reads

- Region display names come from World.json through `FDAWorldNames` (see [World and Lore](World-and-Lore)).
- Places and factions come from `ADASettlement` actors in the world.
- Boss display names come from the enemy definitions (`UDABossDefinition`, see [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)).
- Territory display names come from `UDATerritoryDefinition` (see [Guild Territory and Sieges](Guild-Territory-and-Sieges)).

---

## Saving

World section **`DAChronicle`**, version 1, in the server's world checkpoint (see [Server Persistence](Server-Persistence)):

- Written by `FDAChronicleLog::WriteBytes`: next id, count, then per entry id, kind byte, actor, subject, region, faction, sim time, milestone flag. Deterministic.
- Read by `ReadBytes`, which refuses the whole section on a wrong version, a bad header (next id below 1, negative count, count above 4096), an entry id not strictly rising or not below the next id, an unknown kind, an empty actor or subject, a bad sim time, or trailing bytes. On success it replaces the live log and evicts down to the cap.
- Sim times are on the NPC simulation clock, which is saved too, so the repeat quiet period keeps working across a restart.

---

## Console and admin commands

| Command | Kind | Does |
| --- | --- | --- |
| `DA.Chronicle.Dump` | Dev console (cheat flag, not in Shipping), server | Logs the entry count, the next id and every entry as its story line (`#<id>: <line>`) |

There is no admin-suite command for the Chronicle and no way to delete an entry at runtime on master.

---

## Tests

| Test | File | Covers |
| --- | --- | --- |
| `DA.Simulation.Chronicle.RecordAndFormat` | [`DAChronicleTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Private/Tests/DAChronicleTests.cpp) | Recording, refusing empty names, story lines |
| `DA.Simulation.Chronicle.EvictionAndQuery` | same | Milestones outlast ordinary entries; region and faction scoring |
| `DA.Simulation.Chronicle.PersistenceRoundTrip` | same | Save and load |
| `DA.Livelihoods.Chronicle.PartyNames` | [`DAChronicleRecorderTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAChronicleRecorderTests.cpp) | `DescribeParty` wording |
| `DA.Livelihoods.Chronicle.Repeats` | same | Repeat quiet period |
| `DA.Livelihoods.Chronicle.TerritoryFeats` | same | Which territory events become which deeds, and the switches |

Run with the whole-suite filter `DA.` (with the dot); see [Build and Test Guide](Build-and-Test-Guide).

---

## Known gaps and open work

- **Only four sources are recorded.** Masterworks, towns falling or being reclaimed, faction battles and other heroic feats have kinds and story lines but no recorder.
- **Bounty claims need both players online** at the moment of the claim, or nothing is written.
- **No player-facing chronicle view.** The log is heard only through NPC dialogue; no book, board or UI lists it.
- **Late load replaces the log.** If deeds were recorded before the saved section loaded, the save wins and those deeds are dropped.
- **One retold line per conversation** at most, and only when the NPC's own memories leave room.

---

## Related pages

- [NPC Simulation](NPC-Simulation) (sim clock, settlements, memories)
- [Quests](Quests) (dialogue builder)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Server Persistence](Server-Persistence)
