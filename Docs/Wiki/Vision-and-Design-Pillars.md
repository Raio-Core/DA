# Vision and Design Pillars

DarkAge is an original medieval MMO built in Unreal Engine 5.9 and C++, set in a land called the Sundered Reach. A blight called the Rootrot grows up through the soil there, and ten rival powers fight over what is left. The game puts a classless, gear-driven action-combat character into a server-authoritative world where risk depends on where you stand, the economy is run by players and NPCs together, and the NPCs live whole lives (needs, memories, families, death) whether or not a player is watching. This page sets out that vision and the pillars behind it, shows where each pillar lives in the code today, and marks which older design documents describe something that has since been replaced.

> Sources: the owner's stated design intent (the current direction), `Docs/TDD/*.md`, `Docs/Lore/*`, `CHANGELOG.md` and the C++ under `Source/`. The older `Docs/GDD/*.md` files and parts of the README come from the Unreal template the project started from. The section [Older documents and what replaced them](#older-documents-and-what-replaced-them) explains what is still current.

---

## The game in one paragraph

You make one character (name, one of five homelands, body, face, height and starting clothes) and enter the Sundered Reach with no class and no character level. What you wear and carry decides your role: a bow makes you an archer, plate makes you a front-liner. Your skills grow only from what you actually do. Fighting is real-time action combat paid for with stamina. The world is split into safe heartland, partially lootable borderland and fully lootable wilds. Three Tether slots hold gear you never lose. Killing other players earns infamy and bounties. One PvP rule is in force each competitive season. Every region has its own player-run market. Guilds claim and besiege territory. Around all of this, the server runs a living world of NPCs who farm, craft, trade, gossip, marry, remember what you did to them and die for good. World time runs four times faster than real time.

---

## Design pillars (current)

The owner's design intent is the source of truth for direction. The table below gives each pillar, what it means for players, and where it lives in code on `master`. "Unbuilt" in the CHANGELOG means the feature was written before a local compile; master has since been compiled and the `DA.` tests run, but per-feature status is not claimed here. See the [CHANGELOG](https://github.com/Raio-Core/DA/blob/master/CHANGELOG.md).

| # | Pillar | Player-facing meaning | Main code (module) | Wiki page | Design doc |
|---|---|---|---|---|---|
| 1 | Classless skills | No classes or levels. You get better at what you do. | `UDASkillComponent`, `FDASkillLogic`, `DASkillPresets` (DAGameplay) | [Skills and Progression](Skills-and-Progression) | [14-Skills](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Skills.md) |
| 2 | Gear defines role | The weapon in hand and the armour worn set the attack and the role. | `UDAEquipmentComponent`, `FDAWeaponRules`, `UDAGA_MeleeAttack` (DAGameplay) | [Equipment and Tether Slots](Equipment-and-Tether-Slots), [Combat](Combat) | [07-Equipment-and-Tether](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-Equipment-and-Tether.md), [15-Combat](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-Combat.md) |
| 3 | Action combat with stamina | Real-time swings, blocks and dodges. Every action costs stamina, which comes back after a short pause. | `UDAAttributeSet`, `DAStaminaRules`, `UDAGA_Dodge`, `UDAGA_Block` (DAGameplay) | [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge), [Combat](Combat) | [07-Stamina-and-Dodge](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-Stamina-and-Dodge.md) |
| 4 | Zone risk tiers | Safe heartland, partial-loot borderland, full-loot wilds. | `EDAZoneRiskTier`, `UDAZoneRiskSubsystem`, `ADAZoneRiskVolume` (DAGameplay) | [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot) | [08-Zone-Risk-and-Death-Loot](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/08-Zone-Risk-and-Death-Loot.md) |
| 5 | Three Tether slots | Three equipment slots whose contents never drop on death, in any tier. | `FDAEquipmentLayout::ExpectedTetherSlots = 3` (DAGameplay) | [Equipment and Tether Slots](Equipment-and-Tether-Slots) | [07-Equipment-and-Tether](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-Equipment-and-Tether.md) |
| 6 | Infamy and bounties | Unlawful kills raise infamy. Bounties are posted with real escrowed coin and paid out to whoever collects. | `UDAInfamySubsystem`, `FDAInfamyLedger`, `FDABountyPayouts` (DAGameplay) | [Infamy and Bounties](Infamy-and-Bounties) | [09-Infamy-and-Bounties](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/09-Infamy-and-Bounties.md) |
| 7 | Seasonal PvP rule | One rule per competitive season tunes infamy, borderland loot and PvP damage. | `UDASeasonSubsystem`, `ADASeasonState`, `FDASeasonPresets` (DAGameplay) | [Seasonal PvP Rules](Seasonal-PvP-Rules) | [14-Seasonal-PvP-Rules](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Seasonal-PvP-Rules.md) |
| 8 | Player regional markets | One order book per region. Players and NPCs trade the same items in the same books. | `FDARegionalMarket`, `UDAMarketSubsystem`, `UDAMarketComponent` (DAGameplay) | [Regional Markets and Coin](Regional-Markets-and-Coin) | [08-Regional-Markets](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/08-Regional-Markets.md) |
| 9 | Guild territory and sieges | Guilds claim territory volumes and besiege each other in scheduled windows. | `UDAGuildSubsystem`, `FDATerritoryMap`, `ADATerritoryVolume`, `ADASiegeObjective` (DAGameplay) | [Guild Territory and Sieges](Guild-Territory-and-Sieges) | [10-Guild-Territory-and-Sieges](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/10-Guild-Territory-and-Sieges.md) |
| 10 | Living NPC world | NPCs with needs, memories, families and permanent death. Rumours that degrade as they spread. One shared economy. 4:1 world time. | `UDANpcSimulationSubsystem`, `FDANpcSimulation`, `FDANpcSocialSystem` (DASimulation), farms, towns and shops (DALivelihoods) | [NPC Simulation](NPC-Simulation), [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family), [Livelihoods and Jobs](Livelihoods-and-Jobs) | [07-NPC-Simulation](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-NPC-Simulation.md), [12-Livelihoods](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/12-Livelihoods.md) |
| 11 | Server-authoritative | The server decides everything. Clients send intent only and never create or move items. | Every `Server*` RPC re-checks on the server. See [Networking and Server Authority](Networking-and-Server-Authority). | [Networking and Server Authority](Networking-and-Server-Authority) | [ADR-008](https://github.com/Raio-Core/DA/blob/master/Docs/ADR/008-NetworkModel.md) (older, see below) |
| 12 | Business model | Buy-to-play, with a subscription that sells convenience only, launching in North America first. | Not in code. | (none yet) | Owner's design intent only |

The rest of this page goes through each pillar.

---

## 1. Classless skills

**Intent.** There are no classes and no character level. You get better at what you actually do.

**How it is built.** Landing hits trains the skill for the weapon you used. Gathering trains Woodcutting, Mining or Herbalism. Crafting trains Smithing, Leatherworking, Woodworking or Cooking. The server reports what happened as dotted activity names (for example `Weapon.Sword`), and a skill lists the activity keys that train it. Gains are server-only and replicate to the owning player only (`UDASkillComponent::Skills`, `COND_OwnerOnly`).

Classless characters cannot master everything. Total skill points (levels above 1, summed over every skill) are capped. Each skill can be set to Raise, Lock or Lower, much like the old sandbox MMOs:

| Setting | Effect |
|---|---|
| Raise (default) | Gains from use. |
| Lock | Neither gains nor loses. |
| Lower | Never gains, and gives up a level whenever a raised skill needs room under the cap. |

| Number | Default | Source |
|---|---|---|
| Max level per skill | 100 | `FDASkillSpec::MaxLevel` in `Source/DAGameplay/Public/Skills/DASkillTypes.h` |
| Total point cap | 600 | `FDASkillRules::TotalPointCap`, same file |
| Minimum gap between gains | 0.2 s | `MinSecondsBetweenGains`, same file |
| Built-in skills | 17 code presets: the 14 in the skills TDD (`Skill_Brawling`, `Skill_Daggers`, `Skill_Swords`, `Skill_Axes`, `Skill_Spears`, `Skill_Archery`, `Skill_Staves`, `Skill_Woodcutting`, `Skill_Mining`, `Skill_Herbalism`, `Skill_Smithing`, `Skill_Leatherworking`, `Skill_Woodworking`, `Skill_Cooking`) plus `Skill_Lockpicking`, `Skill_Haggling` and `Skill_Acrobatics`, added by later features | `Source/DAGameplay/Private/Skills/DASkillPresets.cpp`. A `DASkill` asset with the same name replaces a preset. |

The five homelands each start a new character with +5 levels in two skills (`Content/DarkAge/Data/CharacterCreation.json`): Heartvale (Swords, Cooking), Saltmarch (Axes, Woodworking), Thornwold (Herbalism, Woodcutting), Ashen Steppe (Archery, Leatherworking), Hollow Crowns (Mining, Smithing).

**Open question.** The skills doc notes that PvP stops teaching skills past about level 50, because targets are rated by health. Skill power rating is listed as open work in the TDD.

## 2. Gear defines role

**Intent.** There are no classes. Your role is your loadout.

**How it is built.** `UDAGA_MeleeAttack` reads the equipped weapon to decide the swing (sweep or projectile, cost, damage). The owning client has its full equipment, so it can predict the same stamina cost the server charges. Weapon kinds come from `FDAWeaponRules::MakePreset`, so retuning a kind retunes every item of that kind, including the 596 imported world-content items in `Content/DarkAge/Data/Items.json`. Armour class and slot come from the item definition. NPCs and players share the same item definitions and recipe data assets.

## 3. Action combat with stamina

**Intent.** Real-time combat where stamina is the resource that limits what you can do.

**How it is built.** Attacking, blocking and dodging spend stamina. It comes back on its own after a short delay. Running dry means the next action does not happen. All stamina changes run on the server. The owning client predicts them (abilities are `LocalPredicted`, see [Networking and Server Authority](Networking-and-Server-Authority)).

| Attribute | Default | Source |
|---|---|---|
| `MaxStamina` | 100 | `UDAGE_PlayerDefaultAttributes`, `Source/DAGameplay/Private/Effects/DAGameplayEffects.cpp` |
| `StaminaRegenRate` | 15 per second | same |
| `StaminaRegenDelay` | 1 second | same |

Enemies telegraph their attacks (`FDAAttackTelegraph` in DAEncounters). Heavy attacks telegraph for 0.8 s or more, according to the lore-enemies TDD. That keeps one principle from the older GDD: every hit should be readable before it lands.

## 4. Zone risk tiers

**Intent.** Risk is a choice you make by where you go.

| Tier (`EDAZoneRiskTier`) | Display name | On death |
|---|---|---|
| `Safe` | Safe (heartland) | Nothing drops. |
| `Partial` | Partial loot (borderland) | A tunable share drops. Default 50% of carried items and 25% of worn gear (`Source/DAGameplay/Private/Zones/DAZoneRiskTypes.cpp`). |
| `Full` | Full loot (wilds) | Everything drops except what is in the three Tether slots. |

The seasonal PvP rule can modify borderland loot through `UDAZoneRiskSubsystem::SetDeathDropRulesModifier`, but the tier stays the hard rule: the heartland never drops anything.

## 5. Three Tether slots

**Intent.** You always keep a little. Three equipment slots are protected.

**How it is built.** Each slot in an `FDAEquipmentLayout` has a `bTether` flag. Only Tether-eligible items go in a Tether slot (`EDAEquipmentResult::NotTetherEligible`), and what is there never drops on death in any zone tier. `FDAEquipmentLayout::ExpectedTetherSlots` is `3`, and layout validation warns if a layout has a different number.

## 6. Infamy and bounties

**Intent.** Killing players outside the rules has a lasting cost that other players can collect on.

**How it is built.** `UDAInfamySubsystem` keeps an `FDAInfamyLedger` per player. Tiers (`EDAInfamyTier`) are `Clean`, `Wanted`, `Notorious` and `Infamous`. They show on nameplates through `UDAInfamyComponent::Tier` and `bHasBounty`, which replicate to everyone. Self-defence is tracked: the server records who started each fight, and the record expires after `AggressionExpirySeconds` (300 s by default, `Source/DAGameplay/Public/Infamy/DAInfamyTypes.h`). Player-posted bounties hold real escrowed coin. Infamy, the board, anti-abuse history and owed payouts are saved as the `DAInfamy` world section in the same checkpoint as wallets (see [Server Persistence](Server-Persistence)).

## 7. Seasonal PvP rule

**Intent.** The PvP ruleset changes on a calendar, so the game feels different from season to season.

**How it is built.** A season is a UTC calendar window (`UDASeasonDefinition`, `UDASeasonCalendar`). One rule (`UDAPvPSeasonRule`) tunes infamy, borderland death loot and PvP damage at once. The server resolves the active season by itself and replicates a snapshot to everyone through `ADASeasonState` (net update frequency 0.2 Hz). There are six example rules in code (`FDASeasonPresets`). Nothing is saved, because the calendar is data and the clock is real time. Do not confuse these with the weather seasons of the world clock.

## 8. Player regional markets

**Intent.** The economy is regional and player-driven. Prices differ by place, and carrying goods between regions matters.

**How it is built.** `UDAMarketSubsystem` holds one `FDARegionalMarket` (order books, escrow, claims) per `UDAMarketRegionDefinition` asset (`DAMarketRegion`). A player is in a region while their pawn is inside an `ADAMarketRegionVolume`. NPC traders use the same books with stable IDs (`FDATraderId::Npc`).

| Default | Value | Source |
|---|---|---|
| Listing fee | 100 basis points (1%) | `ListingFeeBasisPoints`, `Source/DAGameplay/Public/Market/DAMarketTypes.h` |
| Sales tax | 200 basis points (2%) | `SalesTaxBasisPoints`, same file |
| Coin cap per purse | 10^15 | `FDACoinPurse` (from the markets TDD) |
| Request rate | 4 per second, burst 10 | `UDAMarketComponent::RequestsPerSecond`, `RequestBurst` |

## 9. Guild territory and sieges

**Intent.** Guilds hold ground and fight for it on a schedule.

**How it is built.** `FDAGuildRoster` and `FDATerritoryMap` are plain data. `ADATerritoryVolume` replicates its owner guild, siege window, phase and attacker, and `ADASiegeObjective` replicates progress and holder. Guild treasuries move coin only while server saving is running and the player's own save is loaded (`UDAPersistenceSubsystem::IsPlayerSaved`), so coin can never be duplicated or lost across a restart. Each territory has a weekly two-hour siege window, given as an hour of the week in UTC. New claims default to hour 122 (Saturday 02:00 UTC, which is Friday evening in North America), per the guild TDD.

## 10. A living NPC world

**Intent.** The world goes on without players. NPCs have needs, memories and families. They die for good. Rumours change as they spread. NPCs and players share one economy, and world time runs at 4:1.

**How it is built.**

| Part | What it does | Where |
|---|---|---|
| Records, not actors | Every NPC is a plain `FDANpcRecord` that the server steps forward at a fixed rate, near players or not. | `FDANpcSimulation`, `UDANpcSimulationSubsystem` (DASimulation) |
| Needs | Hunger, Rest and Safety (`EDANeed`, `FDANeedValues`). Hunger at 0 for longer than the archetype allows is starvation. | `Source/DASimulation/Public/DANpcTypes.h` |
| Permanent death | "Death is permanent whatever the cause." | `EDANpcDeathCause`, same file |
| Families | Parents (at most 2), spouse, former spouse, children. | same file |
| Memories and rumour | NPCs remember what they saw. Gossip passes facts on with fidelity settings, so stories degrade from teller to teller. | `DANpcMemory.h` (`Rumour\|Fidelity` settings), `FDANpcSocialSystem` |
| Shared economy | NPCs eat, rest and craft with the same item definitions, recipes and inventory rules as players. They can trade in the same regional markets (`bNpcTradingEnabled`, off by default) and share food within a settlement (`bNpcFoodSharing`, on by default). | DASimulation, DALivelihoods |
| Time | `TimeRatio=4.0` and `StepSimSeconds=60.0` in `Config/DefaultGame.ini`. A world day takes six real hours. | `UDASimulationSettings` |
| Bodies | An actor stand-in (`ADASimulationNpc`) appears only near players. The NPC lives on in the simulation either way. | `UDASimulationNpcProxySubsystem` |
| Livelihoods | Farms and pens, shopkeepers, town ledgers, hirelings, perishables, battles between powers. | DALivelihoods |

## 11. Server-authoritative by rule

Project rules (owner's words, kept in project memory): server-authoritative C++, with Blueprints for tuning only. NPCs and players share item definitions and recipe data assets. The server simulation reads inventories without spawning actors. Never trust client input that creates or moves items. In code this means every player request is an RPC carrying intent only (slot indices, counts, IDs), which the server checks against its own state. See [Networking and Server Authority](Networking-and-Server-Authority).

## 12. Business model (designed, not yet in code)

- Buy-to-play.
- An optional subscription that sells convenience only, never power.
- North America first.

Nothing in the repository implements accounts, payments or entitlements yet. [Dedicated-Server.md](https://github.com/Raio-Core/DA/blob/master/Docs/Dedicated-Server.md) notes that players are identified by the engine's local `NULL` online service, so an ID belongs to a machine or session, not a person. An account or login service is listed as not covered yet.

---

## The world the pillars live in

The setting is the **Sundered Reach** (byname: the Broken Hundreds), on the continent of Vesterholm. A blight called **the Rootrot** grows up from buried roots. Ten powers share the land: the Hearthcrown, the Barrow Clans, the Order of the Ashen Bell, the Saltgrass Hosts, the Coinsworn Companies, the Netwardens, the Ironhold Clans, the Rootwise, the Last Ward and the Wellkeepers. The playable map, `Lvl_SunderedReach`, is an 8 km square landscape (`WorldMin`/`WorldMax` of ±400000 cm in `Config/DefaultGame.ini`) with 75 placed settlement sites. See [World and Lore](World-and-Lore).

Lore feeds systems directly:

- Faction IDs drive NPC looks, names, war fronts (`+FactionWars` in `Config/DefaultGame.ini`), outlaws and deserters (one of each per power), and kill standing.
- Killing anything Rootrot-touched earns standing with the Order of the Ashen Bell (0.15 per enemy level), the Rootwise (0.1) and the Wellkeepers (0.05) (`FDAKillStandingRules`, `Source/DALivelihoods/Public/Battles/DAKillStanding.h`).
- Four lore bosses: The Knot at the Graft-Stone, The Seal-Eater, The Pyre-Warden, and The One the Hills Gave Back.

---

## How a session plays (first-hour shape)

These steps come from the first-playable-loop and first-hour-guide docs and the systems on master:

1. **Create a character.** Pick a unique name, homeland, body, face, height and clothes. The server checks everything (`UDACharacterSubsystem`, `ServerCreateCharacter`).
2. **Arrive at Lower Brant**, the starting town: a palisaded river-island village with 120 player starts on an overlook ([16-Starting-Town](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Starting-Town.md)).
3. **Follow the first-hour guide.** A quiet HUD tracker leads you through setting out, meeting a shopkeeper, gathering, crafting and taking a job (`UDAGuideSubsystem`).
4. **Gather and craft.** Gather nodes, crafting stations (`ADACraftingStation`, recipes need the right `Station.*` tag), and merchants with a finite saved purse (`ADAMerchant`).
5. **Take work.** Region job boards with quests generated from the living simulation (`UDAQuestSubsystem`).
6. **Explore.** 53 discoverable places with lore, riddles and collections (`UDADiscoverySubsystem`).
7. **Go out into riskier tiers.** Fight Rootrot beasts, outlaws, deserters and bosses. Bank what you can't risk, and put your best kit in Tether slots.
8. **Join the wider game.** Parties, guilds, territory, bounties, markets.

---

## Older documents and what replaced them

The project began as Unreal Engine's Third Person template with its "gameplay variants". Several documents still describe that framework. They are **not** the current design.

| Document | What it describes | Status | What is current |
|---|---|---|---|
| [Docs/GDD/00-Overview.md](https://github.com/Raio-Core/DA/blob/master/Docs/GDD/00-Overview.md) | "DA Framework", a reusable multi-variant gameplay framework (Third-Person, Combat, Platforming, Side-Scrolling). "80% gameplay in BP" target. | Superseded | This page. DarkAge is one game, an MMO. Gameplay is server C++. Blueprints tune only. |
| [Docs/GDD/01-Core-Gameplay-Loop.md](https://github.com/Raio-Core/DA/blob/master/Docs/GDD/01-Core-Gameplay-Loop.md) | Per-variant loops (platforming, side-scrolling). | Superseded, apart from the generic explore-fight-loot loop | The first-hour shape above, [14-First-Playable-Loop](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-First-Playable-Loop.md) |
| [Docs/GDD/02-Variant-Designs.md](https://github.com/Raio-Core/DA/blob/master/Docs/GDD/02-Variant-Designs.md) | Four variants with their own input contexts and cameras. | Superseded | The variant C++ still sits in `Source/DA/Variant_*` and the variant content in `Content/Variant_*` as template leftovers. No DarkAge system depends on them. |
| [Docs/GDD/03-Character-Design.md](https://github.com/Raio-Core/DA/blob/master/Docs/GDD/03-Character-Design.md) | "The Drifter" archetype, account-wide levels 1-50, per-variant mastery, talent trees. | Superseded | Classless use-based skills with a point cap, no character level. Character creation with homelands. |
| [Docs/GDD/04-Combat-Systems.md](https://github.com/Raio-Core/DA/blob/master/Docs/GDD/04-Combat-Systems.md) | Stance system (four stances, 16 abilities), style meter. | Mostly superseded. The readability principle (telegraphs) survives. | Gear-defined attacks, stamina, block, dodge, posture, lock-on ([15-Combat](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-Combat.md)). |
| [Docs/GDD/05-Level-Design.md](https://github.com/Raio-Core/DA/blob/master/Docs/GDD/05-Level-Design.md) | Variant level language. | Superseded | `Lvl_SunderedReach` built from data ([15-World-Terrain](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-World-Terrain.md)). |
| [Docs/TDD/00-Overview.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/00-Overview.md) to [05-Performance.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/05-Performance.md) | Framework architecture: three modules (DA, DACharacters, DAEditor), `VariantSubsystem`, UE 5.8 badges. | Superseded | [Architecture and Modules](Architecture-and-Modules): 13 runtime modules on UE 5.9. There is no `DAEditor` module. |
| [Docs/ADR/005-DataDrivenVariants.md](https://github.com/Raio-Core/DA/blob/master/Docs/ADR/005-DataDrivenVariants.md) | Variant config assets. | Superseded | Data assets per system, plus presets in code. |
| [Docs/ADR/008-NetworkModel.md](https://github.com/Raio-Core/DA/blob/master/Docs/ADR/008-NetworkModel.md) | Client-server with prediction, status "Proposed", targeting single-player first. | Direction kept, details replaced | Dedicated server from day one. See [Networking and Server Authority](Networking-and-Server-Authority). |
| README "Gameplay Variants", "Features" and "Roadmap" sections | Variant switching. GAS and replication listed as "Planned". | Out of date | GAS, replication and dedicated-server support are in code on master. |

The TDD files numbered `06` and up (items, equipment, NPC simulation, stamina, markets, zone risk, infamy, persistence, guilds, world time, livelihoods, world content, admin, character creation, farming, first loop, lore enemies, seasonal PvP, skills, wildlife, audio, building, combat, living towns, terrain, barrow dungeons, exploration, first-hour guide, starting town) describe the current game.

---

## What is not designed into code yet

Owner-stated intent or doc notes that have no code on master yet:

- Business model, accounts and entitlements (pillar 12).
- Rootrot spread as a simulated network that follows survey lines, road verges, field drains and well rings, is stopped by salt, and spreads sideways when burned incompletely ([13-World-Content](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/13-World-Content.md), "Not done").
- Relations for the five newer powers: `+FactionWars` lists only three wars among the five older powers, and the Coinsworn Companies are neutral by design.
- Rumours (330 lines in `Content/DarkAge/Data/Rumours.json`) and quest premises (275 in `QuestPremises.json`) as ambient hearsay. The world-content TDD calls both "data only", but master has since added `Source/DAQuests/Public/DAQuestPremises.h`, which loads both files for quest text. How far NPC hearsay uses them is covered on the quest and simulation pages.
- Equipment and bank vault contents are not saved yet (see [Server Persistence](Server-Persistence)).

---

## Related pages

- [Home](Home)
- [World and Lore](World-and-Lore)
- [Architecture and Modules](Architecture-and-Modules)
- [Networking and Server Authority](Networking-and-Server-Authority)
- [Server Persistence](Server-Persistence)
- Systems: [Combat](Combat), [Skills and Progression](Skills-and-Progression), [Equipment and Tether Slots](Equipment-and-Tether-Slots), [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge), [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot), [Infamy and Bounties](Infamy-and-Bounties), [Seasonal PvP Rules](Seasonal-PvP-Rules), [Regional Markets and Coin](Regional-Markets-and-Coin), [Guild Territory and Sieges](Guild-Territory-and-Sieges), [Parties and Chat](Parties-and-Chat)
- Living world: [NPC Simulation](NPC-Simulation), [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family), [Livelihoods and Jobs](Livelihoods-and-Jobs), [Farms and Food](Farms-and-Food), [Living Towns](Living-Towns), [World Time and Weather](World-Time-and-Weather)
- First hour: [Character Creation](Character-Creation), [First Playable Loop](First-Playable-Loop), [First Hour Guide](First-Hour-Guide), [Quests](Quests), [Exploration and Discoveries](Exploration-and-Discoveries)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Build and Test Guide](Build-and-Test-Guide)
