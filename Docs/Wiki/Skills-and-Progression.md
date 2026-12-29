# Skills and Progression

DarkAge has no classes and no character level. You get better at what you actually do: landing hits with a sword trains Swords, felling trees trains Woodcutting, forging trains Smithing, picking locks trains Lockpicking. **Gear sets the role** (a bow makes you an archer, plate makes you a front-liner); **skills scale how well you do it** (more weapon damage, cheaper swings, bigger gathering yields, faster crafts, better d20 rolls). A total skill-point cap means one character cannot master everything, and each skill can be set to Raise, Lock or Lower so the player chooses what gives way. Only the server grants experience, from uses it saw happen itself.

---

## How it plays

1. Every skill starts at level 1 and goes to 100 (each skill's `MaxLevel`). Skills you have never used are simply absent and count as level 1.
2. Using a skill teaches it: a hit that lands with your weapon (not a miss, not a parried or dodged blow), a craft that finishes, a gather that fits in your bags, a lock you try, a haggle you try, a bandage you roll, a vault or mantle.
3. Hard uses teach more than easy ones. Hitting a wolf teaches a novice swordsman a lot and a master nothing; fighting another skilled player keeps teaching at any level.
4. Grinding one target, one node or one skill for hours teaches less and less (repeats, fatigue and spacing limits, below).
5. Your **total skill points** (every level above 1, summed over all skills) are capped at 600: roughly six skills at the top, or a broad spread.
6. Each skill has a setting:
   - **Raise** (default): gains from use.
   - **Lock**: neither gains nor loses.
   - **Lower**: never gains; gives up a level whenever a raised skill needs room under the cap.
   With the cap full and nothing set to Lower, a raised skill stops one point of experience short of its next level.
7. When a skill gains or loses a level, the owning client hears about it (`OnSkillLevelChanged`) and the server logs `Skill_Swords 1 -> 2`.
8. Your homeland at character creation starts two skills 5 levels higher (see [Character creation bonus](#character-creation-bonus)).

---

## Rules and numbers

### The 17 preset skills

Code presets in [DASkillPresets.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Skills/DASkillPresets.cpp) (`DASkillPresets::MakeAll`) make progression work before any asset exists. The test `DA.Gameplay.Skills.Presets` checks there are exactly 17. A `DASkill` asset with the same ID replaces a preset. All presets have `MaxLevel` 100 and `XpCurveScale` 1.

**Combat** (category `Combat`): trained by `Weapon.<Kind>`, 60 XP per landed hit, challenge from the target. Effects at level 100: Damage +50%, StaminaCost -25%.

| Skill ID | Name | Activity | Description |
|---|---|---|---|
| `Skill_Brawling` | Brawling | `Weapon.Unarmed` | Fists, feet and elbows |
| `Skill_Daggers` | Daggers | `Weapon.Dagger` | Short blades |
| `Skill_Swords` | Swords | `Weapon.Sword` | Arming swords and their kin |
| `Skill_Axes` | Axes | `Weapon.Axe` | War and bearded axes (also the Pickaxe and Greataxe, which are Axe kind) |
| `Skill_Spears` | Spears | `Weapon.Spear` | Spears and polearms |
| `Skill_Archery` | Archery | `Weapon.Bow` | Bows; trained by arrows that find their mark |
| `Skill_Staves` | Staves | `Weapon.Staff` | Quarterstaves |

**Gathering** (category `Gathering`): effect at level 100: GatherYield +100% (double on average).

| Skill ID | Name | Activities (XP per use, fixed challenge) |
|---|---|---|
| `Skill_Woodcutting` | Woodcutting | `Gather.Tree` (80, 10) |
| `Skill_Mining` | Mining | `Gather.Rock` (80, 10), `Gather.SaltDeposit` (90, 20), `Gather.IronVein` (110, 35), `Check.Dowse` (40, from the check) |
| `Skill_Herbalism` | Herbalism | `Gather.HerbPatch` (80, 10), `Check.Medicine` (40, from the check; bandaging) |

**Crafting** (category `Crafting`): 100 XP per use, challenge from craft time. Effect at level 100: CraftTime -40%.

| Skill ID | Name | Recipes that train it |
|---|---|---|
| `Skill_Smithing` | Smithing | `Recipe_SmeltIron`, `Recipe_Dagger`, `Recipe_Sword`, `Recipe_Axe`, `Recipe_Pickaxe`, `Recipe_MailShirt`, `Recipe_PlateCuirass`, `Recipe_IronShield`, `Recipe_Greataxe`, `Recipe_SteelSword`, `Recipe_SteelPlate` |
| `Skill_Leatherworking` | Leatherworking | `Recipe_TanHide`, `Recipe_TanBlightedHide`, `Recipe_LeatherJerkin` |
| `Skill_Woodworking` | Woodworking | `Recipe_SawPlanks`, `Recipe_FletchArrows`, `Recipe_Spear`, `Recipe_Bow`, `Recipe_WarBow`, `Recipe_WoodShield`, `Recipe_Staff` |
| `Skill_Cooking` | Cooking | `Recipe_CookMeat`, `Recipe_SaltMeat`, `Recipe_BakeBread`, `Recipe_Bandage`, `Recipe_HealingPoultice` |

**Other** (category `Other`):

| Skill ID | Name | Activities (XP, challenge) | Effect at level 100 | What the level does |
|---|---|---|---|---|
| `Skill_Lockpicking` | Lockpicking | `Check.Lockpick` (90, from the lock) | none | Adds to the d20 (see [Dice and Checks](Dice-and-Checks)) |
| `Skill_Haggling` | Haggling | `Check.Haggle` (90, from the check) | none | Adds to the d20 |
| `Skill_Acrobatics` | Acrobatics | `Movement.Vault` (75, 15), `Movement.Mantle` (90, 25), `Movement.Dash` (45, 10) | StaminaCost -35% | Raises mantle height and speeds up vaults (hard-coded, below) |

Herbalism and Mining also add to the d20 for bandaging and dowsing, on top of their yield effect.

### Activities and matching

The server reports what happened as dotted activity names (`DASkillActivities` keeps the spellings in one place so assets and code agree):

| Use | Reported as | Reported from |
|---|---|---|
| A weapon hit that landed | `Weapon.<Kind>` (`Unarmed`, `Dagger`, `Sword`, `Axe`, `Spear`, `Bow`, `Staff`) | `FDACombatHits::ServerTrainWeaponSkill`, called by `UDAGA_MeleeAttack::ApplyHit` (melee and hitscan) and `ADAProjectile` (arrows) after `ServerApply` says the hit landed |
| A finished craft | `Recipe.<RecipeId>` plus the name of every tag on the recipe | `UDASkillComponent::HandleCraftFinished`, bound on the server to `UDAInventoryComponent::OnCraftFinished` (success only) |
| A successful gather | `Gather.<NodeKind>` (`Tree`, `Rock`, `IronVein`, `HerbPatch`, `SaltDeposit`, `Custom`) | `ADAGatherNode::ServerInteract`, after the yield fit the bag |
| A skill check | `Check.<What>` (`Lockpick`, `Haggle`, `Medicine`, `Dowse`) or a treasure site's `TrainsActivity` | `FDASkillChecks::RecordTry`, after the server's d20 |
| A vault or mantle | `Movement.Vault`, `Movement.Mantle` | `UDACharacterMovementComponent::TryVaultOrMantle`, where it has authority |

A skill lists activity keys that train it. A key matches a reported activity that is equal to it, or that starts with it followed by a dot (`Weapon` would match `Weapon.Sword`; matching is case-insensitive like `FName`). If several of a skill's keys match one use, the longest key wins, and **a skill gains at most once per use**. One use can train several skills if several match. Matches are returned in skill ID order so results never depend on load order (`FDASkillCatalog::FindMatches`).

`Gather.Custom` and recipe tags such as `Station.*` train nothing with the presets, because no preset lists them.

### How much one use teaches

```
XP = round( XpPerUse x Weight x Challenge multiplier x Repeat multiplier x Fatigue multiplier )
```

Whole points only, so saves and replays never drift. Computed in `FDASkillLogic::RecordUse` ([DASkillLogic.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Skills/DASkillLogic.cpp)).

**Weight.** 1 per hit, gather, vault or won check. A failed check counts `FailedTryTeaches` (0.4) of a won one. A craft counts `max(1, craft seconds / CraftSecondsPerUse)` uses, with `CraftSecondsPerUse` 5. Weight is clamped to 0..100.

**Challenge** (on the same 1..100 scale as the skill). The skill's activity can fix it (`FDASkillActivity::Challenge` >= 0). Otherwise the server works it out per use:

| Use | Challenge |
|---|---|
| Weapon hit on a player (with `bRatePlayerTargetsBySkill`, on) | Target's best combat skill level + target's gear score x `PlayerChallengePerGearPoint` (0.5) (`FDAPowerRating::PlayerChallenge`) |
| Weapon hit on anything else | Target's `MaxHealth` x `ChallengePerTargetHealth` (0.25): a 45-health wolf is about 11, a 100-health bandit 25. `UDASkillSubsystem::SetTargetChallengeProvider` can replace this (nothing sets one on master) |
| Craft | Craft seconds x `ChallengePerCraftSecond` (2): a 20 s sword is 40 |
| Skill check | `FDAWorldDiceRules::ChallengeForDC(DC)` = max(1, (DC - 11) x `SkillLevelsPerPoint` 10): the skill level for which an 11 on the die succeeds |
| Unknown (no target health, negative) | Counts as fair (multiplier 1) |

`FDASkillLogic::ChallengeMultiplier(Level, Challenge)`:
- Challenge at or above the skill level: 1 + min(`MaxChallengeBonus` 0.5, gap x `BonusPerLevelAbove` 0.02). A use 25 or more levels above you gives the full +50%.
- Challenge below the skill level: fades linearly from 1 to 0 over `TrivialGap` (25) levels. A use 25 or more levels below you teaches nothing.

Examples with the defaults (60 XP per sword hit):

| Swordsman level | Target | Challenge | Multiplier | XP per hit |
|---|---|---|---|---|
| 1 | Wolf (45 health) | 11.25 | 1.205 | 72 |
| 20 | Wolf | 11.25 | 0.65 | 39 |
| 37 | Wolf | 11.25 | 0 | 0 |
| 50 | Player at combat level 50 with 10 gear points | 55 | 1.10 | 66 |
| 80 | Player at combat level 10, no gear | 10 | 0 | 0 |

What the check challenge means in practice: bandaging (DC 8) and dowsing (`DowsingNearDC` 8) rate as challenge 1, so they stop teaching Herbalism and Mining past level 25; the haggle check (DC 13) rates 20 and stops teaching past 44; the default barrow chest (DC 14) rates 30 and stops past 54. A buried bell trains `Gather.Rock`, whose fixed challenge 10 is used instead.

**Repeats** (only with a tracker, which players have). Per skill and per source (a target, a node, a lock; crafts have no source): the first `RepeatFreeUses` (15) uses inside `RepeatWindowSeconds` (300 s) are full; each use after that gives `RepeatDecay` (0.75) of the one before, down to `RepeatFloor` (0.05). The window restarts once it has run out. At most 32 sources are remembered per skill (`FDASkillGainTracker::MaxSourcesPerSkill`); the oldest window is forgotten first. Target sources are keyed by the actor's unique ID; gather nodes and treasure sites by their name.

**Fatigue.** Experience recently earned in one skill fades with a half-life of `FatigueHalfLifeSeconds` (3600 s). While that faded total is at or above `FatigueSoftXp` (25,000), further gains in that skill are multiplied by `FatigueMultiplier` (0.25).

**Spacing.** Gains in one skill closer together than `MinSecondsBetweenGains` (0.2 s) are ignored entirely (guards against anything reporting too often).

The anti-farming memory (`FDASkillGainTracker`) is per player, server only, never saved and never replicated; a restart simply forgets it.

### The experience curve

Total experience to reach level L = `CurveBaseXp x (L - 1) ^ CurveExponent x XpCurveScale`, rounded, and at least L - 1 so every level costs something (`FDASkillLogic::XpForLevel`). Shipped: 250 x (L - 1)^2.

| Level | Total XP | XP for this level |
|---|---|---|
| 2 | 250 | 250 |
| 3 | 1,000 | 750 |
| 5 | 4,000 | 1,750 |
| 10 | 20,250 | 4,250 |
| 20 | 90,250 | 9,250 |
| 25 | 144,000 | 11,750 |
| 30 | 210,250 | 14,250 |
| 40 | 380,250 | 19,250 |
| 50 | 600,250 | 24,250 |
| 60 | 870,250 | 29,250 |
| 75 | 1,369,000 | 36,750 |
| 90 | 1,980,250 | 44,250 |
| 100 | 2,450,250 | 49,250 |

At a fair 60 XP per hit, level 10 in a weapon takes about 340 landed hits and level 100 about 40,800. Levels are found from experience by binary search (`LevelForXp`); experience is clamped at the top level's threshold.

### The total cap and Lower

`TotalPointCap` = 600 (0 = no cap). Total points = sum of (level - 1) over the skills the catalog knows (`FDASkillLogic::TotalPoints`). The gain walks level by level, and every level crossed needs a free point:

1. If total points are below the cap, the level goes up.
2. Otherwise a skill set to **Lower** gives up one level: the highest-level Lower skill first, ties broken by the lowest skill ID. Its experience is set to the start of its new level. The gain records it in `FDASkillGain::LoweredSkills`.
3. If no skill is set to Lower, experience stops at one point below the next level; the rest of the gain is lost (`bStoppedByCap`, outcome `CapFull`).

Players above a lowered cap keep their points; gains just stop until there is room.

Gain outcomes (`EDASkillGainOutcome`): `Gained`, `NotRaising` (Lock or Lower), `AtMaxLevel`, `CapFull`, `NothingEarned` (too easy, too repetitive, too soon, or rounded to 0).

### What each skill scales

Each effect grows linearly from nothing at level 1 to its `AtMaxLevel` value at the top level (`FDASkillLogic::EffectAtLevel`). For one use, the effect is summed over every skill the use trains (`EffectForUse`); multipliers are 1 + effect, never below 0.1 (`MultiplierForUse`).

| Effect | Applied in | Preset value at 100 | At level 25 | At level 50 | At level 75 |
|---|---|---|---|---|---|
| `Damage` | `UDAGA_MeleeAttack::GetSkilledDamage` (server), x the weapon's `BaseDamage`; also arrows | +50% | +12.1% | +24.7% | +37.4% |
| `StaminaCost` | `UDAGA_MeleeAttack::ActivateAbility`; the owner predicts from its replicated skills | -25% | -6.1% | -12.4% | -18.7% |
| `GatherYield` | `ADAGatherNode::ServerInteract`: `FDASkillLogic::ScaleYield` adds the whole part of count x bonus always and the fraction on a seeded roll; never fewer than rolled; bonus capped at 10x | +100% | +24.2% | +49.5% | +74.7% |
| `CraftTime` | `UDAInventoryComponent::ServerRequestCraft`, x the recipe's craft seconds | -40% | -9.7% | -19.8% | -29.9% |

Lockpicking, Haggling, and the check side of Herbalism and Mining scale nothing directly: their level adds to the d20 instead, +1 per 10 levels (`FDAWorldDiceRules::ModifierForLevel`: floor(level / 10), at most +12). See [Dice and Checks](Dice-and-Checks).

### Acrobatics: vault and mantle

The jump input first tries `UDACharacterMovementComponent::TryVaultOrMantle` ([DACharacterMovementComponent.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Private/DACharacterMovementComponent.cpp)):

| Property | Default | Meaning |
|---|---|---|
| `VaultTraceDistance` | 95 cm | How far ahead to look for an obstacle |
| `MinVaultHeight` | 35 cm | Lowest obstacle that counts |
| `BaseMaxMantleHeight` | 125 cm | Highest obstacle at Acrobatics level 0 |
| `BaseVaultDuration` | 0.36 s | Traversal time before skill |
| `VaultMontage`, `MantleMontage` | empty | Optional animations (play rate fitted to the duration, 0.5..2.5) |

1. A forward trace at 15 cm above `MinVaultHeight` finds the obstacle; a downward trace 28 cm past the impact finds its top.
2. Max mantle height = `BaseMaxMantleHeight` + Acrobatics level x 0.45 cm (level 1: 125.45; level 100: 170 cm). The obstacle must be between 35 cm and that.
3. If the ground 75 cm beyond the top is more than 25 cm lower, it is a **vault** over to the far side; otherwise a **mantle** onto the top. A capsule overlap check (90% size) must find standing room at the destination.
4. Duration = max(0.18, `BaseVaultDuration` - level x 0.0014) s (level 100: 0.22 s).
5. With the d20 switch on (`UDADiceSubsystem::IsDnDRollsEnabled`), a d20 "Acrobatics" check: modifier round(level / 10), DC 8 + round(height / 20). A natural 20 makes it 30% faster (x0.7); a natural 1 35% slower (x1.35). Other results change nothing.
6. The character follows a quadratic curve through an apex 14 cm above the top in `MOVE_Flying`, then returns to walking with 240 cm/s of forward speed. `OnVaultStarted(bIsVaultOver, Duration)` is broadcast for animation and sound.
7. Where it has authority, it records `Movement.Vault` or `Movement.Mantle` (challenge from the activity: 15 and 25), no source key.

The preset's StaminaCost effect (-35%) is not used by any cost yet, and `Movement.Dash` is never reported (see Known gaps).

### Power rating

`FDAPowerRating` ([DAPowerRating.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAPowerRating.h)) combines gear and combat skill into one number. It is used for the power gap on death events (see [Infamy and Bounties](Infamy-and-Bounties)) and for how much hitting a player teaches.

```
Power = GearScore x GearWeight + SkillPowerAtMax x CombatFraction ^ SkillCurveExponent
```

- **Gear score** (`FDAPowerRating::GearScore`): the sum of `EquippedEffectLevel` over the gear that grants stats (Tether gear counts only while it stands in for an empty regular slot, the same rule as gear stats). 0 with no gear.
- **Combat fraction** (`CombatSkillFraction`): each combat skill's progress = (level - 1) / (max - 1). The best counts in full; each other combat skill adds `SecondarySkillShare` of its own progress; capped at 1. Skills not in the `Combat` category are ignored.
- **Skill score** (`SkillScore`): 0 when `bIncludeCombatSkill` is off.

`FDAPowerRatingRules` lives on the infamy rules asset (`FDAInfamyRules::PowerRating`):

| Setting | Default | Meaning |
|---|---|---|
| `bIncludeCombatSkill` | true | Off = gear only |
| `GearWeight` | 1.0 | Power per gear score point |
| `SkillPowerAtMax` | 15 | Power a combat master adds on the gear scale (the default layout has ten regular slots, so about one and a half kits of level 1 gear) |
| `SkillCurveExponent` | 0.5 (0.1..1) | Below 1 = diminishing returns |
| `SecondarySkillShare` | 0.1 (0..1) | Share each other combat skill adds |

`Validate` refuses negative or non-finite numbers, an exponent outside 0.1..1, a share outside 0..1, and rules that rate everyone 0.

Skill power with the defaults and one combat skill: level 10 = 4.5, 25 = 7.4, 50 = 10.6, 60 = 11.6, 90 = 14.2, 100 = 15. So two veterans stay close (level 90 against 60 is about 1.2x) while a veteran and a newcomer are far apart.

`UDAInfamySubsystem` sets `UDAZoneRiskSubsystem::SetPowerRatingProvider` to `FDAPowerRating::RatePlayer` with these rules. `RatePlayer` reads the player's own equipment and skill components on the server.

### PvP: rating player targets by skill

`FDASkillRules::bRatePlayerTargetsBySkill` (on) makes `UDASkillSubsystem::GetTargetChallenge` rate a **player** target by `FDAPowerRating::PlayerTargetChallenge`: their best combat level (`BestCombatLevel`, at least 1) + gear score x `PlayerChallengePerGearPoint` (0.5; ten level 1 items add 5 levels). It returns below 0 (fair) when the target has no skill component. This is checked before any target challenge provider. With it off, players are rated by max health like everything else: 100 health is only challenge 25, so fighting players stopped teaching past about level 50.

---

## How it works

### Classes

| Piece | File | Role |
|---|---|---|
| `EDASkillCategory`, `EDASkillLock`, `EDASkillEffect`, `FDASkillActivity`, `FDASkillEffectSpec`, `FDASkillSpec`, `FDASkillProgress`, `FDASkillSet`, `FDASkillRules`, `FDASkillGain`, `FDASkillUse`, `FDASkillGainTracker` | [DASkillTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillTypes.h) | Plain data. No actors, so the NPC simulation and tests can use it |
| `FDASkillCatalog`, `FDASkillLogic` | [DASkillLogic.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillLogic.h) | Known skills; pure rules: curve, gains, cap and Lower, locks, sanitizing, effects, yield scaling |
| `DASkillPresets` | [DASkillPresets.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillPresets.h) | The 17 code skills and the activity prefixes (`Weapon`, `Gather`, `Recipe`, `Movement`, `Check`) |
| `DASkillActivities` | [DASkillActivities.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillActivities.h) | `ForWeapon`, `ForRecipe`, `ForGather`: activity names, spelled out so an enum rename can't rename a save key |
| `UDASkillDefinition` | [DASkillDefinition.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillDefinition.h) | Primary data asset type `DASkill`; ID = asset name |
| `UDASkillCatalogSubsystem` | [DASkillCatalogSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillCatalogSubsystem.h) | Game instance subsystem, server and clients: assets first, presets fill the gaps |
| `UDASkillComponent` | [DASkillComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillComponent.h) | On `ADAPlayerState`: server-only gains, owner-only replication, lock requests, level events |
| `UDASkillSubsystem` | [DASkillSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillSubsystem.h) | World subsystem, server only (not created on clients): saves skills in the player's file, rates weapon targets |
| `DASkillPersistence` | [DASkillPersistence.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillPersistence.h) | `DASkills` save codec |
| `UDASkillSettings` | `Private/Skills/DASkillSettings.h` | Project Settings > Game > DarkAge Skills |
| `FDAPowerRating`, `FDAPowerRatingRules` | [DAPowerRating.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAPowerRating.h) | Gear plus combat skill rating; PvP challenge |

All are in the `DAGameplay` module, except the hooks in `DACharacters` (vault and mantle) and `DALivelihoods` (gather nodes, shop haggling, tavern).

### The catalog

`UDASkillCatalogSubsystem::LoadAll` runs once per game instance: it loads every `DASkill` primary asset synchronously (so gains work on the first server tick), validates each spec with `FDASkillLogic::Validate` and adds the valid ones, then adds each preset whose ID no asset claimed. It logs "Skills: N from assets, M code presets." Without an initialized Asset Manager it uses presets only. `FDASkillLogic::Validate` refuses an empty ID, `MaxLevel` outside 2..1000, `XpCurveScale` below 0.01, an activity with no key or negative XP, and an effect outside -0.9..10.

### Gains on the server

```mermaid
flowchart LR
    A[Server sees a use:<br/>landed hit, finished craft,<br/>gather, check, vault] --> B[UDASkillComponent::ServerRecordUse<br/>activities, challenge, weight, source]
    B --> C{bSkillGainsEnabled,<br/>authority, catalog?}
    C -- no --> X[nothing]
    C -- yes --> D[FDASkillLogic::RecordUse<br/>with the player's tracker]
    D --> E[For each matching skill:<br/>lock, max level, challenge,<br/>spacing, repeats, fatigue]
    E --> F[Walk levels; cap and Lower]
    F --> G[OnSkillsChanged; per level change:<br/>OnSkillLevelChanged + ClientSkillLevelChanged]
    G --> H[Skills replicate to owner]
```

`ServerRecordUse` is C++ only and server only. Crafts are learned from the inventory's own finished-craft event, so the craft timer and recipe check both ran on the server.

### NPCs

`FDASkillSet` and `FDASkillLogic::RecordUse` need no actor and accept a null tracker (every use counts), so the NPC simulation could hold and train skills as plain data. **Not wired yet**: NPC records do not carry a skill set.

---

## Server authority and replication

- Only the server changes skills, and only from uses it saw happen itself (a hit its own sweep found, a craft its own timer finished, a gather its own node allowed, a check it rolled). **Clients never report a use.**
- The one client request is `UDASkillComponent::RequestSetSkillLock(SkillId, Lock)` → `ServerSetSkillLock` (reliable). The server rate-limits it to `MaxLockRequestsPerMinute` (30) per player and `FDASkillLogic::SetLock` refuses unknown skills and out-of-range values, so a hostile client can only change its own locks.
- `UDASkillComponent::Skills` replicates to the **owner only** (`COND_OwnerOnly`). Nobody else sees another player's skills. The owner reads it for display and to predict swing stamina costs.
- `ClientSkillLevelChanged` (reliable client RPC) tells the owner about each level change; a listen-server host already heard it on the server.
- The catalog exists on clients too (display names, stamina prediction); the skill subsystem does not (`ShouldCreateSubsystem` refuses `NM_Client`).

---

## Data assets, settings and content

### Project Settings > Game > DarkAge Skills

`UDASkillSettings` (saved to `Config/DefaultGame.ini`; master has no section for it, so the defaults ship). Every number is marked as a proposal in code.

| Setting | Default | Meaning |
|---|---|---|
| `bSkillGainsEnabled` | true | Turns gains off (levels already earned still apply) |
| `MaxLockRequestsPerMinute` | 30 | Lock changes a player may send per minute |
| `TotalPointCap` | 600 | Total skill points; 0 = no cap |
| `CurveBaseXp` | 250 | Curve base |
| `CurveExponent` | 2.0 (1..4) | Curve exponent |
| `TrivialGap` | 25 levels | A use this far below the skill gives nothing |
| `BonusPerLevelAbove` | 0.02 | Extra per level a use is above the skill |
| `MaxChallengeBonus` | 0.5 | Cap on that extra |
| `ChallengePerTargetHealth` | 0.25 | Weapon target challenge per point of max health |
| `bRatePlayerTargetsBySkill` | true | Rate player targets by combat skill plus gear |
| `PlayerChallengePerGearPoint` | 0.5 | Challenge per gear score point of a player target |
| `ChallengePerCraftSecond` | 2.0 | Craft challenge per craft second |
| `CraftSecondsPerUse` | 5 s | A craft counts one use per this many seconds |
| `RepeatFreeUses` | 15 | Full uses per source per window |
| `RepeatWindowSeconds` | 300 s | Repeat window |
| `RepeatDecay` | 0.75 | Each use after the free ones gives this share of the one before |
| `RepeatFloor` | 0.05 | Never less than this share |
| `FatigueHalfLifeSeconds` | 3600 s | Half-life of recent experience |
| `FatigueSoftXp` | 25,000 | Above this recent experience, gains are multiplied by... |
| `FatigueMultiplier` | 0.25 | ...this |
| `MinSecondsBetweenGains` | 0.2 s | Gains in one skill closer than this are ignored |

### `DASkill` assets

`UDASkillDefinition` (primary asset type `DASkill`, scanned under `/Game/DarkAge` by `Config/DefaultGame.ini`). The asset name is the skill ID; an asset called `Skill_Swords` replaces that preset. Its `Spec` (`FDASkillSpec`) holds:

| Field | Default | Meaning |
|---|---|---|
| `DisplayName`, `Description` | | Shown in UI |
| `Category` | Other | Grouping on screen; `Combat` also decides which skills count in the power rating |
| `MaxLevel` | 100 (2..1000) | Top level |
| `XpCurveScale` | 1.0 (>= 0.01) | Multiplies the shared curve |
| `Activities` | | `FDASkillActivity`: `ActivityKey`, `XpPerUse` (default 100), `Challenge` (default -1 = worked out per use) |
| `Effects` | | `FDASkillEffectSpec`: `Effect`, `AtMaxLevel` |

The editor's data validation reports invalid specs as errors and warns when nothing trains the skill.

### Character creation bonus

`FDACharacterCreation::ApplyHomelandSkills` raises each of the homeland's skills by `HomelandSkillLevels` (5), never past the skill's top level or the total cap, and sets experience to the start of the new level. Homelands in `Content/DarkAge/Data/CharacterCreation.json` (see [Character Creation](Character-Creation)):

| Homeland | Skills |
|---|---|
| Heartvale | Swords, Cooking |
| Saltmarch | Axes, Woodworking |
| Thornwold | Herbalism, Woodcutting |
| Ashen Steppe | Archery, Leatherworking |
| Hollow Crowns | Mining, Smithing |

---

## Saving

Player section **`DASkills`**, version 1, in the player's own file next to the inventory, registered with `UDAPersistenceSubsystem::RegisterPlayerSection` by `UDASkillSubsystem::OnWorldBeginPlay`.

Layout (`FDASaveWriter`, little-endian): `u32` count, then per skill: name `SkillId`, `i64` Xp, `u8` Lock. Levels are not stored; they are recomputed from experience on load, so a retuned curve applies to everyone.

- A player with no skills writes no section.
- The reader (`DASkillPersistence::Read`) refuses a different version, a bad count (more than `MaxSkills` 1024), truncated data, an empty ID, negative experience, a lock above Lower, a duplicate ID and trailing bytes, without touching the player. A refused section blocks that player's load like every other section.
- On load, `ServerSetSkillSet` sanitizes (`FDASkillLogic::Sanitize`): levels recomputed, experience clamped to the top level, duplicates and bad entries dropped, and resets the anti-farming tracker.
- Skills whose asset was removed are kept unchanged, so deleting an asset never wipes progress. Points above a lowered cap are kept.

---

## Console and admin commands

There is no console or admin command to view, grant or set skills on master. The server log shows level changes (`<PlayerState>: Skill_X 1 -> 2`) and the catalog load line. `RequestSetSkillLock` is callable from Blueprint.

---

## Tests

Filter `DA.` (with the dot). Files: [DASkillTests.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DASkillTests.cpp), `DASkillWiringTests.cpp`, `DAPowerRatingSkillTests.cpp`, `DAPowerRatingTests.cpp`.

| Test | Covers |
|---|---|
| `DA.Gameplay.Skills.Curve` | Curve thresholds and level lookup |
| `DA.Gameplay.Skills.Gain.Basic`, `.ActivityMatching`, `.Challenge`, `.Locks`, `.TotalCap` | Gains, key matching, challenge multiplier, Lock/Lower, cap |
| `DA.Gameplay.Skills.AntiFarm.Repeats`, `.FatigueAndSpacing` | Repeat, fatigue and spacing rules |
| `DA.Gameplay.Skills.Effects` | Effects and multipliers |
| `DA.Gameplay.Skills.Sanitize` | Load-time cleanup |
| `DA.Gameplay.Skills.Persistence` | `DASkills` codec |
| `DA.Gameplay.Skills.Presets` | 17 presets, one skill per weapon kind and node kind, "one sword forge is 4 uses at +50%" = 600 XP, level 2 at 250 |
| `DA.Gameplay.Skills.Wiring.EveryWeaponKindHasASkill`, `.EveryPresetRecipeHasASkill`, `.PlayerStateHasSkills` | Engine-side wiring |
| `DA.Gameplay.Skills.PvP.ChallengeFollowsTargetSkill`, `.VeteransStillGainFromEachOther` | PvP challenge |
| `DA.Gameplay.Infamy.Power.Skill.*` (`CountsCombatSkillsOnly`, `DiminishingReturns`, `OffMeansGearOnly`, `RulesValidate`, `VeteranInCheapGearIsNotWeak`, `VeteranMayStillDefendThemselves`, `VeteransStayPeers`, `ZoneAndSeasonStillApply`) | Power rating with skill |
| `DA.Gameplay.Infamy.Power.GearScoreCountsStatActiveGear` | Gear score |
| `DA.Gameplay.Dice.D20AndExpressions` | Also checks the Acrobatics preset is registered |

Build status of individual features: see CHANGELOG.

---

## Known gaps and open work

- **No skill screen.** No UI reads `UDASkillComponent` yet; lock settings can only be changed through `RequestSetSkillLock`.
- **No admin command for skills** (view, grant, set level).
- **Acrobatics' StaminaCost effect is unused** and `Movement.Dash` is never reported. Mantle height and vault speed use hard-coded per-level numbers rather than skill effects.
- **Vault and mantle** run where the jump is pressed and record their skill use only where they have authority; on a dedicated server a remote client's vaults may not train Acrobatics and the traversal is not part of the predicted movement. Needs testing.
- **Check challenges are low.** Bandaging and dowsing (challenge 1) stop teaching past level 25, haggling past 44, the default chest past 54 (see the challenge examples above). Whether that is intended is open.
- **NPCs do not carry skills.** Adding them needs a field on the NPC record, an NPC save codec version bump and a `RecordUse` call where NPCs craft.
- **No target challenge provider** is set, so enemies are rated by max health, not by their definition's `Level`.
- **Open design questions** (from `Docs/TDD/14-Skills.md`): every number; the preset list; how much gear should count in a player target's challenge; whether hits on a dodging (invulnerable) target should teach (on master they do not, since they are `Avoided`); the combat skill weight in the infamy power rating.
- Uncapped mastery is on master: the 600-point total and the per-skill limit of 100 are gone, and gains shrink above 100. Balancing high-level gains and the high-tier nodes and recipes still needs playtesting.

---

## Related pages

- [Combat](Combat)
- [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge)
- [Dice and Checks](Dice-and-Checks)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [Character Creation](Character-Creation)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Architecture and Modules](Architecture-and-Modules)
