# Stamina, Costs and Dodge

[← Networking](04-Networking.md) | [TDD Overview](00-Overview.md)

Action combat runs on stamina. Attacking and dodging spend it, it comes back on its own after a short
pause, and running dry means the next action simply does not happen. Everything that changes stamina
runs on the server; the owning client only predicts.

## Pieces

| Type | File | What it does |
|------|------|--------------|
| `UDAAttributeSet` | `Public/DAAttributeSet.h` | `Stamina`, `MaxStamina`, `StaminaRegenRate`, `StaminaRegenDelay`. Replicated to the owner only, clamped. Lowering `MaxStamina` pulls `Stamina` down with it. |
| `DAStaminaRules` | `Public/Stamina/DAStaminaRules.h` | Plain functions for the regen math and affordability. No actor or world, so the NPC simulation and tests can use them. |
| `UDAAbilitySystemComponent` | `Public/DAAbilitySystemComponent.h` | Server regen timer (`StartStaminaRegen`, every `StaminaRegenInterval` s). |
| `UDAGE_StaminaCost` + `UDAMMC_StaminaCost` | `Public/Effects/` | One shared cost effect. Its magnitude is minus the activating ability's `StaminaCost`. |
| `UDAGameplayAbility::StaminaCost` | `Public/Abilities/DAGameplayAbility.h` | Per-ability cost, a Blueprint default. 0 means free (no cost effect at all). |
| `UDAGA_Dodge` | `Public/Abilities/DAGA_Dodge.h` | Predicted roll with an i-frame window and a cooldown. |

## Regen

- Rate and delay are attributes, so gear, skills and buffs change them with ordinary gameplay effects.
  Starting values come from `UDAGE_PlayerDefaultAttributes` (15 per second, 1 second delay).
- Any drop in `Stamina` restarts the delay, whatever caused it. New stamina sinks (blocking, sprinting)
  get the delay for free.
- Regen pauses while `State.Dead` or `State.Stamina.RegenBlocked` is present. Grant `RegenBlocked`
  from a duration effect or ability for "no regen while blocking".
- The timer moves the base value by the amount gained, so temporary `Stamina` modifiers are kept.
- NPC characters with their own ASC call `StartStaminaRegen()` once they have a `UDAAttributeSet`.

## Costs

`CommitAbility` applies the cost. GAS checks the cost before activation (`CheckCost` evaluates the same
calculation), so with too little stamina the ability does not activate and nothing is spent. Because
abilities are locally predicted, the client may show the start of an action the server then refuses;
GAS rolls that back.

| Ability | StaminaCost (default) |
|---------|-----------------------|
| Light melee | 10 |
| Dodge | 25 at base, times the armour scale. Set in the combat settings, not on the ability |

To give a new ability a cost, set `StaminaCost` on its Blueprint. To use a different resource, set
`CostGameplayEffectClass` to another effect; `StaminaCost` is then ignored.

## Dodge

- Input `Input.Dodge`. Until there is an input asset, `ADAPlayerCharacter` maps a runtime action to
  Left Alt (only when no `AbilityMappingContext` asset is set). Console: `DADebugDodge`.
- **Tuning:** Project Settings > Game > DarkAge Combat, group `Combat|Dodge` (or a `DACombatTuningDataAsset` on the
  ability). `FDACombatRules::ComputeDodge` turns it and the heaviest armour worn into one `FDADodgePlan`.
- Direction: along the movement input, or straight back with no input. Computed on both machines from
  the character movement component's current acceleration.
- Movement: `UAbilityTask_ApplyRootMotionConstantForce` (`DodgeDistance` 500 cm over `DodgeDurationSeconds` 0.4 s, then
  speed clamped to `DodgeExitSpeed`). Root motion sources are predicted and server-corrected by the
  character movement component.
- I-frames: `State.Invulnerable` from `DodgeInvulnerabilityStartSeconds` (0) for `DodgeInvulnerabilitySeconds` (0.2),
  never longer than the roll. `FDACombatHits::ServerApply` answers `Avoided`. Only the server's tag matters for damage.
- Cooldown: `DodgeCooldownSeconds` (0.8) from the start of the roll, or from its end with `bDodgeCooldownStartsAfterRoll`.
  Client and server each time it from their own copy of the dodge, so lag does not stretch it; the server accepts a
  remote player's dodge up to `DodgeCooldownLagGraceSeconds` (0.1) early. The HUD shows when the next one is ready.
- Armour (`DodgeArmourScales`), by the heaviest class worn. Invulnerability and cooldown have scales too, all 1 for now.

  | | None, cloth | Leather | Mail | Plate |
  |---|---|---|---|---|
  | Distance | x1 | x0.95 | x0.85 | x0.7 |
  | Stamina | x1 | x1 | x1.2 | x1.35 |

- Facing (`DodgeFacing`): the body turns into the roll over `DodgeTurnSeconds` (0.1), so one forward-roll clip fits every
  direction. Afterwards it stays that way (`HoldRollDirection`, the default) or turns back over the same time
  (`RestoreFacing`, given up as soon as the player walks off); `NoTurn` switches it off. A body that follows the view always
  turns back to it. First person does not turn unless `bDodgeTurnsInFirstPerson` is on, because its camera sits on the head.
  The ability calls `IDADodgeTurner` on the avatar on server and owning client; `UDACharacterMovementComponent` does the turn
  in `PhysicsRotation`, and other players get the rotation by normal replication. Raising the guard ends a turn at once.
- Blocked while already dodging, while dead and (by default) in the air. Cancels a light melee swing in
  progress (dodge-cancel); light melee cannot start mid-dodge.
- Art and sound: `DodgeMontage` (an in-place clip, no root motion; `bFitDodgeMontageToRoll` stretches it to the roll) and
  `DodgeSound`, both empty by default. Other players hear it through `UDAAbilitySystemComponent::MulticastDodged`.

## Known limits

- The dodge direction comes from acceleration, which the server learns from movement packets. If an
  input change and the dodge land in the same instant, the server may pick a slightly different angle
  and correct the client. If that shows up in testing, send the direction as ability target data.
- In first person the body does not turn by default, so other players see a forward-roll clip slide sideways or back.
- The GDD's numbers were 20 stamina, 0.3 s of i-frames and a 1.0 s cooldown.
- Perfect dodge is not built yet. Block, parry and posture are in
  [Combat](15-Combat.md).

## Tests

`DA.Gameplay.Stamina.*` (no world needed): regen math, clamps, default values, the cost effect, ability
costs, and the dodge direction, plan (numbers by armour), cooldown and turn.
