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

Crits, damage type against armour, season rules and damage reduction are applied after that, in `UDAExecCalc_Damage`.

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
- Enemies don't guard, so only players' guards break.
- No guard break montage or sound is assigned yet.
- The dodge has no cooldown (GDD: 1.0 s).
>>>>>>> feature/makers-marks

## Tests

`DA.Gameplay.Combat.Hit.*`, `DA.Gameplay.Combat.Parry.*`, `DA.Gameplay.Combat.Block.*`, `DA.Gameplay.Combat.Revive.*`, `DA.Gameplay.Combat.Execute`
