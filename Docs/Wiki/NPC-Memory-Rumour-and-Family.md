# NPC Memory, Rumour and Family

Every simulated NPC in DarkAge remembers what it saw, what was done to it and what it has heard, and passes stories on to relatives and neighbours. Stories lose detail and confidence each time they are retold, and sometimes grow worse in the telling, but they never change who did it. NPCs are linked into families that outlive death, so a killing leaves grieving relatives behind. These memories drive what NPCs say when greeting or talking to a player, which quests they post, whether they will work for or trade with someone, and the region-wide "what do people here believe about this player" query meant for infamy and bounties.

All of it is plain, deterministic C++ in the `DASimulation` module, run on the server over the NPC records described in [NPC Simulation](NPC-Simulation).

## How it plays

1. **Someone sees something.** When a player kills an NPC, the killing becomes a fact. Living NPCs of the same region whose homes are near the place remember it first-hand, nearest first. The victim's relatives learn of the death, but not who did it unless they saw it themselves.
2. **Word gets around.** Every sim hour (every 15 real minutes at the default 4:1 time ratio) NPCs talk, each to a relative or a random neighbour in its home region, and pass on their most important stories.
3. **Stories decay.** Each retelling is one more "hop" from the event. The listener believes it a little less, cares a little less, and may forget who did it, to whom, where, or how bad it was. The time and place drift. Now and then the story escalates: a robbery becomes an assault, an assault a killing. The culprit never changes, so rumour cannot frame an innocent player.
4. **Memories fade.** What an NPC saw for itself stays with it for weeks of sim time; hearsay fades in days. Each NPC holds at most 24 memories and forgets the least important first.
5. **Families grieve.** For three sim days after learning a relative died, an NPC greets players with grief.
6. **People act on what they believe.** An NPC who believes a player hurt it or its family greets them with hostility, refuses to work for them and will not keep shop for them. An NPC who remembers a player's kindness greets them warmly and gives a discount. Talking to an NPC brings up accusations, thanks and the stories that matter most to it. Unsolved crimes it remembers become hunt quests.

## Rules and numbers

All tuning is in Project Settings > Game > DarkAge Simulation > Memory and Rumour (`UDASimulationSettings::Social`, struct `FDANpcSocialRules`). Defaults below are from `DANpcMemory.h`.

### Memory (`FDANpcMemoryRules`)

| Setting | Default | Meaning |
|---|---|---|
| `Capacity` | 24 | Most memories one NPC keeps |
| `FirstHandHalfLifeSimHours` | 336 | Salience half-life for first-hand memories (two sim weeks, 3.5 real days at 4:1) |
| `RumourHalfLifeSimHours` | 72 | Salience half-life for rumours (three sim days, 18 real hours) |
| `ForgetBelowSalience` | 0.05 | Forgotten below this salience |
| `WitnessSalience` | 0.8 | Starting salience for something seen |
| `InvolvedSalience` | 1.0 | Starting salience for something done by or to the NPC |
| `FamilyDeathSalience` | 1.0 | Starting salience for a relative's death |
| `KinRelevanceBonus` | 0.3 | Extra salience for a rumour about one of the listener's relatives |
| `RepeatReinforce` | 0.1 | Salience added on hearing a known story again |
| `MaxRumourConfidence` | 0.9 | A rumour is never believed more than this |
| `CorroborationBonus` | 0.25 | Share of the weaker confidence added when a story is corroborated |

Fading: salience is multiplied by 0.5^(elapsed / half-life) at every gossip tick. A half-life of 0 never fades. Worked example: a witness memory starting at 0.8 falls to the 0.05 forget line after log2(0.8 / 0.05) = 4 half-lives, 4 x 336 = 1344 sim hours (56 sim days, 14 real days). A rumour copy that arrives at 0.68 salience (0.8 x 0.85) is forgotten after about 3.8 x 72 = 271 sim hours (about 11 sim days), unless it is reinforced.

### Rumour (`FDANpcRumourRules`)

| Setting | Default | Meaning |
|---|---|---|
| `GossipIntervalSimMinutes` | 60 | How often NPCs talk (every 15 real minutes at 4:1). Floor of 60 sim seconds in code |
| `ConversationsPerNpc` | 1 | Conversations each living NPC starts per tick, if the budget allows |
| `MaxConversationsPerTick` | 2000 | Hard cap per tick; NPCs take turns across ticks |
| `StoriesPerConversation` | 2 | Stories told per conversation |
| `FamilyConversationChance` | 0.5 | Chance the listener is a living relative in the same region |
| `RetellCooldownSimHours` | 6 | A story is retold at most once per this long, and not before this long after hearing it |
| `MinConfidenceToRetell` | 0.15 | Too unsure below this to pass it on |
| `MinSalienceToRetell` | 0.2 | Too unimportant below this to pass it on |
| `ConfidenceKeptPerHop` | 0.8 | Listener's confidence = teller's x 0.8, capped at `MaxRumourConfidence` |
| `SalienceKeptPerHop` | 0.85 | Listener's salience = teller's x 0.85 |
| `DropActorChance` | 0.12 | Chance per retelling to forget who did it |
| `DropTargetChance` | 0.08 | ...to whom |
| `DropRegionChance` | 0.03 | ...which region |
| `DropLocationChance` | 0.35 | ...where exactly |
| `DropSeverityChance` | 0.15 | ...how bad |
| `LocationBlurPerHopCm` | 2500 | A kept location moves up to this far on X and Y per retelling |
| `TimeBlurPerHopSimHours` | 6 | Time moves up to this far either way per retelling, and adds as much doubt |
| `ExaggerationPerHop` | 0.2 | Severity is multiplied by 1 + U(-0.5, 1) x 0.2 per retelling (stories grow on average) |
| `MaxSeverity` | 10 | Severity cap |
| `DistortionChance` | 0.05 | Chance per retelling that what happened changes |

Confidence by hop with the defaults: first-hand 1.0, then 0.8, 0.64, 0.51, 0.41, 0.33, 0.26, 0.21, 0.17, 0.13. A story stops being retold once confidence drops under 0.15, so with no corroboration a story dies out after about nine hops.

Distortion (`FDANpcMemoryBank::EscalatedKind`): `Robbed` becomes `Assaulted`, `Assaulted` becomes `Killed`. Other kinds instead get a bigger exaggeration (severity x (1 + 2 x 0.2)). A distorted copy is flagged `bDistorted`; this flag is server-side truth for tests and debugging only and must never be used in gameplay or sent to clients.

### Witnesses

| Setting | Default | Meaning |
|---|---|---|
| `WitnessRadiusCm` | 3000 | Living NPCs of the same region whose home is within this distance see it |
| `MaxWitnessesPerIncident` | 16 | Most witnesses per incident, nearest first |
| `Seed` | `0x0DA5EED` | World seed for every rumour roll |

Witnessing uses home locations, not live positions.

### Greetings driven by memory (`FDANpcGreetingTuning`)

Set in Project Settings > DarkAge Simulation > NPC Bodies > Greetings (`DANpcGreeting.h`). The full greeting system is on [NPC Bodies and Animation](NPC-Bodies-and-Animation); the memory-related numbers are:

| Setting | Default | Meaning |
|---|---|---|
| `GriefSimHours` | 72 | Grieves for this long after learning a relative died |
| `GriefMinSalience` | 0.3 | ...while the memory still matters this much |
| `MinConfidence` | 0.3 | Memories believed less than this are ignored for opinion |
| `KilledWeight` / `AssaultedWeight` / `RobbedWeight` | -3 / -1.5 / -1 | Weight of each deed the player did |
| `HelpedWeight` / `TradedWeight` | 1 / 0.3 | |
| `SelfMultiplier` | 2 | Done to the NPC itself counts double |
| `KinMultiplier` | 1.5 | Done to its family counts 1.5 times |
| `HostileBelow` / `WaryBelow` | -1.5 / -0.4 | Opinion thresholds |
| `WarmAbove` / `GratefulAbove` | 0.4 / 1.5 | |

Opinion score = sum over memories in which the NPC believes the player was the actor, of weight x confidence x salience x multiplier.

## How it works

### Data

| Type | File | What it is |
|---|---|---|
| `FDAPersonRef` | [`DANpcTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcTypes.h) | Who: `EDAPersonKind` None, Npc or Player, plus an ID. Players are referenced by persistent person number, never by actor |
| `FDANpcFact` | same | What happened: `FactId`, `Kind` (Died, Killed, Assaulted, Robbed, Helped, Traded), `Actor`, `Target`, `Region`, `Location`, `SimTime`, `Severity` (1 = ordinary) |
| `FDANpcMemory` | same | One NPC's copy of a fact |
| `EDAMemorySource` | same | Witnessed, Involved, Family, Rumour (the first three are first-hand) |
| `FDANpcFamily` | same | Parents (up to 2), Spouse, FormerSpouses, Children, Siblings |
| `EDAKinship` | same | None, Parent, Child, Spouse, FormerSpouse, Sibling |
| `FDANpcMemoryBank` | [`DANpcMemory.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcMemory.h) | How one NPC keeps memories: remember and merge, fade, evict, retell |
| `FDANpcSocialSystem` | [`DANpcSocial.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcSocial.h) | Who learns what: incidents, deaths, gossip, belief queries |
| `FDAPersonBeliefs`, `FDABelievedFact` | same | What a region believes about one person |
| `FDASocialTickStats` | same | What the last gossip tick did |
| `FDASimRandom` | `DASimRandom.h` | SplitMix64 generator seeded per decision |
| `FDAPlayerPersonRegistry` | [`DAPlayerPersons.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DAPlayerPersons.h) | One lasting number per player |

An `FDANpcMemory` carries:

| Field | Meaning |
|---|---|
| `Fact` | What they believe happened. Unknown details are cleared, not hidden, so they cannot leak back |
| `Source` | How they learned it |
| `Hops` | 0 for first-hand, +1 per retelling |
| `ToldBy` | The NPC it last came from |
| `Confidence` | How sure they are, 0..1 |
| `Salience` | How much it matters to them, 0..1 |
| `LearnedSimTime` | When they learned it |
| `NextRetellSimTime` | Not retold before this |
| `TimeUncertaintySeconds` | Plus or minus doubt about `Fact.SimTime`, grows each hop |
| `bKnowsActor`, `bKnowsTarget`, `bKnowsRegion`, `bKnowsLocation`, `bKnowsSeverity` | Which details survive |
| `bDistorted` | The story was changed at some hop (server truth, never gameplay) |

### Remembering: one memory per fact

`FDANpcMemoryBank::Remember` keeps at most one memory per `FactId`. Every copy of a story, however garbled, keeps the original fact's ID, so hearing it again merges instead of duplicating:

- A rumour of something the NPC saw itself changes nothing.
- Seeing something it had only heard about replaces the rumour with the first-hand version.
- Two first-hand views (for example a widow who also saw the killing) keep every detail either one has.
- Two rumours corroborate (confidence and salience go up) only if the new teller is a different NPC and at least as close to the event in hops. That stops a story going round a loop of NPCs from growing more believable each lap. Confidence still never passes `MaxRumourConfidence`.

When the list is full, a new memory replaces the least salient one, and only if it is more salient. Ties go to the older memory, then the lower `FactId`, so eviction is deterministic. `EDARememberResult` reports Added, AddedByEviction, Reinforced, Updated or Ignored.

### Who remembers what

**Incidents.** `FDANpcSocialSystem::ReportIncident(Fact)` gives the fact the next `FactId` (severity clamped to 0 or more). Living NPCs whose `HomeRegion` is the fact's region and whose home is within `WitnessRadiusCm` of its location remember it as `Witnessed` with salience 0.8, nearest first (ties by ID), up to 16. The actor and target, if they are living NPCs, remember it as `Involved` with salience 1.0. First-hand memories start at confidence 1 and may be retold at once. The subsystem wrapper `UDANpcSimulationSubsystem::ReportIncident` fills in "now" when the fact's time is 0.

**Deaths.** After every step, `HandleEvents` turns each `Died` event into a fact: `Killed` if the event names an instigator, otherwise `Died`, targeting the dead NPC, in its home region, at the place of death. That fact goes through `ReportIncident` (so nearby neighbours witness it). Then every relative from `GatherRelatives` gets a `Family` memory with salience 1.0 that knows who died and in which region, but not who did it, where exactly, or how bad it was. A relative who also witnessed it merges both views and so does know the killer.

**Killers.** `UDANpcSimulationSubsystem::KillNpcBy(NpcId, Killer, Location)` records the killer. It is called when a player brings an NPC body's health to zero (`ADASimulationNpc::HandleOutOfHealth`, with the killer's `GetPlayerPerson`) and when soldiers fall in faction battles. Plain `KillNpc` records no killer.

The dead learn nothing: `GetMutableMemories` returns null for a dead NPC, and its memories stay as they were at death.

### Gossip

`FDANpcSocialSystem::Advance` is called once per simulation step with the step length. When `GossipIntervalSimMinutes` have built up, it runs one gossip tick. A long step that covers several intervals fades memories by all of them but talks only once, so a hitch never stacks gossip.

`RunGossipTick`:

1. Index the living NPCs by home region, in ID order.
2. **Fade** every living NPC's memories by the elapsed time and forget those below `ForgetBelowSalience`.
3. **Talk.** The budget is min(`MaxConversationsPerTick`, living x `ConversationsPerNpc`). Speakers take turns in ID order, starting after the last speaker of the previous tick (`LastSpeakerId`), so everyone gets a turn even when the cap bites.
4. For each conversation, seed a generator from (`Seed`, gossip tick number, speaker ID, conversation number) and pick a listener: with `FamilyConversationChance` a random living relative in the same region (if any), otherwise a random other living NPC of the region. A region with one person has nobody to talk to.
5. The speaker tells up to `StoriesPerConversation` of its most salient stories that pass `CanRetell` (confidence at least 0.15, salience at least 0.2, cooldown over), most salient first, ties by `FactId`.
6. Each story is copied through `FDANpcMemoryBank::Retell`: one more hop, confidence x 0.8 (capped at 0.9), salience x 0.85, cooldown set, then every detail rolled for dropping, location and time blurred, severity exaggerated, and possibly distorted. Every die is rolled in a fixed order so the same seed gives the same copy.
7. If the listener is a relative of the story's target or actor (as far as the copy still knows them), the copy gets `KinRelevanceBonus` salience.
8. The speaker's own copy goes on cooldown, and the listener remembers the copy.

Dead NPCs neither tell nor hear. Rumour stays inside its home region for now.

```mermaid
flowchart LR
    A[Player kills NPC] -->|KillNpcBy| B[Died event]
    B --> C[HandleEvents]
    C --> D[ReportIncident: witnesses within 3000 cm, same region]
    C --> E[Family memory for each relative]
    D --> F[Gossip tick every 60 sim minutes]
    E --> F
    F --> G[Retell: hop +1, conf x0.8, sal x0.85, details may drop]
    G --> H[Listener remembers or merges]
    H --> F
```

### Determinism

Gossip uses `FDASimRandom`, never `FMath::Rand` or `FRandomStream`. NPCs are visited in ID order and records are never removed, so the same world, seed and inputs give the same memories on every run and platform (`DA.Simulation.Rumour.SameSeedSameRumours`).

### Cost

Per gossip tick: fading touches at most living x `Capacity` memories (5,000 NPCs x 24 = 120,000 updates), once every 15 real minutes; talking is at most 2,000 conversations x 2 stories, each merged into a list of at most 24. The design budget is one gossip tick under 5 ms of server time at 5,000 NPCs. A stand-in build outside Unreal measured about 5 ms per tick at that size and about 0.5 ms per belief query (from `Docs/TDD/07-NPC-Simulation.md`); it has not been profiled in the real server build.

### Families

`FDANpcFamily` holds links by NPC ID. Links are only made through `FDANpcSimulation::LinkParentChild`, `LinkSpouses` and `LinkSiblings` (also exposed on the subsystem, or applied from `FDANpcSpawnParams::Family` at spawn), and always both ways.

| Rule | Code |
|---|---|
| No linking to yourself or an unknown NPC | all three |
| At most two parents | `FDANpcFamily::MaxParents` = 2 |
| No loops of ancestry | `IsAncestorOf`, breadth-first up the parent links, bounded at 256 records |
| No link where any kinship already exists (no marrying a parent, child or sibling) | `GetKinship` must be None |
| No marrying while either has a living spouse | `LinkSpouses` |
| Both must be alive to marry | `LinkSpouses` |
| NPCs sharing a parent count as siblings without a link | `GetKinship`, `GatherRelatives` |

Death changes no links. A dead NPC's record keeps its family, so relatives remember them and `GetKinship` still answers. When a widow remarries, the dead spouse moves to her `FormerSpouses`; the dead NPC's own record is never touched. `GatherRelatives` returns parents, children, spouse, former spouses, linked siblings and half or full siblings through shared parents, sorted by ID without repeats, living or dead.

Spawn-time links that break a rule or name an unknown NPC are dropped with a warning. Former spouses cannot be requested at spawn.

**Family names.** A child takes a parent's family name by its faction's surname rule, or a named sibling's (see Naming on [NPC Simulation](NPC-Simulation)).

**Household sites.** Farming uses family links for inheritance. A household plot or animal pen passes, when its owner dies, to the living spouse, then the eldest living child (lowest ID), then a living parent; with nobody left it binds to the nearest living home in range. Household members (owner, spouse, parents, children) all work the household's sites. See [Farms and Food](Farms-and-Food).

Births, pairing, ageing and inheritance of a dead NPC's own inventory are not built. On master, settlements found adults with no family links, so families exist only where server code or tests link them.

### How memories feed the rest of the game

| Consumer | Module | What it reads |
|---|---|---|
| Greetings | `FDANpcGreetingRules` (DASimulation) | Opinion of the player (weighted memories, rumours included), grief, whether the player harmed the NPC or its kin |
| Dialogue | `FDADialogueBuilder` (DAQuests) | Accusations and thanks about the listener, then the NPC's top stories |
| Quests | `FDAQuestGenerator::TryGrievance` (DAQuests) | Unsolved local crimes become hunt quests |
| Hiring | `FDAHireLogic::HoldsGrudge`, `WasHelpedBy` (DALivelihoods) | Refuses employers it believes harmed someone; discount for kindness |
| Shops and haggling | DALivelihoods shops | Refuses customers it holds a grudge against; friend discount; advantage on haggling rolls |
| Infamy hook | `GetBeliefsAbout` | Region-wide beliefs; not called by infamy code on master yet |

**Greetings.** `FDANpcGreetingRules::ChooseKind` picks, in priority order: hostile (fearful instead if Safety is below 0.3) when opinion is at or below -1.5, or when the NPC believes the player harmed it or its kin and opinion is at or below -0.4; fearful of a Notorious or worse player; wary when opinion is at or below -0.4 or the player is Wanted or worse; grieving if a relative died in the last 72 sim hours and the memory still has salience 0.3 or more; grateful at 1.5 or above; hungry; weary; warm at 0.4 or above; otherwise a nod or a plain hello. Grieving lines include "Forgive me. We buried one of ours." and "The house is too quiet now." Hostile lines include "I know what you did." (`DANpcGreetingLines.cpp`).

**Dialogue.** When a player talks to an NPC, `FDADialogueBuilder::Build` (`Source/DAQuests/Private/DADialogue.cpp`) assembles lines in order: a greeting by time of day; the most salient accusation (killed, assaulted or robbed) and the most salient thanks (helped) in which the NPC believes the listener was the actor; its most pressing need if any need is below 0.4; then up to `MaxMemoryLines` (2) of its other memories, ranked by salience x (0.5 + 0.5 x confidence). Each memory line starts by source: "I saw it myself.", "It happened to me.", "I lost kin.", "{Teller} told me:" (one hop away) or "They say:" (further). It then fills a template such as "{Actor} killed {Target} {Place}, {When}." with only the details the NPC still knows ("someone" otherwise), adds "It was hardly more than a scuffle." below severity 0.7 or "It was terrible, by all accounts." above 2.5, and "I wouldn't swear to it." for a rumour below 0.4 confidence. With spare room it fills in with chronicle lines or a faction rumour from world content.

**Quests.** `TryGrievance` looks for the NPC's best memory of a killing, assault or robbery with confidence at least `GrievanceMinConfidence` (0.3) and salience at least `GrievanceMinSalience` (0.25), that happened in its own home region (or where it no longer remembers the region). A memory whose culprit is a known player is skipped: that is for the bounty board. Score = salience x confidence. The quest is a hunt whose kills required scale with the remembered severity, paid out of the asking NPC's own purse, and it keeps `SourceFactId` so dialogue can refer to the same story.

**Belief query.** `GetBeliefsAbout(Region, Person, Role, MinConfidence)` (plain C++: `FDANpcSocialSystem::QueryBeliefs`) returns an `FDAPersonBeliefs`: living NPCs in the region, how many believe something about the person, and per story (grouped by `FactId` and believed kind, so a distorted "killing" shows apart from the true "assault") the believers, mean and max confidence, mean severity and first-hand believers, most widely believed first. `CountFacts(Kind, MinMeanConfidence, MinBelievers)` and `GetShareBelieving()` are helpers for rules to use. `EDABeliefRole` picks AsActor (what they believe the person did), AsTarget, or Either. It reflects rumour, not server truth.

## Server authority and replication

- Memories, families and gossip exist only on the server, inside the NPC records. Nothing here replicates.
- Clients see the effects only: a greeting kind and line number in a two-byte multicast, dialogue text sent by the server, quest offers.
- No client input creates a fact. Facts come from server code (`KillNpcBy`, `ReportIncident`).
- Players are known by `UDANpcSimulationSubsystem::GetPlayerPerson`, a person number tied to their online-ID key for good, so an NPC remembers the same player across reconnects and restarts. Never build a player `FDAPersonRef` from `APlayerState::GetPlayerId`.

## Data assets, settings and content

- Project Settings > Game > DarkAge Simulation > Memory and Rumour: `Social` (`FDANpcSocialRules`: `Memory`, `Rumour`, `WitnessRadiusCm`, `MaxWitnessesPerIncident`, `Seed`). Read when the world starts.
- Project Settings > Game > DarkAge Simulation > NPC Bodies > Greetings: grief and opinion weights.
- Dialogue templates are code (`FDADialogueTemplates` in DAQuests); quest thresholds are in DarkAge Quests settings.

## Saving

Memories and family links live on the NPC records and are saved with them in the `DANpcSim` world section (version 2). The section also saves the social system's clocks: `NextFactId` (fact IDs must never repeat), `PendingGossipSeconds`, `GossipTicks` and `LastSpeakerId`; `FDANpcSocialSystem::RestoreClocks` puts them back. Loading checks that family links agree both ways (`DANpcPersistence::ValidateRelations`). Player person numbers are the `DAPlayerPersons` world section. See [Networking and Server Authority](Networking-and-Server-Authority) for the server model.

## Console and admin commands

| Command | What it does |
|---|---|
| `DA.Sim.Memories <NpcId>` | Logs an NPC's family (with kinship) and every memory: fact, kind, who did what to whom, region, severity, source, hops, confidence, salience, and `[distorted]` |
| `DA.Sim.Beliefs <Region> <PlayerId>` | Logs how many of the region's living NPCs believe something about that player, and each believed story |
| `DA.Sim.Gossip` | Runs one gossip tick now and logs conversations, stories, learned, reinforced, evicted and forgotten |
| `DA.Sim.Kill <NpcId> [KillerPlayerId]` | Kills an NPC; with a player ID, the neighbours remember that player as the killer |

All are cheat commands, compiled out of shipping builds.

## Tests

Filter `DA.Simulation` (in `DANpcSocialTests.cpp`, `DANpcSimulationTests.cpp` and the greeting tests):

| Test | Checks |
|---|---|
| `DA.Simulation.Memory.FadesOverSimTime` | Half-life fading, rumours faster, forgetting, half-life 0 never fades |
| `DA.Simulation.Memory.EvictsLeastSalientWhenFull` | Never over capacity, weaker memories ignored when full, least salient then oldest evicted, lowered capacity |
| `DA.Simulation.Memory.SameStoryMergesNotDuplicates` | One memory per fact, first-hand beats rumour, corroboration rules, loops don't inflate, cap |
| `DA.Simulation.Memory.WitnessesRememberIncidents` | Witnesses in range and region only, nearest first, involved target, dead see nothing |
| `DA.Simulation.Family.LinksAreTwoWay` | Every link both ways and every refusal |
| `DA.Simulation.Family.LinksSurviveDeath` | Links kept after death, relatives remember without the killer, a witness knows the killer, remarriage |
| `DA.Simulation.Rumour.FidelityDropsEachHop` | Confidence x0.8, salience x0.85, time doubt, bounded drift, lost details stay lost, escalation keeps the culprit |
| `DA.Simulation.Rumour.SpreadsWithinRegionLosingDetail` | Reaches several NPCs in the region and none outside, never certain |
| `DA.Simulation.Rumour.DeadNpcsDoNotSpread` | The only witness dies before telling: nobody hears |
| `DA.Simulation.Rumour.BudgetIsBounded` | Conversations capped, everyone gets a turn |
| `DA.Simulation.Rumour.RetellWaitsForCooldown` | Told once, then not until the cooldown ends |
| `DA.Simulation.Rumour.SameSeedSameRumours` | Same seed same memories; another seed differs |
| `DA.Simulation.Rumour.RegionBeliefsAboutAPlayer` | Believers grow as word spreads, confidence filter, other region and innocent player see nothing |
| `DA.Simulation.NpcBody.Greeting.OpinionFromMemories` | Kin and self weighting, confidence floor, lost culprit |
| `DA.Simulation.NpcBody.Greeting.Grief` | Grief window and salience floor |
| `DA.Livelihoods.Hire.Judge` | Grudges refuse a hire |

## Known gaps and open work

- Killings, assaults and thefts reach NPC memory, each as its own kind of crime, and sentences become village news ([Justice, Jail and Prison](Justice-Jail-and-Prison)). Help and fair trade are not reported yet.
- **Witnessing uses home locations**, not where NPC bodies actually stand.
- **Rumour does not cross regions.** Travellers and market towns carrying stories are planned.
- Witness-driven infamy now waits for NPC witnesses and gossip outside towns; greetings read what villagers believe about a player's crimes (watchful, wary, shunning, released).
- **Families are not created by the world.** No pairing, births, ageing (`EDANpcDeathCause::OldAge` is reserved) or inheritance of a dead NPC's inventory. Founded settlements have no family links, so grief and household inheritance happen only where links exist.
- **Safety has no threat model**, so the "fearful because unsafe" branch of greetings depends on Safety values set by other code or `da npcset`.

## Related pages

- [NPC Simulation](NPC-Simulation)
- [NPC Bodies and Animation](NPC-Bodies-and-Animation) (greetings in full)
- [Farms and Food](Farms-and-Food) (household inheritance)
- [Livelihoods and Jobs](Livelihoods-and-Jobs) (hiring, battles)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Quests](Quests)
- [Infamy and Bounties](Infamy-and-Bounties)
- Source: [`DANpcMemory.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcMemory.h), [`DANpcSocial.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcSocial.h), [`DANpcTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcTypes.h), [`DADialogue.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAQuests/Private/DADialogue.cpp)
