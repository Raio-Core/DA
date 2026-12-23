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
5. Guard up: the hit does a quarter of its damage and costs the defender stamina and posture. With too little of either, the guard
   breaks and the whole hit goes through.
6. No guard: full damage, plus `UnguardedPostureFraction` of the posture damage.
7. Posture already broken: damage x `PostureBrokenDamageMultiplier`.

Crits, damage types against resistances (below), season rules and damage reduction are applied after that, in `UDAExecCalc_Damage`.

## Damage types and resistances

Seven types: slashing, piercing, bludgeoning, arcane, fire, cold and rot. A blow has a primary type and may deal up to half its
damage as a minor one: a sword's point, an axe's weight. A target resists each type by a percentage (negative = a weakness), and

`damage x [(1 - minor share) x (1 - resistance to primary) + minor share x (1 - resistance to minor)]`

Everything is in Project Settings > Game > **DarkAge Combat > Damage Types** (`FDADamageTypeSettings`):

| Table | What it sets |
|---|---|
| Types | A damage scale for each type, and the minor type of weapons that break their kind's habit (a mace is an axe that bludgeons) |
| Weapons | Primary type, minor type and minor share for each weapon kind |
| Armour Resistances | What each armour class resists. `None` is bare skin |
| Armour Coverage | How much of the body each slot decides: chest 60%, head and legs 15% each, hands and feet 5% each |
| Creature Resistances | By enemy ID or faction. An ID's row replaces its faction's |

The switches above the tables turn off damage types, minor types, or types on enemy attacks. Total resistance stays between
`MinResistance` (-100) and `MaxResistance` (85), so nothing is immune.

- **Worn armour** adds up piece by piece: each piece's class over the part it covers, bare skin over the rest, plus the item's own
  `Resistances` in full. The *heaviest* piece still sets speed and dodge cost. Shields cover nothing here: the guard is their job.
- **Creatures** add their armour class over the whole body, their row in the creature table and `Resistances` on the definition.
  Anything `bRootrotTouched` uses the `Rootrot` row unless its ID has one.
- **Weapon and enemy assets** carry their own types (`Weapon`, each entry in `Attacks`). The code presets' attacks get theirs by
  name from `DAEnemyDamageTypes`; whatever the Rootrot has touched also deals a quarter of its damage as rot.
- World items may give `MinorDamageType`, `MinorDamageShare` and `Resistances` in `Items.json`.
- Weapons take their types when the item catalog loads and gear its resistances when it is put on: restart play after a change.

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

## Downed players

At zero health a player is downed for `DownedDurationSeconds` (20), then dies. Meanwhile:

- **Help up:** another player presses E beside them and stays within `ReviveMaxDistance` for `ReviveDurationSeconds` (4). The
  bleedout waits. Being hit, attacking, guarding, dodging or walking off breaks it off and the bleedout goes on from where it was.
  They get up with `ReviveHealthFraction` of their health. Anyone can help, party or not.
- **Execute:** a player's heavy melee attack kills them at once (`FDACombatHit::bCanExecute`, `bHeavyAttackExecutes`). Not on
  party members the party rules protect, nor where the season's rules set player damage to zero. It counts as that player's kill.
- Enemies don't target or hit the downed, and light attacks and arrows do them no harm.

The server decides and times all of it in `ADACharacterBase`; the interruption rules are in `FDAReviveRules`.

## What can interrupt what

| Doing | Can start |
|---|---|
| Light swing | Dodge (cancels the swing) |
| Heavy swing | Nothing |
| Guarding | Swing or dodge (both drop the guard) |
| Dodging | Nothing |
| Staggered by a parry | Nothing, or whatever the lockout switches leave free |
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
- The dodge has no cooldown (GDD: 1.0 s).

## Tests

`DA.Gameplay.Combat.Hit.*`, `DA.Gameplay.Combat.Parry.*`, `DA.Gameplay.Combat.Revive.*`, `DA.Gameplay.Combat.Execute`
