# 14 · Classless skills

Status: **UNBUILT**. Written in the cloud without an Unreal compiler. The plain rules and their tests compiled and
passed in a stand-in g++ build; the engine code (component, subsystems, hooks) has not been compiled or run.
Branch `feature/skill-progression`. Server-authoritative C++; Project Settings and data assets only tune.

## The idea

There are no classes and no character level. You get better at what you do: landing hits with a sword trains
Swords, felling trees trains Woodcutting, forging trains Smithing. **Gear sets the role** (a bow makes you an archer,
plate makes you a front-liner); **skills scale how well you do it**.

**Mastery is uncapped** (Raioix, Dec 21 2026). There is no total point cap and no top level: a skill keeps rising past
its mastery level (100 in every preset), with shrinking gains, slowly growing effects, and rust when it goes unused.
See "Mastery and rust". Each skill has a setting:

| Setting | What it does |
|---|---|
| Raise (default) | Gains from use. |
| Lock | Never gains, and never gives way to another skill. |
| Lower | Never gains; gives up a level whenever a raised skill needs room under a total cap. |

No setting protects a skill from rust. `TotalPointCap` still exists for servers that want a cap, and ships as 0 (none);
Lower only matters when it is set. With a cap full and nothing set to Lower, a raised skill stops one point short of its next level.

## Pieces

| Piece | Where | In one line |
|---|---|---|
| Plain data | `DAGameplay/Skills/DASkillTypes.h` | Skill specs, a character's `FDASkillSet`, the shared `FDASkillRules`, and the short-lived anti-farming tracker. No actors. |
| Rules | `DAGameplay/Skills/DASkillLogic` | `FDASkillCatalog` and `FDASkillLogic`: curve, gains, mastery, rust, optional cap and Lower, locks, sanitizing, effects. Pure functions. |
| Presets | `DAGameplay/Skills/DASkillPresets` | 14 code skills so it works before any asset exists. A `DASkill` asset with the same name wins. |
| Asset | `UDASkillDefinition` (primary asset type `DASkill`, under `/Game/DarkAge`) | One skill: display, mastery level, curve scale, what trains it, what it improves. |
| Catalog | `UDASkillCatalogSubsystem` (game instance, server and clients) | Assets first, presets for the gaps. |
| Player | `UDASkillComponent` on `ADAPlayerState` | Server-only gains, owner-only replication, lock requests, level-change events. |
| Server | `UDASkillSubsystem` (world, server only) | Saves skills in the player's file and rates weapon targets. |
| Settings | Project Settings → Game → DarkAge Skills (`UDASkillSettings`) | The curve, mastery, rust, optional cap and anti-farming numbers; a switch to stop gains. |

## Activities

The server reports what happened as dotted activity names. A skill lists the activity keys that train it; a key
matches an activity that is equal to it or starts with it and a dot (`Weapon` matches `Weapon.Sword`). If several of
a skill's keys match, the longest wins, and a skill gains at most once per use.

| Use | Reported as | Reported from |
|---|---|---|
| A weapon hit that landed | `Weapon.<Kind>` (`Unarmed`, `Dagger`, `Sword`, `Axe`, `Spear`, `Bow`, `Staff`) | `UDAGA_MeleeAttack::ApplyHit`, after the server's own sweep or trace found the target |
| A finished craft | `Recipe.<RecipeId>`, plus each recipe tag's name | `UDAInventoryComponent::OnCraftFinished` on the server (success only) |
| A successful gather | `Gather.<NodeKind>` (`Tree`, `Rock`, `IronVein`, `HerbPatch`, `SaltDeposit`, `BlackOak`, `BarrowYew`, `DeepVein`, `PaleVein`, `MoonwortPatch`, `MandrakePatch`, `Custom`) | `ADAGatherNode::ServerInteract`, after the yield fit the bag |
| A skill check in the world | `Check.<What>` (`Lockpick`, `Haggle`, `Medicine`, `Dowse`) | `FDASkillChecks::RecordTry`, after the server's d20; a lost check teaches `FailedTryTeaches` of a won one |

Clients never report a use. The only client request is the lock setting for a known skill.

### Chests and buried bells

`ADATreasureSite` (`World/DATreasureSite.h`) is the base of `ADABarrowChest` and `ADABuriedBell`. Every number is on the
placed actor, category Treasure: difficulty, skill, what a try trains, an item the player must carry, contents, refill
time, whether a dowsing rod finds it. Blueprints react to `OnTreasureStateChanged` (Closed, Open, Empty).

- A won check rolls the contents once. They go into the bags all or nothing; if they do not fit, the site stays Open
  with them inside, and anyone may take them. An Open site that nobody empties is Closed again after a restart.
- Coin cannot be listed, and weapons and armour are skipped with a warning: crafters make those.
- Emptied sites are saved by the ID they were given when placed in the editor, with a real-time refill date. Bells
  never refill. A site spawned while playing has no ID and is not saved.
- `scripts/editor/place_chests_and_bells.py` puts them on Lvl_SunderedReach (`--plan` shows the numbers without Unreal).

## How much a use teaches

`XpPerUse × weight × challenge × mastery × repeats × fatigue`, rounded to whole points.

- **Weight**: 1 per hit or gather. A craft counts `max(1, craft seconds / CraftSecondsPerUse)` uses (capped at 100).
- **Mastery**: 1 up to the mastery level, then `1 / (1 + levels above / MasteryGainHalfLevels)`.
- **Challenge**: on the same scale as the skill's levels. Fixed per activity in the skill's data, or worked out per
  use: a weapon target's max health × `ChallengePerTargetHealth` (a 45-health wolf is about 11), a craft's seconds ×
  `ChallengePerCraftSecond`. A use `TrivialGap` levels below the skill teaches nothing; harder uses teach up to
  `MaxChallengeBonus` more. A **player** target (`bRatePlayerTargetsBySkill`, on by default) is rated by their best
  combat skill level plus their gear score x `PlayerChallengePerGearPoint` (0.5), so two veterans keep teaching each
  other at any level while a veteran hitting a newcomer learns nothing (`FDAPowerRating::PlayerChallenge`).
  `UDASkillSubsystem::SetTargetChallengeProvider` can replace the health rule for everything else (for example with
  enemy definitions' `Level`).
- **Repeats**: the first `RepeatFreeUses` uses of one source (a target, a node) in `RepeatWindowSeconds` are full;
  each one after gives `RepeatDecay` of the one before, down to `RepeatFloor`. Crafting has no source.
- **Fatigue**: experience earned in one skill fades with a one-hour half-life; above `FatigueSoftXp` further gains
  are multiplied by `FatigueMultiplier`.
- **Spacing**: gains in one skill closer than `MinSecondsBetweenGains` are ignored.

The anti-farming memory is per player, server only, never saved. NPCs can use the same rules without it.

The curve: level L needs `CurveBaseXp × (L − 1) ^ CurveExponent × XpCurveScale` total experience
(shipped: 250 × (L − 1)², so level 2 at 250, level 10 at 20,250, level 100 at 2,450,250).

## Mastery and rust

| Rule | Setting (shipped) | Result |
|---|---|---|
| Shrinking gains | `MasteryGainHalfLevels` (25) | A use at level 125 teaches half, at 200 a fifth. Never zero. |
| Slow effects | `MasteryMaxExtraEffect` (0.2), `MasteryEffectHalfLevels` (50) | Effects approach 1.2 times their mastery value and never pass it. |
| Rust grace | `RustGraceDays` (7) | Real days a skill can go unused before anything happens. Time offline counts. |
| Rust | `RustHalfLifeDays` (30, 0 = off) | After the grace days, experience above the mastery level halves every 30 days. |

- **Balance.** A +50% weapon skill gives +55% at level 150 and stays under +60% at any level. The power rating uses the
  same number (`FDASkillLogic::EffectFraction`), so it follows real strength. Formulas that read a level directly
  (mantle height, vault time, the acrobatics roll) use `UDASkillComponent::GetEffectiveSkillLevel`, which flattens the same way.
- **Challenge for masters.** Above mastery, anything at least as hard as the mastery level counts as fair, so a level
  180 smith still learns from the hardest work there is. Easy uses still teach nothing.
- **Rust never touches the mastery level itself.** Any use of the skill restarts its clock, even one that teaches
  nothing or on a locked skill. It is worked out on login, before each use, and every ten minutes for idle skills.
- `FDASkillLogic::LevelLimit` (10,000) only keeps the arithmetic safe; it is not a design cap.

## Harder work for practised hands

Status: **UNBUILT**. A use stops teaching 25 levels below the skill, and the first presets were easy, so most skills
stalled: Woodcutting and Herbalism near 35, Cooking 37, Acrobatics 50, Leatherworking 55, Mining 60, Woodworking 61.
Two harder tiers now follow the first. Each opens before the one below it runs dry, and master work carries a skill past 100.

| Skill | Seasoned (level needed) | Master (level needed) |
|---|---|---|
| Woodcutting | Black oak (25) | Barrow yew (65) |
| Mining | Deep iron seam (45) | Pale vein (75) |
| Herbalism | Moonwort (25) | Mandrake (65) |
| Woodworking | Black oak planks 30, shield 45, spear 50 | Yew staves 70, barrow yew longbow 80 |
| Smithing | Fine steel 45, sword 50 | Pale ingot 75, pale sword 80, pale harness 90 |
| Leatherworking | Oak-tanned leather 35, coat 45 | Boiled leather 70, harness 80 |
| Cooking | Raised game pie 20, moonwort salve 25 | Feast platter 60, mandrake draught 65 |
| Acrobatics | Any climb: a ledge is as hard as the level it takes to reach it | The same |

- **The level needed** is `RequiredSkill` and `RequiredSkillLevel` on a recipe or a node's rules, checked on the server
  (`UDASkillComponent::MeetsRequirement`). The prompt and the crafting window say what is missing. Rust stops at 100, so
  it never shuts a door again.
- **Nothing new drops or is sold.** Materials come only from nodes, goods only from recipes, and no merchant lists either.
- **Gear** is a small step above the tempered pieces: swords 34, 36, 38 damage; war bow 36, longbow 40. Armour protects by class alone, so
  the new coats, harnesses and shield differ from older ones by weight only.
- **Climbs** (`FDASkillLogic::ClimbChallenge`) need walls between about 1.4 and 1.8 m high. How many the map has is not checked.
- **On the map**, `scripts/editor/place_rich_nodes.py` sets 57 stands of four nodes: seasoned ones at least 250 m from any
  settlement, master ones at least 500 m and each with a beast or Rootrot region on it. It uses the new terrain's lands,
  ore deposits and water when those files exist. `--plan` prints the plan without Unreal. Until it is run, no such node is in the level.

Salves and food can be used from the bag (see "Using items up" in [06-Items-and-Inventory.md](06-Items-and-Inventory.md)). Not done: the mandrake draught has no effect yet, so it is a trade good. NPCs
don't make or gather any of this. No icons or meshes of their own yet.

## What skills improve

Each effect grows linearly from nothing at level 1 to its `AtMastery` value at the mastery level, then slowly as above,
and applies to uses the skill trains.

| Effect | Applied in | Presets at mastery |
|---|---|---|
| Damage | `UDAGA_MeleeAttack::ApplyHit` (server), times the weapon's base damage | +50% |
| StaminaCost | `UDAGA_MeleeAttack::ActivateAbility`; the owner predicts from its replicated skills | −25% |
| GatherYield | `ADAGatherNode::ServerInteract`; extra items on average, seeded, never fewer than rolled | +100% |
| CraftTime | `UDAInventoryComponent::ServerRequestCraft` | −40% |

Multipliers never go below 0.1.

## Checks a player makes

All numbers and switches: Project Settings > DarkAge World Dice (`FDAWorldDiceRules`). The server rolls; the player gets
the result as a line on their HUD (`UDAInteractionComponent::ServerNotify`).

- **Bandaging** (`UDAGA_Heal`): Herbalism. Met: full healing. Missed: half. Natural 20: 1.5 times. Natural 1: none. One
  roll counts for `BandageRollSeconds`, so stopping early can't buy another. `bBandageRolls` turns it off.
- **Haggling** and **tavern dice**: see Shops in 12-Livelihoods.md.
- **Dowsing** (`/dowse`, or `RequestDowse` from a key or item): Mining. One roll feels up to three `IDADowsable` things
  in range, the near ones more easily. A miss and an empty field read the same.

## Presets

Combat: Brawling, Daggers, Swords, Axes, Spears, Archery, Staves (one per weapon kind, 60 XP per hit, challenge from
the target). Gathering: Woodcutting (trees, challenge 10; black oak 50; barrow yew 100), Mining (rock 10, salt 20, iron 35, deep iron 65,
pale ore 100), Herbalism (herbs 10, moonwort 50, mandrake 100), Fishing (small fish 10, good 50, prize 100).
Crafting: Smithing (also trained by repairing gear), Leatherworking, Woodworking, Cooking, each trained by its preset recipes (100 XP per use,
challenge from craft time). Checks: Lockpicking (90 XP per try, challenge from the lock), Haggling (90); Mining also
trains by dowsing and Herbalism by bandaging (40 each). The level adds to the d20 (+1 per 10 levels, at most +12, Project
Settings > DarkAge World Dice) instead of scaling an effect.

## Saving

Player section `DASkills`, version 2, in the player's own file (`UDAPersistenceSubsystem::RegisterPlayerSection`):
a count, then per skill the ID, total experience, lock and when it was last used. Version 1 (no last use) still
loads, and its rust clock starts at that login. A build from before version 2 refuses version 2 saves. Levels are recomputed on load, so a retuned curve applies
to everyone. The reader refuses damaged data, unknown versions, bad locks, negative experience and duplicates without
touching the player; a refused section blocks that player's load like every other section. Skills whose asset was
removed are kept unchanged, so deleting an asset never wipes progress. Players above a lowered cap keep their points;
gains just stop until there is room.

## NPCs

`FDASkillSet` and `FDASkillLogic::RecordUse` need no actor, so the NPC simulation can hold and train skills as plain
data (with no tracker, every use counts). **Not wired yet**: NPC records don't carry a skill set. Adding one means a
field on the NPC record, the NPC save codec version bump, and a `RecordUse` call where NPCs craft.

## Shared files touched

`DAPlayerState.h/.cpp` (one component), `DAGA_MeleeAttack.cpp` (damage, stamina, gains), `DAInventoryComponent.cpp`
(craft time), `DALivelihoods/.../DAGatherNode.cpp` (yield, gains), `Config/DefaultGame.ini` (one asset scan line),
`CHANGELOG.md`.

## Proposals Raioix has not settled

Every number above; the 14 preset skills; how much gear should count in a player target's challenge (PvP now
rates players by combat skill, not health; it used to stop teaching past about level 50); whether
hits on a dodging (invulnerable) target should teach; the combat skill weight in the infamy power rating (see `09-Infamy-and-Bounties.md`).

## What the build must verify

1. Compile `DAEditor`, `DA` and the server target.
2. Automation tests `DA.Gameplay.Skills` (rules, presets, save codec, and the engine-only
   `DA.Gameplay.Skills.Wiring.*`). The full suite must still pass.
3. PIE, dedicated server + 2 clients:
   - Hit a wolf with a sword: the log shows `Skill_Swords 1 -> 2` within a few hits; the second client sees nothing
     of the first's skills. Swinging at air teaches nothing.
   - Set `Skill_Swords` to Lock with `RequestSetSkillLock`: hits stop teaching it.
   - Fell trees: Woodcutting rises; with a high level (lower `CurveBaseXp` on a test copy) logs come in larger stacks.
   - Craft: Smithing rises, and craft time falls as it does.
   - Run `place_rich_nodes.py` (after `place_settlements.py`), then as a new player walk up to a black oak: the prompt says it needs
     Woodcutting 25 and E is refused. Fine steel at the forge shows "Needs Smithing 45" and its button is off.
   - Nodes with a pack mesh must still give a prompt; if one doesn't, its mesh has no collision for the sweep to hit.
   - Saving on, with an online ID: gain a few levels, restart the server, levels and locks come back; no
     "could not be applied" error for `DASkills`.
