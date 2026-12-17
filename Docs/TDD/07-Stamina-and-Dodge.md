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
| `UDAGA_Dodge` | `Public/Abilities/DAGA_Dodge.h` | Predicted dash with an i-frame window. |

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
| Dodge | 20 (GDD Combat Systems) |

To give a new ability a cost, set `StaminaCost` on its Blueprint. To use a different resource, set
`CostGameplayEffectClass` to another effect; `StaminaCost` is then ignored.

## Dodge

- Input `Input.Dodge`. Until there is an input asset, `ADAPlayerCharacter` maps a runtime action to
  Left Alt (only when no `AbilityMappingContext` asset is set). Console: `DADebugDodge`.
- Direction: along the movement input, or straight back with no input. Computed on both machines from
  the character movement component's current acceleration.
- Movement: `UAbilityTask_ApplyRootMotionConstantForce` (`Distance` 500 cm over `Duration` 0.35 s, then
  speed clamped to `ExitSpeed`). Root motion sources are predicted and server-corrected by the
  character movement component.
- I-frames: `State.Invulnerable` from `InvulnerabilityStart` for `InvulnerabilityDuration` (0 s, 0.3 s),
  never longer than the dodge. `UDAExecCalc_Damage` deals no damage to an invulnerable target, and the
  attribute set ignores `IncomingDamage` too. Only the server's tag matters for damage.
- Blocked while already dodging, while dead and (by default) in the air. Cancels a light melee swing in
  progress (dodge-cancel); light melee cannot start mid-dodge.
- Animation hook: set `Montage` to an in-place dodge montage (no root motion). It is empty by default.

## Known limits

- The dodge direction comes from acceleration, which the server learns from movement packets. If an
  input change and the dodge land in the same instant, the server may pick a slightly different angle
  and correct the client. If that shows up in testing, send the direction as ability target data.
- Perfect dodge, block, parry and sprint costs from the GDD are not built yet; they should reuse the
  cost effect, `State.Stamina.RegenBlocked` and `State.Invulnerable`.

## Tests

`DA.Gameplay.Stamina.*` (no world needed): regen math, clamps, default values, the cost effect, ability
costs and the dodge direction.
