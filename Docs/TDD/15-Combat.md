# Combat: Hits, Guard and Posture

[← Stamina and Dodge](07-Stamina-and-Dodge.md) | [TDD Overview](00-Overview.md)

Every hit in the game lands through one server function, `FDACombatHits::ServerApply`
(`DAGameplay/Public/Combat/DACombatHit.h`): player swings, arrows and enemy attacks. Do not apply `UDAGE_Damage`
directly for an attack, or it will ignore guards.

## What a hit does, in order

1. Dead or downed target: nothing (`NoTarget`).
2. Dodge i-frames, or a partymate the party rules protect: nothing (`Avoided`).
3. The guard only counts if the hit comes from inside `GuardArcDegrees` (120) in front of the defender.
4. Inside the parry window: no damage, and a **melee** attacker loses `ParryAttackerPostureDamage`. An archer does not.
5. Guard up: the hit does a quarter of its damage and costs the defender stamina and posture. With too little of either, the guard
   breaks and the whole hit goes through.
6. No guard: full damage, plus `UnguardedPostureFraction` of the posture damage.
7. Posture already broken: damage x `PostureBrokenDamageMultiplier`.

Crits, damage type against armour, season rules and damage reduction are applied after that, in `UDAExecCalc_Damage`.

## Posture

At zero, `UDAAttributeSet::OnPostureBroken` fires once. The owner's handler sets `State.PostureBroken` for
`PostureBreakDurationSeconds`, then restores posture. Players and enemies both do this. An enemy's attack in progress is
cancelled (`ADAEnemyCharacter::OnStaggered` is the Blueprint hook for the art).

Enemy posture is `MaxPosture` on its definition (0 = never staggers), and `bHeavy` on an attack makes it wear guards down like a
heavy swing.

## What can interrupt what

| Doing | Can start |
|---|---|
| Light swing | Dodge (cancels the swing) |
| Heavy swing | Nothing |
| Guarding | Swing or dodge (both drop the guard) |
| Dodging | Nothing |
| Stunned, downed, dead | Nothing |

A guard pressed mid-swing or mid-dodge comes up when that ends, if still held. Raising it again within `ParryRetrySeconds` of
the last parry window blocks but does not parry. While guarding, the body turns with the camera in third person too.

## Tuning

Project Settings > Game > **DarkAge Combat**. A `DACombatTuningDataAsset` set on one ability or character replaces those
numbers for that class only. Code reads them with `FDACombatTuningSettings::Get()`.

## Known gaps

- Nothing calls `ServerRevive` or `ServerExecuteDowned` yet, so a downed player always bleeds out.
- A parry wears posture down but does not yet stagger the attacker by itself (GDD: 1.0 s stun).
- Any weapon can guard. Shields give no extra protection yet.
- The dodge has no cooldown (GDD: 1.0 s).

## Tests

`DA.Gameplay.Combat.Hit.*`
