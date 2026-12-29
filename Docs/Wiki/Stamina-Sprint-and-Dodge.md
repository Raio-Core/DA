# Stamina, Sprint and Dodge

Stamina is the resource that paces DarkAge's action combat and movement. Swinging, jumping, sprinting, blocking hits and dodging all spend it; it comes back by itself after a short pause, and running dry simply means the next action does not happen. Everything that changes stamina runs on the server; the owning client only predicts, and the server's numbers win. The dodge is a short predicted dash with a window of invulnerability (i-frames) that answers any attack in the game, because every hit lands through the same server path (see [Combat](Combat)).

---

## How it plays

1. You start with 100 stamina. The stamina bar on the HUD shows it as "Stamina {n} / {max}".
2. Every action that costs stamina takes it at once. If you do not have enough, the action does not start and nothing is spent: an attack or dodge you cannot afford simply does not happen, and a jump you cannot afford never leaves the ground.
3. One second after the last time your stamina went down, it starts coming back at 15 per second. Any new spend (including each moment of sprinting or each blocked hit) restarts that one-second wait.
4. While you hold your guard up, stamina does not come back at all.
5. **Sprint:** hold Left Shift while moving. You need at least 15 stamina to start. Sprinting drains 10 stamina per second and makes you 1.55x faster; the camera widens from 90 to 97 degrees. When stamina hits 0 you are out of breath: the sprint stops and you have to press Shift again.
6. **Jump:** costs 12 stamina. With less than 12, you cannot jump. Pressing jump in front of a low obstacle vaults or mantles it instead (no stamina cost; see [Skills and Progression](Skills-and-Progression) for Acrobatics).
7. **Dodge:** press Left Alt. You dash 500 cm in the direction you are moving (straight back if you are not pressing a direction) over 0.35 s, untouchable for the first 0.3 s. It costs 20 stamina, more in heavy armour (up to 27 in plate) and less in cloth or nothing (18). You cannot dodge in the air, during a heavy swing, or while already dodging. A dodge cancels a light swing in progress and drops your guard. The HUD shows "DODGE - untouchable" during the i-frames.

---

## Rules and numbers

### Stamina attributes

On `UDAAttributeSet` ([DAAttributeSet.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/DAAttributeSet.h)). Starting values come from `UDAGE_PlayerDefaultAttributes` ([DAGameplayEffects.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Effects/DAGameplayEffects.cpp)), re-applied on every spawn.

| Attribute | Player default | Rules |
|---|---|---|
| `Stamina` | 100 | Clamped to 0..`MaxStamina` |
| `MaxStamina` | 100 | Never below `DAVitalRules::MinMaxStamina` (1), so a character can always act a little. Lowering it pulls `Stamina` down with it; raising it never refills `Stamina` |
| `StaminaRegenRate` | 15 per second | Never below 0. Gear, skills and buffs change it with ordinary gameplay effects |
| `StaminaRegenDelay` | 1 s | Never below 0. Seconds after any drop in stamina before regen starts |

All four replicate to the **owner only** (`COND_OwnerOnly`); other players never see your stamina.

### Regeneration

Server only, in `UDAAbilitySystemComponent` ([DAAbilitySystemComponent.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/DAAbilitySystemComponent.cpp)):

- `StartStaminaRegen` starts a repeating timer every `StaminaRegenInterval` (0.1 s by default, at least 0.02 s). It is called on every spawn (`ADACharacterBase::PossessedBy`) and resets the pending delay, so a fresh spawn starts with no wait.
- Each tick calls `DAStaminaRules::ComputeRegen(Current, Max, Rate, Delay, SecondsSinceSpend, DeltaSeconds)`:
  - Nothing happens at full stamina, with a rate of 0 or less, or a zero time step.
  - Only the part of the tick that falls after the delay counts, so a delay that ends mid-tick gives a partial tick: `RegenSeconds = clamp(SecondsSinceSpend - Delay, 0, DeltaSeconds)`.
  - New stamina = `min(Current + Rate x RegenSeconds, Max)`. Regen never lowers stamina.
- **Any drop restarts the delay.** A listener on the stamina attribute (`OnStaminaChanged`) records the time whenever the value goes down for any reason other than the regen itself: ability costs, blocked hits, sprinting, jumping, a lower `MaxStamina`. New stamina sinks get the delay without extra code.
- **Paused** while the owner has `State.Dead` or `State.Stamina.RegenBlocked`. The guard (`UDAGA_Block`) grants `State.Stamina.RegenBlocked` for as long as it is held.
- The timer moves the attribute's **base** value by the amount gained, so any temporary `Stamina` modifiers stay intact.
- The same timer steps posture regeneration for players (see [Combat](Combat)).

From empty to full at default values: 1 s of delay plus 100 / 15 = about 7.7 s.

### Costs

| Action | Cost | Where it is paid | Notes |
|---|---|---|---|
| Light attack | The wielded weapon's `StaminaCost` x the weapon skill's StaminaCost multiplier | `CommitAbility` in `UDAGA_MeleeAttack::ActivateAbility` | Preset costs: Dagger 6, Sword 10, Axe 15, Spear 12, Bow 8, Staff 9; Greataxe 18. With no weapon the ability's own `StaminaCost` 10 is used |
| Heavy attack | Light cost x `HeavyAttackStaminaMultiplier` (1.75) x skill multiplier | Same | Heavy Arming Sword at skill 1: 17.5 |
| Raise the guard | 0 | - | `UDAGA_Block::StaminaCost` is 0 |
| Each blocked hit | `BlockStaminaCostPerHit` (12), capped at what you have | `UDAAbilitySystemComponent::SpendStamina` from `FDACombatHits::ServerApply` | With less than 12 left, the guard breaks and the whole hit goes through |
| Dodge | 20 x armour multiplier | `CommitAbility` in `UDAGA_Dodge::ActivateAbility` | None or Cloth 18, Leather 20, Mail 24, Plate 27 |
| Jump | `JumpStaminaCost` 12 | `ADAPlayerCharacter::OnJumped_Implementation` (server) | Cannot start with less than 12 |
| Sprint | `SprintStaminaPerSecond` 10 per second | `ADAPlayerCharacter::Tick` (server) | Only while actually sprinting |
| Bandage | 0 | - | `UDAGA_Heal::StaminaCost` is 0 |
| Vault or mantle | 0 | - | Triggered from the jump input before the jump itself |

**Weapon skill discount.** Each combat skill preset has a StaminaCost effect of -0.25 at its top level, growing linearly from 0 at level 1 (see [Skills and Progression](Skills-and-Progression)). At level 50 of 100 that is about -12%; at 100, -25%. The multiplier never goes below 0.1. Only weapon swings use it.

**Armour.** `FDACombatRules::GetArmourDodgeStaminaMultiplier` reads the wearer's heaviest `Armour.Class.*` tag: None 0.90, Cloth 0.90, Leather 1.00, Mail 1.20, Plate 1.35. Heavy armour also slows movement (see below).

### How ability costs work

- `UDAGameplayAbility` ([DAGameplayAbility.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGameplayAbility.h)) has a `StaminaCost` (Blueprint default, 0 = free) and uses `UDAGE_StaminaCost` as its `CostGameplayEffectClass`.
- `UDAGE_StaminaCost` is one shared instant effect with an additive `Stamina` modifier whose magnitude comes from `UDAMMC_StaminaCost`: minus the activating ability instance's `StaminaCost`. Abilities that change their cost per activation (melee from the weapon and skill, dodge from armour) set `StaminaCost` on the instance before calling `CommitAbility`.
- With `StaminaCost` 0 and the shared cost effect in use, `GetCostGameplayEffect` returns nothing, so free abilities apply no effect at all.
- GAS checks the cost before activation (`CheckCost` evaluates the same calculation). `DAStaminaRules::CanAfford(Current, Cost)` mirrors it: `Current - Cost >= 0`, so having exactly the cost is enough. With too little stamina the ability does not activate and nothing is spent.
- Abilities are locally predicted, so the client may show the start of an action the server then refuses; GAS rolls that back.
- To use a different resource for an ability, set `CostGameplayEffectClass` to another effect; `StaminaCost` is then ignored.

### Costs that are not abilities

`UDAAbilitySystemComponent::SpendStamina(Amount)` (server only) removes up to `Amount` from the base value (never below 0), and the drop restarts the regen delay like any other spend. It returns true only if the whole amount was available. Jumping, sprinting and blocked hits use it.

### Sprint

`UDACharacterMovementComponent` ([DACharacterMovementComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Public/DACharacterMovementComponent.h)) predicts sprint properly: the "wants to sprint" flag travels in the saved move's compressed flags (`FSavedMove_DA`, `FLAG_Custom_0`), so the server replays exactly what the owning client did and does not correct a sprint it agrees with. Moves with different sprint flags are never combined.

| Property | Default | Meaning |
|---|---|---|
| `SprintSpeedMultiplier` | 1.55 | Walk speed multiplier while sprinting |
| `MinStaminaToStartSprint` | 15 | Stamina needed to begin a sprint, so you can't flicker it on at 1 point |
| `MinSprintSpeed` | 50 cm/s | Below this ground speed, holding sprint costs nothing |
| `ADAPlayerCharacter::SprintStaminaPerSecond` | 10 | Drain per second, paid by the server |
| `ADAPlayerCharacter::BaseFieldOfView` | 90 | Camera field of view (degrees) |
| `ADAPlayerCharacter::SprintFieldOfView` | 97 | Field of view while sprinting |
| `ADAPlayerCharacter::FovInterpSpeed` | 8 | How fast the field of view changes |

How it decides, each move (`UpdateCharacterStateBeforeMovement`), on both machines from the stamina each can see:
1. Not holding sprint: sprint is off.
2. Holding sprint and not yet sprinting: it turns on if stamina is at least 15.
3. Sprinting and stamina reaches 0: it turns off and the "wants to sprint" flag is cleared, so the player must press Shift again.

`GetMaxSpeed` applies the 1.55x only in `MOVE_Walking` with sprint active. `IsSprintingNow` (wanted, active, on the ground and moving faster than 50 cm/s) decides the drain on the server (`ADAPlayerCharacter::Tick`, `SpendStamina(SprintStaminaPerSecond x DeltaTime)`) and the field of view on the owning client. Because each drain restarts the regen delay, stamina does not regenerate while sprinting; the net loss is 10 per second.

### Movement speed

`UDACharacterMovementComponent::GetMaxSpeed` multiplies the base speed by:

1. The heaviest armour (`FDACombatRules::GetArmourMoveSpeedMultiplier`): None and Cloth 1.00, Leather 0.96, Mail 0.88, Plate 0.82.
2. One combat state, in this order of priority: downed 0.35, posture broken 0.2, staggered by a parry 0.3, guarding 0.55 (Project Settings > DarkAge Combat).
3. Sprint 1.55, on foot only.

Player movement defaults (`ADAPlayerCharacter` constructor): `MaxWalkSpeed` 500 cm/s, `JumpZVelocity` 700, `AirControl` 0.35, `RotationRate` yaw 500, `MinAnalogWalkSpeed` 20, `BrakingDecelerationWalking` 2000, `BrakingDecelerationFalling` 1500. The movement component's own constructor sets crouching on (`MaxWalkSpeedCrouched` 240), `GroundFriction` 8, `BrakingDecelerationWalking` 2048, `AirControl` 0.35 and `RotationRate` yaw 540; the player character's values above override the shared ones. Examples: unarmoured sprint 775 cm/s, plate walk 410, plate sprint about 636, guarding in plate 225.

### Jump

`ADAPlayerCharacter::CanJumpInternal_Implementation` refuses the jump when the stamina this machine can see is below `JumpStaminaCost` (12). Each side checks its own copy (the owning client has the replicated value), so a jump you can't pay for never starts. The server pays the 12 in `OnJumped_Implementation`. `ADACharacterBase::CanCharacterJump` also refuses while dead or downed.

The jump input (`ADAPlayerCharacter::PlayerJump`) first tries `UDACharacterMovementComponent::TryVaultOrMantle`; only if no vault or mantle starts does it jump. Vaults and mantles cost no stamina.

### Dodge

`UDAGA_Dodge` ([DAGA_Dodge.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGA_Dodge.h), [DAGA_Dodge.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Abilities/DAGA_Dodge.cpp)):

| Property | Default | Meaning |
|---|---|---|
| `StaminaCost` | 20 | Base cost (read from the class default, then x armour) |
| `Distance` | 500 cm | Length of the dash |
| `Duration` | 0.35 s (min 0.05) | Length of the dash; the ability ends after this |
| `InvulnerabilityStart` | 0 s | When the i-frames start, from activation |
| `InvulnerabilityDuration` | 0.3 s | Length of the i-frame window; always ends when the dodge ends |
| `ExitSpeed` | 300 cm/s | Speed kept when the dash ends |
| `bAllowInAir` | false | Dodging while falling |
| `Montage` | empty | Optional in-place dodge montage (no root motion: the dash itself is root motion) |

**Activation rules.**
- Input `Input.Dodge`, asset tag `Ability.Dodge`, grants `State.Dodging` while active.
- Blocked by `State.Dodging` (no dodge mid-dodge), `State.Lockout.Dodge` (a parry stagger), and like every DarkAge ability by `State.Dead`, `State.Downed` and `State.PostureBroken`.
- A heavy attack blocks `Ability.Dodge` while it is active (`UDAGA_HeavyAttack`), so you can't dodge out of a heavy swing.
- Needs a character movement component and, unless `bAllowInAir`, the character must not be falling (`CanActivateAbility`).
- Cancels `Ability.Melee.Light` (dodge-cancel) and `Ability.Block` (dodging drops the guard). Light melee, guard and bandage cannot start mid-dodge (they are blocked by `State.Dodging`).

**Direction.** `UDAGA_Dodge::ResolveDodgeDirection(Acceleration, Forward)`: the flat direction of the movement input (the movement component's current acceleration) if there is any, otherwise straight back from the actor's forward vector (or -X if that is zero too). It is computed on both machines.

**Movement.** `UAbilityTask_ApplyRootMotionConstantForce` named "DADodge": strength `Distance / Duration` (about 1429 cm/s at defaults) for `Duration`, not additive, gravity on, finishing with `ClampVelocity` to `ExitSpeed`. Root motion sources are predicted on the owning client and server-corrected by the character movement component.

**I-frames.** The ability adds a loose `State.Invulnerable` tag from `InvulnerabilityStart` for `InvulnerabilityDuration` on whichever machine runs it. Only the server's copy matters for damage: `FDACombatHits::ServerApply` returns `Avoided` for an invulnerable target, `UDAExecCalc_Damage` deals no damage, and `UDAAttributeSet::HandleIncomingDamage` ignores `IncomingDamage` too. The owning client's copy is cosmetic (the HUD's dodge window). The tag is always removed when the dodge ends, is cancelled or is interrupted. Because loose tags are counted, a dodge does not cancel the admin god mode, which uses the same tag.

**After the dodge.** `OnDodgeFinished` ends the ability and, on the owning client, retries a held guard input (`RetryRefusedInput(Input.Block)`), so a guard pressed mid-dodge comes up as soon as the dodge ends.

### Input

When no `AbilityMappingContext` asset is set on `ADAPlayerCharacter`, it builds runtime actions: `IA_Dodge_Runtime` on Left Alt and `IA_Sprint_Runtime` on Left Shift (plus the combat actions; see [Combat](Combat)).

---

## How it works

| Piece | Module | File | Role |
|---|---|---|---|
| `UDAAttributeSet` | DAGameplay | `Public/DAAttributeSet.h` | Stamina attributes, clamps, owner-only replication |
| `DAStaminaRules` | DAGameplay | [DAStaminaRules.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Stamina/DAStaminaRules.h) | Plain functions `ComputeRegen` and `CanAfford`; no actor or world, so the NPC simulation and tests can use them |
| `UDAAbilitySystemComponent` | DAGameplay | `Public/DAAbilitySystemComponent.h` | Server regen timer (`StartStaminaRegen`, `StopStaminaRegen`, `TickStaminaRegen`), `SpendStamina` |
| `UDAGE_StaminaCost`, `UDAMMC_StaminaCost` | DAGameplay | `Public/Effects/` | Shared ability cost |
| `UDAGameplayAbility::StaminaCost` | DAGameplay | `Public/Abilities/DAGameplayAbility.h` | Per-ability cost |
| `UDAGA_Dodge` | DAGameplay | `Public/Abilities/DAGA_Dodge.h` | Predicted dash with i-frames |
| `UDACharacterMovementComponent` | DACharacters | `Public/DACharacterMovementComponent.h` | Predicted sprint, speed multipliers, vault and mantle |
| `ADAPlayerCharacter` | DACharacters | `Public/DAPlayerCharacter.h` | Jump and sprint stamina, sprint field of view, input |

Non-player characters that have their own ASC and a `UDAAttributeSet` can call `StartStaminaRegen()` themselves. The current enemies (`ADAEnemyCharacter`) do not use stamina at all.

---

## Server authority and replication

| What | Authority | Replication |
|---|---|---|
| Stamina value | Server | Owner only |
| Regen | Server timer only | Through the attribute |
| Ability costs | Predicted by the owning client, applied by the server on commit | GAS prediction and rollback |
| Sprint | Predicted by the owning client from the replicated stamina; the server replays the saved move's sprint flag and pays the drain | Saved move compressed flag |
| Jump cost | Each side checks its own stamina; the server pays | - |
| Dodge root motion | Predicted, server-corrected | Character movement |
| Dodge i-frames | Server's tag decides damage | Client copy is cosmetic |

No client RPC sets stamina. The only inputs are GAS ability activation, movement (with the sprint flag) and the jump.

**Known prediction limit.** The dodge direction comes from acceleration, which the server learns from movement packets. If an input change and the dodge land in the same instant, the server may pick a slightly different angle and correct the client. If that shows up in testing, the direction could be sent as ability target data.

---

## Data assets, settings and content

- No project settings page of its own. Starting stamina, regen rate and delay are in `UDAGE_PlayerDefaultAttributes` (a Blueprint subclass can retune it and be set as `ADACharacterBase::DefaultAttributesEffect`).
- `StaminaRegenInterval` on `UDAAbilitySystemComponent` (EditDefaultsOnly).
- Per-ability costs and the dodge numbers are Blueprint defaults on the ability classes.
- Jump cost, sprint drain and field of view are on `ADAPlayerCharacter`; sprint speed and thresholds on `UDACharacterMovementComponent`.
- Block cost per hit, heavy attack stamina multiplier and the guard, stagger and downed speed multipliers are in Project Settings > Game > DarkAge Combat (see [Combat](Combat)).
- Weapon stamina costs are on each weapon's `FDAWeaponStats` (see [Items, Recipes and Inventory](Items-Recipes-and-Inventory)).

---

## Saving

Nothing here is saved. Every spawn re-applies the default attributes, so a respawned or reconnected player starts with full stamina and no pending regen delay.

---

## Console and admin commands

| Command | What it does |
|---|---|
| `DADebugDodge` | Exec on `ADAPlayerCharacter` (non-Shipping): presses dodge once |
| `DADebugWalk <seconds>` | Exec (non-Shipping): walks forward with normal predicted input |
| `da.Debug.LogMovement 1` | Logs each player's location, velocity, health and stamina once a second (non-Shipping) |
| `da heal` | Admin: fills health, shield, stamina and mana |
| `da setattr Stamina <value> [player]` | Admin (Developer builds): sets an attribute's base value, also `MaxStamina`, `StaminaRegenRate`, `StaminaRegenDelay` |

---

## Tests

Filter `DA.` (with the dot). Tests are in [DAStaminaTests.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAStaminaTests.cpp) and need no world.

| Test | Covers |
|---|---|
| `DA.Gameplay.Stamina.Regen.WaitsForDelay` | No regen inside the delay, partial tick when it ends mid-tick |
| `DA.Gameplay.Stamina.Regen.Clamps` | Never above max, never lowers current |
| `DA.Gameplay.Stamina.CanAfford` | Matches GAS `CheckCost` |
| `DA.Gameplay.Stamina.Attributes.Clamp` | Attribute clamps |
| `DA.Gameplay.Stamina.DefaultAttributesEffect` | Starting values |
| `DA.Gameplay.Stamina.CostEffect` | The shared cost effect |
| `DA.Gameplay.Stamina.AbilityCosts` | Ability cost defaults |
| `DA.Gameplay.Stamina.Dodge.Direction` | `ResolveDodgeDirection` |
| `DA.Gameplay.Stamina.Dodge.Tags` | Dodge tags and cancels |
| `DA.Gameplay.Combat.ArmourMobilityDifferences` | Armour move speed and dodge cost multipliers |
| `DA.Gameplay.Vitals.GAS.LoweringMaxClampsCurrent` | Lower `MaxStamina` pulls `Stamina` down |

---

## Known gaps and open work

- **No perfect dodge.** The roll has a 0.8 s cooldown (`DodgeCooldownSeconds` in DarkAge Combat) and turns the body to face the roll, but the GDD's perfect dodge is not built.
- **No dodge animation**: `Montage` is empty.
- **Acrobatics' stamina effect does nothing yet.** The Acrobatics preset has a StaminaCost effect of -0.35, but no stamina cost asks for it: sprint, jump and dodge costs are not skill-scaled, and the activity `Movement.Dash` is never reported.
- **Sprint does not use `State.Stamina.RegenBlocked`** (the tag's comment says it would); the regen delay restarting on every drain has the same effect.
- **Vault and mantle are client-driven.** `TryVaultOrMantle` runs where the jump input is pressed and moves the character with `SetActorLocation` in `MOVE_Flying`; it is not part of the predicted saved move and records its Acrobatics use only where it has authority. Behaviour on a dedicated server needs testing. See [Skills and Progression](Skills-and-Progression).
- **Dodge direction** may be corrected when input and dodge land in the same instant (see above).

### Designed, not yet in code

From `Docs/GDD/04-Combat-Systems.md`: dodge on a double-tap of a movement key, a perfect dodge 0.1 s before impact with 0.5 s of i-frames and 0.2 s of slow motion, blocking that costs 10 stamina per second held, a 15-stamina parry, and Focus gains on parries.

---

## Related pages

- [Combat](Combat)
- [Skills and Progression](Skills-and-Progression)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
