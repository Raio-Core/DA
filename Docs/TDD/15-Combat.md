# Combat: Hits, Guard and Posture

[← Stamina and Dodge](07-Stamina-and-Dodge.md) | [TDD Overview](00-Overview.md)

Every hit in the game lands through one server function, `FDACombatHits::ServerApply`
(`DAGameplay/Public/Combat/DACombatHit.h`): player swings, arrows and enemy attacks. Do not apply `UDAGE_Damage`
directly for an attack, or it will ignore guards.

## What a hit does, in order

1. Dead target: nothing (`NoTarget`). Downed target: nothing, unless the hit is an execution (below).
2. Dodge i-frames, or a partymate the party rules protect: nothing (`Avoided`).
3. The guard only counts if the hit comes from inside `GuardArcDegrees` (120) in front of the defender.
4. Inside the parry window: no damage, and a **melee** attacker loses `ParryAttackerPostureDamage`, staggers and is open to a
   riposte (below). An archer is not.
5. Guard up: the hit does a quarter of its damage (a tenth behind a shield) and costs the defender stamina, posture and shield
   durability. If any of the three runs out the whole hit goes through: posture gives the long posture stun, stamina or the shield
   the brief guard break (below).
6. No guard: full damage, plus `UnguardedPostureFraction` of the posture damage.
7. Posture already broken: damage x `PostureBrokenDamageMultiplier`.

Crits, damage types against resistances (below), season rules and damage reduction are applied after that, in `UDAExecCalc_Damage`.

## Damage types and resistances

Seven types: slashing, piercing, bludgeoning, arcane, fire, cold and rot. A blow has a primary type and may deal up to half its
damage as a minor one: a sword's point, an axe's weight. A target resists each type by a percentage (negative = a weakness), and

`damage x [(1 - minor share) x (1 - resistance to primary) + minor share x (1 - resistance to minor)]`

The numbers are in four data tables in `/Game/DarkAge/Combat`, one column per damage type, with a notes column:

| Table | Rows | What it sets |
|---|---|---|
| `DT_DamageTypes` | Slash, Pierce, Blunt, Arcane, Fire, Cold, Rot | A damage scale, and the minor type of weapons that break their kind's habit (a mace is an axe that bludgeons) |
| `DT_ArmourResistances` | Bare, Cloth, Leather, Mail, Plate | What each armour class resists. `Bare` is skin; animal hides count as Leather, a bear's as Mail |
| `DT_BodyResistances` | Flesh, Hide, Bone, Wood | What the body itself resists, under any armour (`BodySurface`, the same setting that picks hit effects) |
| `DT_CreatureResistances` | Enemy IDs and factions | What one enemy or faction resists on top. An ID's row replaces its faction's |

`scripts/editor/build_damage_tables.py` makes them from `Data/Combat/*.csv` and never touches a table that exists. Until then the
same numbers in `FDADamageTypeSettings`' constructor are used. After that the tables are what counts: change a starting number in
the CSV and the constructor together (a test compares them). A missing row in the first three tables keeps its starting numbers;
the creature table is used exactly as it is.

Project Settings > Game > **DarkAge Combat > Damage Types** names the tables and holds the rest: the types of each weapon kind, how
much of the body each slot covers (chest 60%, head and legs 15% each, hands and feet 5% each), the lowest and highest total
resistance (-100 and 85, so nothing is immune), and switches for damage types, minor types, types on enemy attacks and body
resistances.

- **Worn armour** adds up piece by piece: each piece's class over the part it covers, bare skin over the rest, plus the item's own
  `Resistances` in full, plus the wearer's body (Flesh). The *heaviest* piece still sets speed and dodge cost. Shields cover nothing
  here: the guard is their job.
- **Creatures** add their armour class over the whole body, what that body is made of, their row in the creature table and
  `Resistances` on the definition. Anything `bRootrotTouched` uses the `Rootrot` row unless its ID has one.
- **Weapon and enemy assets** carry their own types (`Weapon`, each entry in `Attacks`). The code presets' attacks get theirs by
  name from `DAEnemyDamageTypes`; whatever the Rootrot has touched also deals a quarter of its damage as rot.
- World items may give `MinorDamageType`, `MinorDamageShare` and `Resistances` in `Items.json`.
- An edited table counts from the next blow for damage scales. Weapons take their types when the item catalog loads, gear its
  resistances when it is put on and enemies theirs when they spawn: restart play to see those.

In code: `FDADamageRules` has the maths, the server keeps the result on the target (`SetDamageResistances`), and
`UDAExecCalc_Damage` applies it. Tests: `DA.Gameplay.Combat.DamageTypes.*`, `DA.Encounters.DamageTypes.*`.

Not done yet:

- No player weapon deals fire, cold or rot yet, and types have no after-effects (burning, chill, sickness).
- The character screen and item tooltips don't show damage types or resistances.
- Worn-out armour resists as much as new armour.

## Posture

At zero, `UDAAttributeSet::OnPostureBroken` fires once. The owner's handler sets `State.PostureBroken` for
`PostureBreakDurationSeconds`, then restores posture. Players and enemies both do this. An enemy's attack in progress is
cancelled (`ADAEnemyCharacter::OnStaggered` is the Blueprint hook for the art).

Enemy posture is `MaxPosture` on its definition (0 = never staggers), and `bHeavy` on an attack makes it wear guards down like a
heavy swing.

## Parry stagger and riposte

A parried melee attacker reels for `ParryStaggerSeconds` (1.0). The server sets `State.Staggered` plus one `State.Lockout.*` tag
for each thing the settings lock (attack, guard, dodge, healing: all on by default), and cuts short whatever those lock. The
abilities list the lockout tags as blocking, so the owning client refuses them too once the tags arrive. All of it lives in
`UDAAbilitySystemComponent::ServerStaggerFromParry`.

- Only within `ParryStaggerMaxDistance` (4 m). Enemy arrows, stones and long charges go through the same path as their melee, so
  beyond that a parry costs the attacker posture and nothing else.
- If the parry also breaks the attacker's posture, the longer posture stun replaces the stagger.
- For `RiposteWindowSeconds` (1.0) the parrier's next melee hit on them does `RiposteDamageMultiplier` (1.5) damage. It does not
  stack with the broken posture bonus: the higher one counts. `bRiposteOnlyByParrier` and `bRiposteEndsOnHit` loosen that.
- Players move at `ParryStaggerMoveSpeedMultiplier`; the HUD says they were parried. Enemies stand still.
- **Enemies:** `ParryStaggerScale` on the definition multiplies both times (0 = shrugs parries off). `MaxPosture` 0 means it never
  staggers from a parry either.
- **Art and sound:** `ParryStaggerMontage` and `ParryStaggerSound` in the combat settings for players, and on the enemy definition
  for enemies (whose sound falls back to the settings'). All empty for now. `OnParryStaggerChanged` is the Blueprint hook on both.

## Guarding, shields and guard break

- **Holding** the guard drains `GuardStaminaDrainPerSecond` (5), on top of `BlockStaminaCostPerHit` (12) for each hit. Raising it
  takes `MinStaminaToGuard` (10). `UDAAbilitySystemComponent::StepGuardDrain`, on the server's stamina timer.
- **A shield** is an off-hand item tagged `Item.Gear.Shield`. It absorbs `ShieldDamageMitigation` (0.9) instead of
  `BlockDamageMitigation` (0.75), which any weapon or bare hands still get.
- **Durability** belongs to the item, worn or in a bag (see [Wear](06-Items-and-Inventory.md#wear-and-repair)): `MaxDurability`,
  100 wood and 180 iron, 0 = never breaks. Each blocked hit takes `ShieldWearPerHit` for the attacker's weapon class (unarmed 1, dagger 2, sword 4, axe 8, spear 4,
  bow 2, staff 5, enemies and animals 4), times `HeavyShieldWearMultiplier` (2). A parry costs the shield nothing. At 0 it
  protects no better than no shield until repaired.
- **On the HUD:** a bar under posture with the shield's name and points left, in a warning colour when low. When it shows, the
  numbers and the colours are under **HUD** in the combat settings (`FDACombatHudSettings`).
- **Guard break:** when stamina or the shield reaches 0 (by a hit, or by holding on too long unless `bHoldingToExhaustionBreaksGuard`
  is off), the guard drops and the defender reels for `GuardBreakStaggerSeconds` (1.2) with `State.GuardBroken` and the same
  `State.Lockout.*` tags as a parry stagger, each with its own switch. A held button does not raise the guard again: press afresh.
- **Art and sound:** `GuardBreakMontage`, `GuardBreakSound`, both empty for now, and the Blueprint hook `OnGuardBrokenChanged`.

## Downed players

At zero health a player is downed for `DownedDurationSeconds` (20), then dies. Meanwhile:

- **Help up:** another player presses E beside them and stays within `ReviveMaxDistance` for `ReviveDurationSeconds` (4). The
  bleedout waits. Being hit, attacking, guarding, dodging or walking off breaks it off and the bleedout goes on from where it was.
  They get up with `ReviveHealthFraction` of their health. Anyone can help, party or not.
- **Execute:** a player's heavy melee attack kills them at once (`FDACombatHit::bCanExecute`, `bHeavyAttackExecutes`). Not on
  party members the party rules protect, nor where the season's rules set player damage to zero. It counts as that player's kill.
- Enemies don't target or hit the downed, and light attacks and arrows do them no harm.

The server decides and times all of it in `ADACharacterBase`; the interruption rules are in `FDAReviveRules`.

## Hit feedback

`FDACombatHits::ServerApply` reports every hit to `FDACombatFeedback` (`Combat/DACombatFeedback.h`), so nothing that lands a hit has
to think about effects. The server sends one small unreliable message to each player within `MaxViewDistance`, or in the fight, through
`UDACombatFeedbackComponent` on their player state. `UDACombatFeedbackSubsystem` on their machine plays it. None of it changes a fight.

| Hit | Plays |
|---|---|
| Clean hit | Blood (people, animals), bone chips or splinters, by `BodySurface` on the enemy definition; sparks too if metal meets mail or plate |
| Blocked, parried | Sparks for metal weapons, dust for the rest. Enemies count as metal unless they are animals or roots |
| Guard broken | Both of the above |
| Arrow, heavy miss, enemy slam | Dust on the ground |

- **Camera shake:** light, medium and heavy tiers, chosen per weapon for light and heavy attacks. The one struck feels it in full, the
  attacker half, bystanders a little. Each tier is a `UCameraShakeBase` class (`UDALightHitCameraShake`, `UDAMediumHitCameraShake`,
  `UDAHeavyHitCameraShake`) that reads its length, size, speed and `StrengthOverTime` curve from the feedback asset. A `CustomShake`
  asset can replace a tier.
- **Hit stop:** 60 to 120 ms by the weight of the blow, 180 ms for a critical, melee only. Weight is half the weapon's own
  (`LightWeight`, `HeavyWeight`) and half the damage as a share of the target's full health (`DamageShareOfWeight`). It slows both fighters' animation on the viewer's machine and nothing else, so
  movement prediction and the server's timing are untouched.
- **Sound:** blows are heard through DarkAge Audio (see 15-Audio.md). The clang and thud on these effects are off, so that nothing is
  heard twice: `bImpactSounds` under Feedback > Sound turns them on.
- **Damage numbers:** `UDAUIDamageNumbers` in DAUI. The number is what got through armour and everything else. By default the server
  sends it only to the attacker and the one struck. Colour, size and motion come from the damage type's row in the
  `DT_DamageNumbers` table. A critical's number grows with its damage multiplier (x1.5 damage, 1.5 times the size).
- **Settings:** the data asset `/Game/DarkAge/Combat/DA_CombatFeedback`, named in Project Settings > Game > DarkAge Combat > **Feedback**.
  `scripts/editor/build_combat_feedback.py` creates it and the table; until then the values in Project Settings are used. Players have their own switches for damage numbers and shake in
  Settings > Interface.
- **Assets:** the defaults name packs that are not in git (A_Surface_Footstep, Realistic_Starter_VFX_Pack_Vol2, EasyBuildingSystem). A
  missing pack leaves its slot quiet. Slots take Niagara or Cascade; the only blood owned is Cascade, which since 5.9 needs the Cascade
  plugin (`CascadeRuntime`), now on in `DA.uproject`.

## Death replay

When a player dies, they are shown the last ten seconds before they went down: who struck, from where, and how each blow's damage was worked
out. The design is "The Lesson Replay" in TDD 24.

1. **Record.** `UDACombatRecorderSubsystem` (server) keeps `BufferSeconds` (10) of places, facing and pose for every player and everyone
   fighting one, every `SampleSeconds` (0.1), and every blow aimed at a player. `FDACombatHits::ServerApply` reports the blows, so new
   attacks are recorded for free; set `AttackerName` and `AttackName` on the hit if the attacker isn't a player.
2. **Cut.** The record ends when they go down, not when they bleed out. Being helped up drops it.
3. **Send.** On death it goes to the dead player only, once and reliably, through `UDADeathReplayComponent` on their player state.
4. **Play.** `UDAUIDeathReplay` draws the fight from above in slow motion, north up, with an arrow per blow, the sums below it and one
   sentence of advice when a rule fits. It waits until they are on their feet and never takes the mouse or keyboard. Backspace or Esc
   skips, R plays it again, and being hit closes it.

The sum is `FDADamageBreakdown`, filled in by `UDAExecCalc_Damage` and carried on the effect context on the server. A new multiplier there needs
a field here, or the steps no longer multiply out to the damage (`DA.Gameplay.Combat.DeathReplay.RealHitAddsUp` checks).

**It must not spy on other players.** An attacker the victim's machine had not been sent stays unnamed, and only the blow's direction is told.
A player's strength, critical bonus and attack roll are left out unless `bTellPlayerAttackersNumbers` is on.

- **Server settings:** Project Settings > DarkAge Combat > **Death Replay**: on or off, length, detail, how much is sent, and for each zone tier
  whether deaths to enemies and to players are replayed.
- **Playback settings:** Project Settings > DarkAge UI > **Death Replay**: speed, sums, advice, keys, when it starts and closes.
- **Players:** Settings > Interface > Replay of your death: off, killed by enemies (default), always.
- **Deathwards (PR 191)** call `NoteDeathward` before the death is reported, and the replay says whether the ward held. Nothing calls it yet.
- **Anti-cheat (PR 190)** should take positions from `UDACombatRecorderSubsystem::GetHistory` instead of keeping its own. Rewinding needs
  finer samples over the last 200 ms than the replay does.

## What can interrupt what

| Doing | Can start |
|---|---|
| Light swing | Dodge (cancels the swing) |
| Heavy swing | Nothing |
| Guarding | Swing or dodge (both drop the guard) |
| Dodging | Nothing |
| Staggered by a parry or a broken guard | Nothing, or whatever the lockout switches leave free |
| Stunned, downed, dead | Nothing |

A guard pressed mid-swing, mid-dodge or while staggered comes up when that ends, if still held. Raising it again within `ParryRetrySeconds` of
the last parry window blocks but does not parry. While guarding, the body turns with the camera in third person too.

## Tuning

Project Settings > Game > **DarkAge Combat**. A `DACombatTuningDataAsset` set on one ability or character replaces those
numbers for that class only. Code reads them with `FDACombatTuningSettings::Get()`.

## Known gaps

- A downed player's own HUD says only that they are downed. `ADACharacterBase::GetDownedState` has the seconds and revive progress.
- No revive or execution animations yet.
- No stagger montage or sound is assigned yet, and animals have no stagger clip in `CreatureLooks.json`: their swing just stops.
- A riposte has no animation, sound or number of its own.
- Any weapon can guard. Shields give no extra protection yet.
- Only blocked hits wear anything: weapons and armour have durability but nothing takes it yet.
- Worn equipment is not in player saves at all, so what a player has on (and its wear) does not come back after a restart. Items in the bags do, wear included.
- NPC smiths do not repair for coin; players mend their own gear at a forge.
- Nothing on screen shows a shield's durability, and nothing in the UI calls RequestRepairSlot.
- Gear durability lives on the worn slot, not on the item: taking a shield off and putting it back on, or logging out, restores it.
- The default hit effects were picked by name and never seen in the editor. The clang is a pickaxe on stone, as no pack has a sword clash; blood, bone and dust have no sound.
- Swings that hit a wall leave no mark, and dust does not depend on what the ground is made of.
- Enemies don't guard, so only players' guards break.
- No guard break montage or sound is assigned yet.
- The death replay shows only blows that came through `ServerApply`: no falls or burns, no dodge refused for lack of stamina, and not the
  finishing blow on someone already down. It isn't kept in a Record to watch later, and its cost on the server is unmeasured.
- The dodge has no cooldown (GDD: 1.0 s).

## Tests

`DA.Gameplay.Combat.Hit.*`, `DA.Gameplay.Combat.Parry.*`, `DA.Gameplay.Combat.Block.*`, `DA.Gameplay.Combat.Revive.*`, `DA.Gameplay.Combat.Execute`, `DA.Gameplay.Combat.Feedback.*`, `DA.Gameplay.Combat.DeathReplay.*`, `DA.UI.DeathReplay.*`
