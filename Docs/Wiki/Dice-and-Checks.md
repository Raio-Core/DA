# Dice and Checks

DarkAge uses tabletop-style dice for the moments where luck and skill should both matter: a d20 against a difficulty class (DC) for picking a lock, haggling with a shopkeeper, binding a wound or feeling for ore with a dowsing rod, 2d6 for a game of tavern dice, and an optional d20 attack roll inside every damage calculation. Your use-based skill adds to the d20 (+1 per 10 levels), and every try, won or lost, teaches the skill (see [Skills and Progression](Skills-and-Progression)). All rolls that matter are made on the server; the player sees the result as a line on their HUD. Alongside the d20, the dice subsystem has a finer, bell-curved roll family (3d88 on a 3..264 scale, and larger) as a foundation for crafting and economy checks; it is built and tested but not yet used by gameplay.

---

## How it plays

- **Bandaging** (X): your Herbalism rolls against DC 8. Met: the bandage heals in full. Missed: half. A natural 20 heals one and a half times; a natural 1 spoils the bandage and heals nothing. Stopping and starting again within 20 s keeps the same roll.
- **Haggling** (a button in a shopkeeper's Trade section): your Haggling rolls against DC 13, with advantage if that shopkeeper remembers a kindness from you. Won: better prices with that shopkeeper for 5 minutes (8% off what you buy, 6% more for what you sell; 15% and 12% on a natural 20). Lost: they won't talk price again for 5 minutes, or 30 minutes after a natural 1.
- **Dowsing** (`/dowse` in chat): your Mining rolls once. The rod pulls towards up to three ore veins, salt deposits or buried treasure within 150 m, near ones more easily than far ones. A miss and an empty field read the same: "The rod hangs still." One try per 20 s.
- **Barrow chests** (E): your Lockpicking rolls against DC 14 by default. Won: the grave goods go into your bags (or wait inside if they don't fit).
- **Buried bells** (E): your Mining rolls against DC 11 to dig one up.
- **Tavern dice** (E at a tavern table): you and a real NPC who lives nearby each stake the same coin (10 by default) and roll 2d6; the higher roll takes both stakes, a tie returns them.
- **Attack roll** (optional, on by default): every hit's damage is checked with a d20 behind the scenes. A natural 20 is a forced critical hit; a miss is a glancing blow; a natural 1 is a fumble.
- **Acrobatics** (optional, with the same switch): a vault or mantle rolls a d20; a natural 20 makes it quicker, a natural 1 slower.

The result of each world check appears on your HUD as "{What}: {die} + {skill} = {total} against {DC}", for example "Lockpicking: 12 + 3 = 15 against 14" (`FDASkillChecks::DescribeRoll`). Failed rolls are coloured as a setback.

---

## Rules and numbers

### The d20

`UDADiceSubsystem::RollD20(Modifier, DC, Mode, ContextLabel, OptionalStream)` ([DADiceSubsystem.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Dice/DADiceSubsystem.cpp)):

- **Normal:** one d20. **Advantage:** two d20s, keep the higher (`RawD20`), the other is `SecondD20`. **Disadvantage:** keep the lower.
- `Total` = `RawD20` + `Modifier`.
- **Natural 20** (`bCriticalSuccess`) always succeeds. **Natural 1** (`bCriticalFailure`) always fails. Otherwise success = `Total >= DC`.
- With an `FRandomStream` the roll is deterministic (tests, seeded world checks); without one it uses the global random generator.
- `FDADiceRollResult::FormatSummary` gives text like `[Lockpick] 1d20(12)+3 = 15 vs DC 14 -> SUCCESS` (`2d20kh1(a,b)` with advantage, `2d20kl1` with disadvantage; `NAT 20 CRIT!`, `NAT 1 FUMBLE!`).

**Odds** with modifier 0: DC 8 succeeds on 8..20 (65%); DC 11 on 11..20 (50%); DC 13 on 13..20 (40%); DC 14 on 14..20 (35%). With advantage, DC 13 succeeds 64% of the time.

### Skill modifier

`FDAWorldDiceRules::ModifierForLevel(Level)` = floor(Level / `SkillLevelsPerPoint`), clamped to 0..`MaxSkillBonus`. With the defaults (10 and 12):

| Skill level | 1..9 | 10..19 | 20..29 | 50..59 | 90..99 | 100 | 120+ (only with `MaxLevel` above 100) |
|---|---|---|---|---|---|---|---|
| d20 bonus | +0 | +1 | +2 | +5 | +9 | +10 | +12 |

`FDASkillChecks::ModifierFor(Player, SkillId)` reads the player's skill level from their `UDASkillComponent` (0 when the skill is None or unknown).

### What a try teaches

`FDASkillChecks::RecordTry(Player, Activity, DC, bSuccess, SourceKey)` (server only) records one use of `Activity` with:
- **Weight** 1 for a won check, `FailedTryTeaches` (0.4) for a lost one.
- **Challenge** `FDAWorldDiceRules::ChallengeForDC(DC)` = max(1, (DC - 11) x `SkillLevelsPerPoint`): the skill level at which an 11 on the die just succeeds. DC 8 → 1, DC 11 → 1, DC 13 → 20, DC 14 → 30, DC 18 → 70. A skill's activity can fix its own challenge instead.
- **SourceKey** naming the lock, spot or trader, for the repeat rule.

The skill rules then apply as usual (challenge multiplier, repeats, fatigue, spacing, cap); see [Skills and Progression](Skills-and-Progression).

### The D&D switch

`UDADiceSubsystem` is a game instance subsystem with a config flag `bDnDRollsEnabled` (default true, saved to the user's game config when changed). It is mirrored to the console variable `da.DnDRolls` (1 or 0) when the subsystem starts and whenever the flag changes, and toggled by the "d20 rolls" row in Settings > Interface (`UDAUISettingsPanel`). `SetDnDRollsEnabled` broadcasts `OnDnDModeChanged`.

The switch only affects calls that go through `PerformSkillCheck` / `PerformFineSkillCheck` or check `IsDnDRollsEnabled()`:

| Uses the switch | Always rolls |
|---|---|
| Attack roll in `UDAExecCalc_Damage` | Bandaging, haggling, dowsing, chests and bells, tavern dice (all call the static `RollD20` or `RollDice`) |
| Acrobatics vault and mantle | Unwired helpers: craft quality, catalysts, salvage |

With the switch off, `PerformSkillCheck` returns a bypass result (raw 10, `bSuccess` true, no crits, no broadcast); the damage and acrobatics code skip their roll entirely. With it on, `PerformSkillCheck` broadcasts `OnDiceRoll` with the result.

### Attack roll inside damage

In `UDAExecCalc_Damage` (server), after the ordinary crit chance roll, when the switch is on for the server's game instance:

| | Value |
|---|---|
| Attack modifier | round(source `CritChance` / 5): +2 for a player's default 10% crit chance, +0 for enemies |
| Defence DC | 10 + round(target `DamageReduction` / 10): 10 against no reduction |
| Natural 20 | Forced critical hit, damage x 1.25, then the crit multiplier (x1.5 at default `CritDamage`) |
| Natural 1 | No crit, damage x 0.25 |
| Other miss | No crit, damage x 0.55 |
| Hit | Damage unchanged; the earlier crit roll stands |

A player with default stats against an unarmoured target: 5% fumbles, 30% glancing blows, 60% normal hits (10% of them crits), 5% forced crits; the average damage multiplier is about 0.90, against 1.05 with the switch off. An enemy (+0, and `CritDamage` 0) attacking a player with no damage reduction: raw 10..19 normal (50%), raw 20 forced crit at x1.25 (5%), raw 2..9 glancing at x0.55 (40%), raw 1 fumble at x0.25 (5%); about 0.79 on average. See [Combat](Combat) for the rest of the damage pipeline.

### Acrobatics check

In `UDACharacterMovementComponent::TryVaultOrMantle`, when the switch is on: `PerformSkillCheck("Acrobatics", round(Acrobatics level / 10), 8 + round(obstacle height in cm / 20))`. A natural 20 multiplies the traversal time by 0.7; a natural 1 by 1.35; any other result changes nothing. A 100 cm wall is DC 13. See [Skills and Progression](Skills-and-Progression).

### Bandaging (Herbalism)

`UDAGA_Heal::RollTotalHeal` → `FDADndWorldLogic::TryFieldTreat(BaseHeal, Herbalism modifier, BandageDC)`:

| Roll | Heal (base 45) |
|---|---|
| Natural 20 | 1.5x (67.5) |
| Met DC 8 | Full (45) |
| Missed | Half (22.5) |
| Natural 1 | None; the bandage ends at once |

- One roll counts for `BandageRollSeconds` (20 s). Starting again sooner reuses the last result; if that was a natural 1 the player is told "The bandage is spoiled. Give it a moment before you try again."
- The try trains `Check.Medicine` (Herbalism preset: 40 XP, challenge from DC 8 = 1) with source key `Bandage`.
- `bBandageRolls` off = always full healing, no roll, no training.
- `FDAFieldTreatResult::CleansedStacks` (2 on a natural 20, 1 on a success) is computed but nothing uses it yet.

### Haggling (Haggling skill)

`UDAShopSubsystem::Haggle` (module `DALivelihoods`; see [NPC Shops](NPC-Shops-and-Haggling)), from `UDAShopComponent::RequestHaggle(NpcId)`:

1. The usual shop checks pass (shops on, simulation running, NPC alive, in range, open, no grudge), and no deal with this NPC is in force (`EDAShopResult::HaggleTooSoon` otherwise).
2. `RollD20(Haggling modifier, HaggleDC 13)`, with **advantage** when the NPC counts the player as a friend (remembers a kindness).
3. `FDAHaggleBook::Record` notes the outcome for this player (by their lasting person number) and this NPC:
   - Won (and not a natural 1): a bargain of `HaggleBuyPercent` (8) off what the player buys and `HaggleSellPercent` (6) on top of what they sell, or `HaggleBuyCriticalPercent` (15) and `HaggleSellCriticalPercent` (12) on a natural 20, for `BargainSeconds` (300 s).
   - Lost: no more haggling with that NPC for `HaggleRetrySeconds` (300 s), or `HaggleInsultSeconds` (1800 s) after a natural 1.
4. The try trains `Check.Haggle` (90 XP, challenge from DC 13 = 20), source key per NPC.

Prices with a bargain come from `FDADndWorldLogic::HagglePrice(Price, BoundPrice, bBuying, Percent)` in `FDAShopLogic`: the change is rounded the haggler's way so it is worth at least one coin on cheap goods; **buying never goes below the reference price x count, selling never above it**, and neither ends up worse than the unhaggled price. So bargains can't be played against each other for profit. Percentages are clamped to 0..50.

The haggle book lives in memory only: logging out clears nothing, a server restart clears everything.

### Dowsing (Mining skill)

`/dowse` (a client chat command registered by `UDAUIChatSubsystem`) or `UDAInteractionComponent::RequestDowse` → `Server_Dowse` → `ServerTryDowse`:

1. Refused while dead or downed, when `bDowsing` is off, inside `DowsingCooldownSeconds` (20 s; "Steady your hands first (n s)."), or without `DowsingRodItemId` in the bags when one is set (none by default: "any forked stick will do"). Refusal notices are rate-limited to one per 0.25 s.
2. `UDADowsingSubsystem::FindNear` lists every `IDADowsable` actor within `DowsingRangeCm` (15,000 cm = 150 m, 2D) whose `CanBeDowsed()` is true: gather nodes of kind IronVein or SaltDeposit with charges left (`ADAGatherNode`), and treasure sites not yet emptied with `bCanBeDowsed` (`ADATreasureSite`: chests and bells).
3. One roll for the whole try: `RollD20(Mining modifier, DowsingNearDC)`.
4. `FDADowsingLogic::Sweep`: a natural 1 feels nothing. Otherwise each target in range is felt when the roll is a natural 20 or `Total >= DifficultyAt(distance)`, where the DC rises evenly from `DowsingNearDC` (8) at the player's feet to `DowsingFarDC` (18) at the end of the range. The nearest `DowsingMaxFinds` (3) are kept.
5. Each find is described by compass bearing (8 directions, +X north, +Y east, or "underfoot" within 300 cm) and strength ("strongly" above 0.75, "steadily" above 0.4, else "faintly"; strength = 1 - distance / range). The notice reads "Dowsing: you roll {total}. The rod pulls north-east, strongly; ..." or "The rod hangs still." for both a miss and an empty field.
6. Only when something was in range, the try trains `Check.Dowse` (Mining preset: 40 XP, challenge from DC 8 = 1), source key `Dowsing`, won if anything was felt.

### Chests and buried bells

`ADATreasureSite` ([DATreasureSite.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/World/DATreasureSite.h)) is the base of `ADABarrowChest` and `ADABuriedBell`. Every number is on the placed actor (category Treasure):

| Property | Base default | `ADABarrowChest` | `ADABuriedBell` |
|---|---|---|---|
| `DifficultyClass` (1..35) | 12 | 14 | 11 |
| `SkillId` | None (luck alone) | `Skill_Lockpicking` | `Skill_Mining` |
| `TrainsActivity` | None (teaches nothing) | `Check.Lockpick` | `Gather.Rock` |
| `RequiredItemId` | None | None | None |
| `PerPlayerCooldownSeconds` | 5 s | 5 s | 4 s |
| `RefillSeconds` | 0 (once, for good) | 14,400 s (4 h, real time, counts while the server is down) | 0 (never refills) |
| `bCanBeDowsed` | true | true | true |
| Contents | | 1..3 copper ingots; amber beads (50%), bone comb (35%), silver-mounted horn cup (15%) | 4..6 copper ingots, 1..2 tin ingots; prayer beads (50%) |

The roll (`ADATreasureSite::ServerInteract`, server only):
1. An Empty site refuses. An Open site gives its waiting contents to whoever uses it.
2. Per-player cooldown, then the required item if one is set.
3. A seeded stream (site name hash, attempt counter, frame counter) rolls `RollToOpen(skill modifier)`: a plain `RollD20` for bells; `FDADndWorldLogic::TryPickLock` for chests.
4. **Picks** (only when `RequiredItemId` is set): a successful pick uses one up, except on a natural 20; a natural 1 breaks one (and fails); an ordinary failure costs nothing.
5. The try trains `TrainsActivity` through `RecordTry` (source key: the site's name). The player sees the roll.
6. On success the contents are rolled once and go into the bags all or nothing; if they don't fit the site stays Open with them inside. Weapons and armour in the list are skipped with a warning; coin cannot be listed.

Chests rate challenge 30 for Lockpicking (DC 14). Bells train `Gather.Rock`, whose fixed challenge 10 in the Mining preset is used instead of the DC. Emptied sites are saved in the `DATreasures` world section (see Saving).

### Tavern dice (2d6)

`ADATavernDiceTable` ([DATavernDiceTable.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Tavern/DATavernDiceTable.h), module `DALivelihoods`, because `DAGameplay` can't see NPC purses):

| Property | Default | Meaning |
|---|---|---|
| `WagerCoin` | 10 (1..100,000) | What each side stakes |
| `PerPlayerCooldownSeconds` | 3 s | One player's wait between rounds |
| `HostRole` | `Cook` | The role that keeps the table and plays first (Carpenter, Smith, Tanner, Cook, Soldier, Labourer, Farmer); None = whoever is nearest |
| `bNeighboursPlay` | true | When no host can cover the stake, any neighbour who can sits down |
| `NeighbourhoodRadius` | 6000 cm | NPCs whose home is within this distance come to the table |

A round (`ServerInteract`, server only):
1. Refused inside the cooldown or if the player can't afford the stake.
2. `FindOpponent`: among living NPCs near the table whose spendable coins (`FDAShopLogic::SpendableCoins`, above what their trade keeps back) cover the stake and who hold no grudge against the player, prefer the host role, then the nearest home. Nobody: "Nobody here will match that stake."
3. A seeded stream (table name hash, round counter, frame counter) plays `FDADndWorldLogic::PlayTavernDiceRound` on copies of both purses: each side rolls `RollDice(2, 6)`; higher roll wins the other's stake; a tie returns both. The function refuses a wager of 0 or less, above the maximum (the table passes `WagerCoin` as the maximum), or one either purse can't cover, and undoes a move that fails halfway, so **coin is always conserved**.
4. The difference moves: the player's wallet first (only it can refuse), then the NPC's purse.
5. The player sees "You roll {n}, {NPC name} rolls {m}. You win/lose {x} coin." or "A tie: you both take your stake back." Every machine near the table gets `Multicast_RoundPlayed` → the Blueprint event `OnDiceRoundPlayed(PlayerRoll, HouseRoll, CoinDelta)` for dice and sound.

Tavern dice do not use or train any skill. No map has a table placed yet (per `Docs/TDD/12-Livelihoods.md`). The mesh is the engine cylinder until a real table is set.

### The curved fine-roll foundation

For checks that need more resolution than 5% steps, `UDADiceSubsystem` has a family of multi-die rolls whose sum forms a bell curve (most results near the middle, extremes rare):

| Function | Dice | Range | Mean | Crit at or above | Fumble at or below |
|---|---|---|---|---|---|
| `RollCurved264` | 3d88 | 3..264 | 133.5 | 252 | 15 |
| `RollCurved1000` | 4d250 | 4..1000 | 502 | 960 | 40 |
| `RollPrecision10000` | 5d2000 | 5..10000 | 5002.5 | 9600 | 400 |

All three call `RollCurvedMulti(DieCount, DieSides, CritThreshold, FumbleThreshold, Modifier, DC, Mode, Label, Stream)`, which returns an `FDAFineRollResult`: `Raw264` (the kept sum, whatever the scale), `Second264` (the other sum with advantage or disadvantage), `Modifier`, `Total`, `DifficultyClass` (at least 1), `Margin` = Total - DC, and the crit, fumble and success flags. Success = not a fumble, and either a crit or `Total >= DC`. On 3d88 a crit and a fumble each come up about 0.07% of the time, and a roll of 195 or more about 8.8%.

Converting tabletop DCs: `ConvertD20ToDC264(DC)` = clamp(DC x 13, 10, 264) (DC 15 → 195); `ConvertD20ToDC1000(DC)` = clamp(DC x 50, 25, 1000) (DC 15 → 750). `PerformFineSkillCheck` rolls 3d88, broadcasts `OnFineDiceRoll`, and with the switch off returns a bypass result (raw 133, success). `FDAFineRollResult::FormatSummary` gives text like `[Smithing] 3d88(150)+10 = 160 vs DC 140 (Margin +20) -> SUCCESS` (`BREAKTHROUGH!`, `BOTCH!`).

Nothing in gameplay calls these yet; only the test `DA.Gameplay.Dice.Curved264BellCurve` does.

### Other dice helpers

- `RollDice(Count, Sides, Modifier, Stream)`: NdS+M, count clamped to 1..100, sides at least 1.
- `TryParseAndRoll(Expression, OutFormatted, OutTotal, Stream)`: parses "1d20+3", "2d6-1", "d20" (spaces ignored, case-insensitive); count 1..100, sides 2..1000; returns text like `2d6+3 [4,5] = 12`. No chat command calls it on master.

Built and tested but not wired into gameplay (only their tests call them):

| Helper | File | Roll |
|---|---|---|
| `FDAFableRenownAndCraftLogic::RollCraftQuality` | `World/DAFableRenownAndCraftQuality.cpp` | d20 + skill vs recipe DC: natural 20 or DC+10 = Masterwork (x1.25 stats and value), DC+5 = Fine (x1.12), success = Standard, failure = Crude (x0.85) |
| `FDACatalystAndSalvageLogic::RollMonsterCatalystDrop` | `Crafting/DACatalystAndSalvage.cpp` | d20 + hunter skill vs DC 10 + enemy tier (1..5) |
| `FDACatalystAndSalvageLogic::SalvageBrokenGear` | same | d20 + skill vs DC 12: success = scrap + 1 (+2 on a natural 20), failure = half |
| `FDACatalystAndSalvageLogic::CraftWithCatalyst` | same | d20 + skill + catalyst quality (0..6) vs recipe DC; Masterwork on a natural 20 or DC+10 |
| `FDADndWorldLogic::TryHagglePrice` | `Dice/DADndWorldInteractions.cpp` | An all-in-one haggle; the shop uses `RollD20` and `FDAHaggleBook` instead |

---

## How it works

| Piece | Module | File | Role |
|---|---|---|---|
| `UDADiceSubsystem`, `FDADiceRollResult`, `FDAFineRollResult`, `EDADiceRollMode` | DAGameplay | [DADiceSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Dice/DADiceSubsystem.h) | Dice maths, the D&D switch, roll events |
| `FDAWorldDiceRules` | DAGameplay | [DADndWorldInteractions.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Dice/DADndWorldInteractions.h) | World check numbers, skill modifier, challenge for a DC, haggle percent |
| `FDASkillChecks` | DAGameplay | same | Player skill modifier, recording a try, describing a roll |
| `FDADndWorldLogic`, `FDALockpickResult`, `FDAHaggleResult`, `FDAFieldTreatResult`, `FDATavernDiceResult` | DAGameplay | same | Pure lockpick, haggle price, field treatment and tavern dice rules |
| `UDAWorldDiceSettings` | DAGameplay (private) | `Private/Dice/DAWorldDiceSettings.h` | Project Settings page |
| `FDADowsingLogic`, `FDADowsingReading`, `UDADowsingSubsystem`, `IDADowsable` | DAGameplay | `Public/World/DADowsing.h`, `DADowsingSubsystem.h`, `DADowsable.h` | Dowsing |
| `ADATreasureSite`, `ADABarrowChest`, `ADABuriedBell` | DAGameplay | `Public/World/DATreasureSite.h`, `Public/Loot/DABarrowChest.h`, `Public/World/DABuriedBell.h` | Checked containers |
| `UDAGA_Heal` | DAGameplay | `Public/Abilities/DAGA_Heal.h` | Bandage roll |
| `UDAExecCalc_Damage` | DAGameplay | `Public/Effects/DAExecCalc_Damage.h` | Attack roll |
| `UDACharacterMovementComponent` | DACharacters | `Public/DACharacterMovementComponent.h` | Acrobatics roll |
| `UDAShopSubsystem`, `FDAHaggleBook`, `FDAShopLogic` | DALivelihoods | `Public/Shops/` | Haggling |
| `ADATavernDiceTable` | DALivelihoods | `Public/Tavern/DATavernDiceTable.h` | Tavern dice |

The pure functions take an optional `FRandomStream`, so tests and seeded server code get replayable results.

---

## Server authority and replication

- Every world check and the attack roll run on the server. Clients send only a request (interact with an actor, `Server_Dowse`, `RequestHaggle`); nothing the client sends picks a DC, a modifier, a price or a roll.
- Results reach the player who rolled as a HUD line (`UDAInteractionComponent::ServerNotify`). The tavern table also multicasts the round (unreliable) for dice and sound on nearby machines. Treasure site state (Closed, Open, Empty) replicates for its Blueprint event `OnTreasureStateChanged`.
- The D&D switch is per game instance. The **server's** flag decides attack rolls (the damage calculation runs on the server). The Acrobatics roll runs where the vault runs. Toggling the Settings row on a client connected to a dedicated server changes only that client's flag (see Known gaps).
- Coin and items move only through server code that checks before it moves: the tavern plays on purse copies and moves the difference, treasure contents go in all or nothing, haggled prices are bounded by the reference price.

---

## Data assets, settings and content

### Project Settings > Game > DarkAge World Dice

`UDAWorldDiceSettings` holds one `FDAWorldDiceRules` (saved to `Config/DefaultGame.ini`; master has no section for it, so the defaults ship). Other modules read it with `FDAWorldDiceRules::Get()`.

| Category | Setting | Default | Limits | Meaning |
|---|---|---|---|---|
| Skill Checks | `SkillLevelsPerPoint` | 10 | >= 1 | Skill levels for each +1 on the d20 |
| Skill Checks | `MaxSkillBonus` | 12 | 0..30 | Most a skill can add |
| Skill Checks | `FailedTryTeaches` | 0.4 | 0..1 | What a failed try teaches, as a share of a won one |
| Haggling | `HaggleDC` | 13 | 1..35 | What the customer's d20 must reach |
| Haggling | `HaggleBuyPercent` | 8% | 0..50 | Off the asking price after a won haggle |
| Haggling | `HaggleBuyCriticalPercent` | 15% | 0..50 | ...after a natural 20 |
| Haggling | `HaggleSellPercent` | 6% | 0..50 | On top of what they pay after a won haggle |
| Haggling | `HaggleSellCriticalPercent` | 12% | 0..50 | ...after a natural 20 |
| Haggling | `BargainSeconds` | 300 s | >= 10 | Real seconds a bargain holds with that shopkeeper |
| Haggling | `HaggleRetrySeconds` | 300 s | >= 10 | Wait after a lost haggle |
| Haggling | `HaggleInsultSeconds` | 1800 s | >= 10 | Wait after a natural 1 |
| Bandaging | `bBandageRolls` | true | | Off = always full healing |
| Bandaging | `BandageDC` | 8 | 1..35 | |
| Bandaging | `BandageRollSeconds` | 20 s | >= 0 | One roll counts this long |
| Dowsing | `bDowsing` | true | | Dowsing on or off |
| Dowsing | `DowsingRangeCm` | 15,000 cm | >= 100 | How far a rod reaches |
| Dowsing | `DowsingNearDC` | 8 | 1..35 | DC for something underfoot |
| Dowsing | `DowsingFarDC` | 18 | 1..35 | DC at the end of the range |
| Dowsing | `DowsingMaxFinds` | 3 | 1..8 | Most finds one try points to |
| Dowsing | `DowsingCooldownSeconds` | 20 s | >= 1 | Real seconds between one player's tries |
| Dowsing | `DowsingRodItemId` | None | | An item the player must carry; None = any forked stick |

### Other settings

| Where | Setting | Default |
|---|---|---|
| `UDADiceSubsystem` (config `Game`, per user) | `bDnDRollsEnabled` | true |
| Console | `da.DnDRolls` | 1 (mirrors the flag) |
| Project Settings > DarkAge Combat | `BandageTotalHeal` | 45 (the base the bandage roll scales) |
| Placed actors | Treasure site and tavern table properties | See tables above |
| Placement script | `scripts/editor/place_chests_and_bells.py` | Places chests and bells on Lvl_SunderedReach (`--plan` shows the numbers without Unreal) |

---

## Saving

- **Treasure sites:** emptied sites are saved in the `DATreasures` world section by the ID (`SiteGuid`) they were given when placed in the editor, with a real-time refill date. An Open site that nobody emptied is Closed again after a restart. A site spawned while playing has no ID and is not saved.
- **Haggle book:** memory only; a server restart clears every bargain and every lockout.
- **Tavern dice:** nothing of its own; the coin moved is saved with the player's wallet and the NPC's record.
- **Bandage roll memory, dowsing cooldowns, treasure cooldowns:** memory only.
- **D&D switch:** saved in the local user's game config by `SaveConfig()` when changed.
- **Skill experience from tries:** saved in `DASkills` (see [Skills and Progression](Skills-and-Progression)).

---

## Console and admin commands

| Command | What it does |
|---|---|
| `da.DnDRolls` | Console variable that mirrors the D&D switch (set from the flag; see Known gaps) |
| `/dowse` | Chat command: hold out a dowsing rod |
| Settings > Interface > d20 rolls | Toggles the local game instance's D&D switch |

There is no `/roll` chat command on master, although the subsystem's header comment mentions one and `TryParseAndRoll` exists for it.

---

## Tests

Filter `DA.` (with the dot).

| Test | Covers |
|---|---|
| `DA.Gameplay.Dice.D20AndExpressions` | d20 range, total, advantage and disadvantage, `TryParseAndRoll`, the Acrobatics preset exists |
| `DA.Gameplay.Dice.Curved264BellCurve` | 3d88 range and mean (120..147 over many rolls), margin, advantage, DC conversions, 4d250 and 5d2000 ranges and means |
| `DA.Gameplay.DndWorld.SkillModifier` | `ModifierForLevel`, including that an uncapped skill still stops at +12 |
| `DA.Gameplay.DndWorld.Lockpick` | Pick use and breakage |
| `DA.Gameplay.DndWorld.HagglePrice`, `.HaggleBounds` | Haggled price rounding and bounds |
| `DA.Gameplay.DndWorld.TavernDiceConservation` | Coin conserved in every outcome |
| `DA.Gameplay.World.DowsingRodSearch` | Bearings, DCs by distance, sweep |
| `DA.Gameplay.World.Treasure.Contents`, `.DefaultsAreRealItems`, `.EmptiedSitesAreSaved` | Treasure contents and saving |
| `DA.Livelihoods.Shop.Haggle`, `.HaggleBook` | Shop haggling and the haggle book |
| `DA.Gameplay.Crafting.D20CraftQuality`, `.MonsterCatalysts`, `.OutlawSalvage` | The unwired crafting dice helpers |

Build status of individual features: see CHANGELOG.

---

## Known gaps and open work

- **The switch is local.** `bDnDRollsEnabled` lives on each game instance and the Settings row toggles the local one. On a dedicated server, a player's toggle does not change the server's attack rolls; on a listen server the host's toggle changes them for everyone. There is no server-side or per-player rule for it yet.
- **`da.DnDRolls` is one-way.** The console variable is set from the flag, but nothing reads it back, so typing `da.DnDRolls 0` does not change the flag.
- **World checks ignore the switch.** Bandaging, haggling, dowsing, treasure and tavern dice always roll; their own settings (`bBandageRolls`, `bDowsing`) turn them off instead.
- **The fine-roll family is not used** by any gameplay yet, nor are the catalyst and salvage rolls. Craft quality does roll now: the server rolls a d20 for quality when gear is finished at a crafting station.
- **No `/roll` chat command**, despite the header comment.
- **Low check challenges.** Bandaging and dowsing rate as challenge 1, so they stop teaching past skill level 25 (see [Skills and Progression](Skills-and-Progression)).
- **No tavern table is placed** in a map yet.
- **Field treatment's `CleansedStacks`** has no status effects to cleanse.

---

## Related pages

- [Skills and Progression](Skills-and-Progression)
- [Combat](Combat)
- [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [NPC Shops](NPC-Shops-and-Haggling)
- [Livelihoods and Jobs](Livelihoods-and-Jobs) (tavern dice table)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
