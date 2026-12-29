# Combat

DarkAge combat is server-authoritative action combat built on Unreal's Gameplay Ability System (GAS). Every blow in the game, whether a player's sword swing, an arrow, or an enemy's telegraphed slam, lands through one server function, `FDACombatHits::ServerApply`, so dodging, blocking, parrying and posture behave the same against everything. There are no classes: the weapon you wield decides reach, speed, stamina cost and damage type, and your use-based weapon skill scales how hard and how cheaply you swing (see [Skills and Progression](Skills-and-Progression)). The owning client only predicts; the server decides every hit.

This page describes what is on `master`. Stamina, sprint and the dodge roll have their own page: [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge). The optional d20 attack roll inside the damage calculation is described here and in [Dice and Checks](Dice-and-Checks).


> **Since 2026-12-24:** blocking drains stamina and wears shields, the dodge is a timed roll with a cooldown, hits have feedback (hit stop, shake, numbers), damage has types and resistances, and a death replay shows the last fight. See the [Changelog](Project-Changelog); some sections below still describe the earlier state.

---

## How it plays

### Controls

The player character binds these inputs at runtime when no `AbilityMappingContext` asset is set on `ADAPlayerCharacter` (see `ADAPlayerCharacter::SetupPlayerInputComponent`). The HUD shows the same legend: "LMB Light | MMB Heavy | RMB Block/Parry | Alt Dodge | X Bandage | Tab Lock-On".

| Action | Default key | Input tag | Ability |
|---|---|---|---|
| Light attack | Left mouse button (uses `IA_ComboAttack` from the Combat template pack if no `MeleeAction` is set) | `Input.Melee.Light` | `UDAGA_MeleeAttack` |
| Heavy attack | Middle mouse button | `Input.Melee.Heavy` | `UDAGA_HeavyAttack` |
| Block and timed parry (hold) | Right mouse button | `Input.Block` | `UDAGA_Block` |
| Dodge | Left Alt | `Input.Dodge` | `UDAGA_Dodge` |
| Bandage | X | `Input.Heal` | `UDAGA_Heal` |
| Lock-on toggle | Tab | (no ability; `UDALockOnComponent::ToggleLockOn`) | - |
| Sprint (hold) | Left Shift | (movement component flag) | - |
| Help a downed player up | E (the interaction key) | (interaction, `ADACharacterBase::ServerInteract`) | - |

All five combat abilities are granted on the server the first time a pawn is possessed (`ADACharacterBase::StartupAbilities`, granted once per player state by `UDAAbilitySystemComponent::GrantAbilities`).

### A fight, step by step

1. **Swing.** Press light attack. The ability reads your wielded main-hand weapon, pays its stamina cost (cheaper with skill), plays the swing montage and, after the weapon's `HitDelay`, the server sweeps a sphere in front of you. Everyone the sweep finds takes a hit through `FDACombatHits::ServerApply`. The swing lasts the weapon's `SwingDuration`; you cannot start another attack until it ends.
2. **Heavy swing.** Press heavy attack for 1.65x damage at 1.75x stamina and 1.35x the timing. A heavy swing cannot be dodged out of, wears a guard down faster (35 posture instead of 15), and finishes off a downed player.
3. **Guard.** Hold block. For the first 0.22 s you are parrying; after that you are blocking. The guard only covers a 120 degree arc in front of you. Blocked hits do a quarter of their damage and cost you 12 stamina and some posture each. Raising the guard again within 0.8 s of the last parry window only blocks.
4. **Parry.** A melee hit that lands inside your parry window does no damage. The attacker loses 45 posture, reels for 1 s (cannot attack, guard, dodge or bandage), and your next melee hit on them within 1 s does 1.5x damage (a riposte).
5. **Posture.** Everyone has posture (players 100 by default). Blocked hits drain it; clean hits drain half as much; being parried drains 45. At zero the posture breaks: you are stunned for 2.5 s, everything you were doing is cancelled, you move at 20% speed, and every hit on you does 1.5x damage (the critical window). Posture refills to full when the stun ends, and regenerates at 12 per second after 2 s without posture damage.
6. **Dodge.** Press dodge for a 500 cm dash with 0.3 s of invulnerability. Hits that land during the i-frames do nothing. A dodge cancels a light swing in progress and drops your guard.
7. **Downed.** At zero health a player is downed for 20 s instead of dying. Another player can hold E beside them for 4 s to help them up at 35% health. Any player's heavy melee swing on a downed player kills them at once (an execution). If nobody comes, they bleed out and die.
8. **Death and respawn.** On death the zone tier decides what drops (see [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)), the body ragdolls, and after 5 s the player respawns at the nearest active respawn shrine (or the game mode's normal player start if none is placed).
9. **Bandage.** Out of a fight, press X to heal 45 health over 4.5 s. The amount is rolled on Herbalism (see [Dice and Checks](Dice-and-Checks)). Taking damage, attacking, blocking or dodging stops it.

### What can interrupt what

These rules come from each ability's `ActivationBlockedTags`, `CancelAbilitiesWithTag` and `BlockAbilitiesWithTag` (see the ability constructors).

| You are doing | You can start | Notes |
|---|---|---|
| Light swing (`State.Attacking`) | Dodge (cancels the swing) | `UDAGA_Dodge` cancels `Ability.Melee.Light`. Another attack, the guard and the bandage are blocked by `State.Attacking`. |
| Heavy swing (`State.Attacking`) | Nothing | `UDAGA_HeavyAttack` blocks `Ability.Dodge` while active. |
| Guarding (`State.Blocking`) | Light or heavy swing, dodge | Both cancel `Ability.Block` (swinging and dodging drop the guard). The bandage is blocked. |
| Dodging (`State.Dodging`) | Nothing | Attacks, guard and bandage are all blocked by `State.Dodging`. |
| Bandaging (`State.Healing`) | Anything that is not blocked; starting an attack, guard or dodge ends the bandage on its next tick | The bandage checks the tags every tick. |
| Reeling from a parry (`State.Staggered`) | Whatever the four lockout switches leave free | By default everything is locked. |
| Posture broken, downed or dead | Nothing | `State.PostureBroken`, `State.Downed` and `State.Dead` block every DarkAge ability (`UDAGameplayAbility` constructor). |

**Input retry.** A guard pressed while it cannot start (mid-swing, mid-dodge, mid-stagger) and still held comes up as soon as that ends. `UDAAbilitySystemComponent` remembers refused inputs (`RefusedInputs`) and `RetryRefusedInput(Input.Block)` is called on the owning client when a swing ends (`UDAGA_MeleeAttack::OnSwingFinished`), when a dodge ends (`UDAGA_Dodge::OnDodgeFinished`) and the tick after a parry stagger ends (`ADACharacterBase::OnStaggerTagChanged`).

**Facing while guarding.** The guard covers an arc in front of the body, so while `State.Blocking` is present the body turns with the camera even in third person (`ADAPlayerCharacter::ApplyFacing`, driven from `Tick`). In first person the body always faces the camera.

---

## Rules and numbers

All numbers below are code defaults. `Config/DefaultGame.ini` on master has no `[/Script/DAGameplay.DACombatSettings]` section, so the defaults are what ships until someone saves the settings page.

### The hit, in order

`FDACombatHits::ServerApply` ([DACombatHit.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Combat/DACombatHit.cpp)) runs these steps on the server for every blow:

```mermaid
flowchart TD
    A[Blow arrives: FDACombatHit] --> B{Target authoritative,<br/>has avatar, not State.Dead?}
    B -- no --> NT[NoTarget]
    B -- yes --> C{State.Downed?}
    C -- "yes, bCanExecute false" --> NT
    C -- no --> D{State.Invulnerable?}
    C -- "yes, bCanExecute true" --> D
    D -- yes --> AV[Avoided]
    D -- no --> E{Party rules block<br/>damage between them?}
    E -- yes --> AV
    E -- no --> F{Downed?}
    F -- yes --> G{bHeavyAttackExecutes and<br/>season PvP multiplier > 0?}
    G -- no --> NT
    G -- yes --> EX[Executed: OnExecuted fires,<br/>victim dies]
    F -- no --> H[Guard faces hit? IsInGuardArc 120 deg<br/>Riposte open for this attacker?]
    H --> I[FDACombatRules::ResolveDefense]
    I --> J{Parried?}
    J -- yes --> P[Melee attacker: lose 45 posture,<br/>stagger if within 4 m]
    P --> PO[Parried]
    J -- no --> K[Defender pays block stamina,<br/>posture damage or posture break]
    K --> L[Apply UDAGE_Damage with SetByCaller Data.Damage<br/>= damage after guard / critical window / riposte,<br/>plus Damage.Type tag]
    L --> M[UDAExecCalc_Damage: d20 roll if on, crit,<br/>armour, season PvP, damage reduction]
    M --> N[Shield absorbs, rest to Health]
    L --> O[Outcome: PostureBroken, Blocked or Hit]
```

`FDACombatRules::ResolveDefense` ([DACombatTuning.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Combat/DACombatTuning.cpp)) is a pure function. Its exact order:

1. Damage of 0 or less, or an invulnerable defender: nothing happens.
2. **Defender already posture-broken:** damage x the higher of `PostureBrokenDamageMultiplier` (1.5) and the riposte multiplier (1.5 if this is a riposte, else 1). The guard is down, and posture cannot break twice. Nothing else happens.
3. **Defender parrying** (inside the parry window and facing the hit): no damage, `AttackerPostureDamage` = `ParryAttackerPostureDamage` (45).
4. **Defender blocking** (facing the hit): posture damage = `PostureDamageFromHeavy` (35) or `PostureDamageFromLight` (15); stamina cost = `BlockStaminaCostPerHit` (12), capped at what the defender has. If posture would reach 0 or below, or the defender has less than 12 stamina, the guard breaks: posture breaks and the **full** unmitigated damage goes through. Otherwise damage x (1 - `BlockDamageMitigation`) = 25%.
5. **No guard:** damage x riposte multiplier. If the defender has any posture, posture damage = the light or heavy amount x `UnguardedPostureFraction` (0.5), so 7.5 or 17.5; if that reaches their current posture it breaks. A defender with 0 posture (an enemy defined with `MaxPosture` 0) never breaks.

Note that the riposte multiplier does not apply to a hit that is blocked (step 4 does not use it).

### Outcomes

`EDACombatHitOutcome` ([DACombatHit.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DACombatHit.h)):

| Outcome | Meaning | Counts as landed (`FDACombatHits::Landed`) |
|---|---|---|
| `NoTarget` | Dead, or downed and not being executed | No |
| `Avoided` | Dodge i-frames, or a partymate the party rules protect | No |
| `Parried` | Turned aside, no damage | No |
| `Blocked` | Caught on the guard: reduced damage, defender paid stamina and posture | Yes |
| `PostureBroken` | This hit broke the defender's posture, through a guard or without one | Yes |
| `Hit` | Landed clean | Yes |
| `Executed` | Finished off a downed target | No (the helpless teach no skill) |

Only landed hits train the wielder's weapon skill (`FDACombatHits::ServerTrainWeaponSkill`). Swinging at air, being parried or dodged, and executions teach nothing.

### Damage calculation (`UDAExecCalc_Damage`)

After the guard step, `ServerApply` builds a `UDAGE_Damage` spec (instant, one execution: `UDAExecCalc_Damage`), sets `Data.Damage` by caller to the post-guard number and adds the weapon's `Damage.Type.*` tag. The execution ([DAExecCalc_Damage.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Effects/DAExecCalc_Damage.cpp)) then does:

1. Target has `State.Invulnerable` (dodge i-frames or admin god mode): no damage at all.
2. Source and target in the same party and the party rules don't allow friendly fire where the target stands (`UDAPartySubsystem::IsDamageBlocked`): no damage. `ServerApply` already checked this before spending anyone's stamina or posture; the effect checks again.
3. `Damage` = `Data.Damage`, never negative.
4. **Crit chance:** `bCritical` = random 0..100 < source `CritChance` (clamped 0..100).
5. **Optional d20 attack roll** (only when `UDADiceSubsystem::IsDnDRollsEnabled()` on the server's game instance, on by default):
   - Attack modifier = round(source `CritChance` / 5). Defence DC = 10 + round(target `DamageReduction` / 10).
   - Natural 20: forced crit, damage x 1.25.
   - Natural 1: no crit, damage x 0.25.
   - Any other miss: no crit, damage x 0.55.
   - A hit keeps the crit result from step 4.
6. Crit: damage x (1 + source `CritDamage` / 100). The crit flag is stored on the effect context (`FDAGameplayEffectContext::SetIsCriticalHit`).
7. **Weapon against armour:** if the spec carries a `Damage.Type.*` tag, damage x `FDAWeaponRules::ArmourMultiplier(type, target's heaviest Armour.Class.* tag)`. No type tag means no change.
8. **Seasonal PvP rule:** damage x `UDASeasonSubsystem::GetPvPDamageMultiplier(source, target)`; 1 for anything that is not player-on-player.
9. **Damage reduction:** damage x (1 - target `DamageReduction` / 100). Always applied (the older project only applied it with a shield up).
10. Output goes to the `IncomingDamage` meta attribute. `UDAAttributeSet::HandleIncomingDamage` takes it from `Shield` first and puts the overflow on `Health`, logs it, broadcasts `UDAAttributeSet::OnAnyDamageTakenNative` (used by infamy and enemy contribution), and fires `OnOutOfHealth` once when health reaches 0.

**Worked example (code defaults).** A player at skill level 1 swings a preset Arming Sword (`BaseDamage` 20, Slash) at an unguarded player in plate, no damage reduction, PvP multiplier 1:
- Light: 20 → armour 0.5 → 10. Heavy: 20 x 1.65 = 33 → 16.5.
- With dice on and the attacker's default `CritChance` 10 (+2 to the roll, DC 10): raw 1 (5%) = x0.25; raw 2 to 7 (30%) = x0.55; raw 8 to 19 (60%) = x1, with a 10% chance of x1.5; raw 20 (5%) = x1.25 x 1.5. The average multiplier is about 0.90, against 1.05 with dice off (10% crit at x1.5).

### Armour matrix

`FDAWeaponRules::ArmourMultiplier` ([DAWeaponTypes.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Items/DAWeaponTypes.cpp)). Nothing is immune; every value is above 0.

| Damage type | None | Cloth | Leather | Mail | Plate |
|---|---|---|---|---|---|
| Slash (daggers, swords, axes) | 1.15 | 1.10 | 1.00 | 0.70 | 0.50 |
| Pierce (spears, arrows) | 1.00 | 1.05 | 1.10 | 1.00 | 0.70 |
| Blunt (staves, clubs, unarmed) | 0.90 | 0.95 | 1.00 | 1.10 | 1.20 |
| Arcane | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |

A player's armour class is their heaviest worn piece: `UDAEquipmentComponent` sets exactly one `Armour.Class.*` loose tag (replicated tag-only) from `FDAWeaponRules::HeaviestArmour`. An enemy's comes from `UDAEnemyDefinition::ArmourClass` (hide counts as Leather, a bear's coat as Mail).

### Weapon presets

`FDAWeaponRules::MakePreset` gives each weapon kind its starting numbers; the numbers live on the item (`UDAItemDefinition::Weapon`, an `FDAWeaponStats`). Damage per second stays within about 25% across melee kinds by design.

| Kind | Damage type | BaseDamage | Reach (cm) | Radius (cm) | HitDelay (s) | SwingDuration (s) | StaminaCost | Ranged |
|---|---|---|---|---|---|---|---|---|
| Unarmed | Blunt | 8 | 120 | 50 | 0.3 | 0.6 | 6 | No |
| Dagger | Slash | 12 | 110 | 45 | 0.2 | 0.45 | 6 | No |
| Sword | Slash | 20 | 150 | 60 | 0.35 | 0.8 | 10 | No |
| Axe | Slash | 30 | 140 | 65 | 0.5 | 1.1 | 15 | No |
| Spear | Pierce | 22 | 240 | 35 | 0.4 | 0.9 | 12 | No |
| Bow | Pierce | 24 | 4000 | 12 | 0.6 | 1.2 | 8 | Yes, ammo `Item_Arrow`, hitscan (`ProjectileSpeed` 0) |
| Staff | Blunt | 18 | 190 | 55 | 0.4 | 0.85 | 9 | No |

Item presets that change these numbers (`DAItemPresets.cpp`):

| Item | Kind | Changes from the preset |
|---|---|---|
| `Item_Pickaxe` | Axe | Pierce, `BaseDamage` 20 |
| `Item_Greataxe` | Axe | `BaseDamage` 44, `Reach` 175, `SwingDuration` 1.1, `StaminaCost` 18 |
| `Item_SteelSword` | Sword | `BaseDamage` 34 |
| `Item_WarBow` | Bow | `BaseDamage` 36, `Reach` 4500, `ProjectileSpeed` 4200 (a real arrow), ammo `Item_Arrow` |

Other weapon items use their kind's preset unchanged: `Item_Dagger`, `Item_Sword`, `Item_Axe`, `Item_Spear`, `Item_Bow`, `Item_Staff`, `Item_GraftingKnife` (Dagger), `Item_RootHook` (Spear). `FDAWeaponRules::Validate` rejects a weapon with negative damage, reach under 50 cm, radius 0, `SwingDuration` below `HitDelay`, negative stamina cost, or ammo on a melee weapon; an invalid weapon falls back to unarmed.

**Unarmed defaults on the ability** (`UDAGA_MeleeAttack` constructor): `BaseDamage` 20, `HitDelay` 0.35 s, `SwingDuration` 0.8 s, `Range` 150 cm, `Radius` 60 cm, `StaminaCost` 10. With no weapon wielded, these replace the Unarmed preset's damage, reach, radius, timing and cost (`UDAGA_MeleeAttack::ResolveWeapon`), so bare fists currently hit as hard as an Arming Sword but with Blunt damage. See Known gaps.

### Light and heavy attacks

| Setting | Default | Effect |
|---|---|---|
| `HeavyAttackDamageMultiplier` | 1.65 | Heavy `BaseDamage` = light x this |
| `HeavyAttackStaminaMultiplier` | 1.75 | Heavy stamina cost = light x this |
| `HeavyAttackDurationMultiplier` | 1.35 | Heavy `HitDelay` and `SwingDuration` = light x this |

`FDACombatRules::ComputeHeavyStats` applies these (each clamped to at least 1). Heavy Arming Sword: 33 damage, 17.5 stamina, hit at 0.47 s, swing 1.08 s.

Stamina cost per swing = weapon `StaminaCost` (x heavy multiplier) x the weapon skill's StaminaCost multiplier (down to 0.75 at the skill's top level). The skill multiplier is read on both machines from the replicated skill list so the owning client predicts the same cost the server charges (`UDAGA_MeleeAttack::ActivateAbility`). Damage per hit = weapon `BaseDamage` x the skill's Damage multiplier (up to 1.5 at the top) (`UDAGA_MeleeAttack::GetSkilledDamage`, server only).

A heavy attack with a bow is possible (middle mouse with a bow wielded): it gets the heavy multipliers, counts as `bHeavy` for posture, but it is not melee so it cannot execute or riposte.

### Melee sweep

`UDAGA_MeleeAttack::ServerSweepAndApplyDamage`: a sphere of the weapon's `Radius` swept from `min(Radius, Reach)` in front of the actor to `Reach` in front, against `ECC_Pawn`. Each actor is hit at most once per swing; dead targets are skipped. The blow's `Origin` is the attacker's location, so a guard facing the attacker counts.

### Guard, block and parry

| Setting | Default | Effect |
|---|---|---|
| `ParryWindowSeconds` | 0.22 s (clamped 0.05..1.0) | After raising the guard, `State.Parrying` lasts this long |
| `ParryRetrySeconds` | 0.8 s | Raising the guard again sooner than this after the last parry window opened only blocks (`FDACombatRules::CanOpenParryWindow`) |
| `GuardArcDegrees` | 120 deg (10..360) | Hits from outside this arc in front of the defender land as if there were no guard (`FDACombatRules::IsInGuardArc`, height ignored; 360 or standing on top of each other always counts) |
| `BlockDamageMitigation` | 0.75 | A blocked hit does 25% |
| `BlockStaminaCostPerHit` | 12 | Stamina per blocked hit; less than this left breaks the guard |
| `BlockingMoveSpeedMultiplier` | 0.55 | Move speed while guarding |

The block ability has `StaminaCost` 0 (raising the guard is free). While it is held it grants `State.Blocking` and `State.Stamina.RegenBlocked`, so **stamina does not regenerate while guarding**, and posture does not regenerate either (`StepPostureRegen` skips `State.Blocking`).

Any weapon can guard, including bare hands. Shields give no extra protection yet.

### Parry stagger and riposte

| Setting | Default | Effect |
|---|---|---|
| `ParryStaggerSeconds` | 1.0 s (0..10) | How long a parried melee attacker reels. 0 = a parry only wears posture down |
| `ParryStaggerMaxDistance` | 400 cm | An attacker further than this from the parrier only loses posture (no stagger, no riposte). Keeps enemy archers, slingers and long charges, which share the melee path, from reeling across the field. 0 = no limit |
| `bParryStaggerLocksAttacks` | true | Adds `State.Lockout.Attack`, cancels light and heavy attacks |
| `bParryStaggerLocksGuard` | true | Adds `State.Lockout.Guard`, cancels the guard |
| `bParryStaggerLocksDodge` | true | Adds `State.Lockout.Dodge`, cancels a dodge |
| `bParryStaggerLocksHealing` | true | Adds `State.Lockout.Heal`, cancels a bandage |
| `ParryStaggerMoveSpeedMultiplier` | 0.3 | Move speed of a reeling player. Enemies stand still |
| `ParryStaggerMontage` | empty | Played by a parried player, stopped when the stagger ends |
| `ParryStaggerSound` | empty | Heard where the parried attacker stands; an enemy definition can replace it |
| `RiposteWindowSeconds` | 1.0 s (0..10) | After a parry, a melee hit on the attacker counts as a riposte. 0 = no ripostes. May outlast the stagger |
| `RiposteDamageMultiplier` | 1.5 | Damage of a riposte. Against a broken posture the higher of the two multipliers counts, never both |
| `bRiposteOnlyByParrier` | true | Only whoever parried gets the riposte. Off = anyone's melee hit does |
| `bRiposteEndsOnHit` | true | The first riposte to land (not blocked) closes the window. Off = every hit inside it gets the bonus |

What happens on a parry (`UDAAbilitySystemComponent::ServerStaggerFromParry`):

1. Only a **melee** attacker is punished (`FDACombatHit::bMelee`). An archer across the field is not.
2. Posture first: the attacker loses 45. If that breaks their posture, the longer posture stun replaces the stagger.
3. If the attacker is within `ParryStaggerMaxDistance` (2D distance), the riposte window opens for `RiposteWindowSeconds x ParryStaggerScale`, owned by the parrier.
4. The stagger lasts `ParryStaggerSeconds x ParryStaggerScale`. It is skipped if the scale is 0, the attacker is dead or downed, or their posture is already broken.
5. The lockout tags are set (tag-only replicated), abilities they lock are cancelled, then `State.Staggered` is set last so listeners already see the lockouts. Each ability lists its lockout tag in `ActivationBlockedTags`, so the owning client refuses them too once the tags arrive.
6. A timer ends the stagger and clears all five tags. `ServerClearStagger` also ends it early and closes the riposte window on death, on going down and on a fresh spawn.

`ParryStaggerScale` is 1 for players. Enemies take it from `UDAEnemyDefinition::ParryStaggerScale` (0 when the enemy's `MaxPosture` is 0).

### Posture

| Setting | Default | Effect |
|---|---|---|
| `PostureDamageFromLight` | 15 | Posture a light blow takes from a guard |
| `PostureDamageFromHeavy` | 35 | Posture a heavy blow takes from a guard |
| `UnguardedPostureFraction` | 0.5 (0..2) | Share of the above a clean hit takes. 0 = only blocked hits wear posture |
| `PostureBrokenDamageMultiplier` | 1.5 | Damage against a broken posture (the critical window) |
| `ParryAttackerPostureDamage` | 45 | Posture a parried attacker loses |
| `PostureBreakDurationSeconds` | 2.5 s (min 0.2) | Stun when posture reaches 0 |
| `PostureRegenPerSecond` | 12 | Posture regained per second once the delay is over |
| `PostureRegenDelaySeconds` | 2.0 s | Seconds after posture damage before regen starts |
| `PostureBrokenMoveSpeedMultiplier` | 0.2 | Move speed while posture-broken |

Starting posture is 100 (`UDAGE_PlayerDefaultAttributes`; `MaxPosture` can never go below 1). How many hits break a 100-posture guard: 7 blocked light hits (15 each, the 7th takes it to -5) or 3 blocked heavy hits (35 each). A defender also loses the guard when they have less than 12 stamina when a hit lands: with 100 stamina and no regen (guarding blocks regen), 8 blocked hits leave 4, so the 9th breaks the guard if posture has not already gone.

Posture regen runs on the server in `UDAAbilitySystemComponent::StepPostureRegen`, which does nothing while dead, downed, posture-broken or guarding. Players step it from the stamina timer (every `StaminaRegenInterval`, 0.1 s); enemies step it from their think timer (`ThinkIntervalSeconds`, 0.2 s). `ServerDamagePosture` and `ServerBreakPosture` are ignored while posture is already broken.

**Posture break, players** (`ADACharacterBase::HandlePostureBroken`): sets `State.PostureBroken`, cancels all abilities, and after `PostureBreakDurationSeconds` clears it and sets posture to max (`OnPostureBreakExpired`).

**Posture break, enemies** (`ADAEnemyCharacter::HandlePostureBroken`): cuts the attack in progress short, sets `State.PostureBroken` and the replicated `bStaggered` flag (which plays `OnStaggered`, the Blueprint hook for the art, and stops the wind-up montage), and after `PostureBreakDurationSeconds` clears it and refills posture.

### Stun summary

There are two stuns, both server-timed:

| Stun | Cause | Length | Tags | Movement |
|---|---|---|---|---|
| Parry stagger | Your melee blow was parried within 4 m | 1.0 s x scale | `State.Staggered` + `State.Lockout.*` | Players x0.3, enemies stand still |
| Posture break | Posture reached 0 | 2.5 s | `State.PostureBroken` | x0.2; enemies stop |

A posture break always replaces a stagger (`ServerDamagePosture` calls `EndStagger` before broadcasting the break).

### Downed, revive, execute and bleedout

| Setting | Default | Effect |
|---|---|---|
| `DownedDurationSeconds` | 20 s (min 1) | Bleedout before death |
| `ReviveHealthFraction` | 0.35 (0.05..1) | Health on getting up (at least 1, at most max). Posture is refilled too |
| `ReviveDurationSeconds` | 4 s (min 0.5) | How long a helper must stay |
| `ReviveMaxDistance` | 350 cm (min 100) | How far the helper may drift |
| `bHeavyAttackExecutes` | true | A player's heavy melee blow finishes off a downed player |
| `DownedMoveSpeedMultiplier` | 0.35 | Crawl speed while downed |

`ADACharacterBase::bEnableDownedState` (true by default, per character class) decides whether the first lethal hit downs or kills.

**Going down** (`ADACharacterBase::HandleOutOfHealth`): `State.Downed` is set, all abilities are cancelled, any stagger is cleared, and a bleedout timer starts. The replicated `FDADownedState` (`bDowned`, `bBeingHelped`, `RevivePercent`, `BleedoutSeconds`) is refreshed every 0.2 s (`DownedTickSeconds`) and a small `ReviveShape` sphere (90 cm, Visibility channel, query only while downed) lets the interaction prompt find a body on the ground. Downed players cannot use things in the world (`UDAInteractionComponent::GetLivingPawn` refuses them), cannot start any ability, and enemies neither target nor hit them (`ADAEnemyCharacter` skips downed pawns).

**Helping up** (`ADACharacterBase::ServerInteract`, `TickDowned`, `FDAReviveRules`):
1. Another living player looks at the body and presses E. The prompt reads "Help {name} up ({n}s left)", then "Helping {name} up: {n}%".
2. The server refuses if the victim is not downed, someone else is already helping, or the helper is busy. Busy means dead, downed, posture-broken, staggered, attacking, guarding or dodging (`IsBusyForRevive`). Pressing again while already helping does not restart it.
3. The bleedout timer pauses.
4. Every 0.2 s, `FDAReviveRules::ShouldContinue` checks: victim still downed, helper not busy, helper alive, helper's health not lower than at the last check (any drop means they were hit), and helper within `ReviveMaxDistance`. Any failure breaks it off and the bleedout resumes from where it stopped.
5. Progress = floor(100 x elapsed / duration), held at 99 until the full duration; at 100 the victim gets up (`ServerRevive`).

Anyone can help, party or not.

**Execution:** `FDACombatHit::bCanExecute` is set only for a player's heavy **melee** blow (`UDAGA_MeleeAttack::ApplyHit`). Light attacks, arrows and enemy attacks pass over downed players (`NoTarget`). An execution is also refused when the party rules protect the victim from the attacker, when `bHeavyAttackExecutes` is off, or when the season's zone rules set player damage to 0 (`UDASeasonSubsystem::GetPvPDamageMultiplier` <= 0). On success `UDAAbilitySystemComponent::OnExecuted` fires and the character dies with the executor as the killer, so the death event (and infamy) counts it as that player's kill.

**Bleedout:** when the timer runs out the character dies with the original instigator as the killer.

### Death and respawn

`ADACharacterBase::Die` (server):
1. Clears the downed state, the bleedout and posture timers, and the downed and posture-broken tags.
2. Sets `State.Dead`, cancels all abilities, clears any stagger.
3. For a player, calls `UDAZoneRiskSubsystem::HandlePlayerDeath`, which drops loot by zone tier, broadcasts the player death event (infamy, bounties) and writes the death summary.
4. `MulticastOnDeath` stops movement, turns off capsule collision and ragdolls the mesh (not on a dedicated server).
5. After `RespawnDelay` (5 s, `ADACharacterBase`), `ServerRespawn` finds the nearest active `ADARespawnShrine` to the death location, destroys the pawn and restarts the player at the shrine's respawn transform, or at the game mode's normal start if no shrine exists.

A fresh pawn clears dead, downed, posture-broken and stagger state, re-applies `UDAGE_PlayerDefaultAttributes` (full health, stamina and posture) and restarts stamina regen (`ADACharacterBase::PossessedBy`).

**Death summary.** `FDADeathSummary` ([DADeathSummary.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DADeathSummary.h)) is replicated to the owning player only (`ADAPlayerState::LastDeathSummary`, `COND_OwnerOnly`):

| Field | Filled from |
|---|---|
| `DeathLocation` | Where the pawn died |
| `RemainsLocation`, `bHasRemains` | The loot container's location, if anything dropped |
| `ZoneTier` | The zone tier at the death location |
| `ItemsDroppedCount` | Items that dropped |
| `KillerName` | The killing player's name; empty for enemies and the world |
| `PreferredRespawn` | `NearestShrine`, `GuildHall` or `ClaimedKeep`, set by the client through `ADAPlayerState::RequestSetPreferredRespawn`; kept across deaths |

`FormatDeathText` gives "Slain by {killer or 'the wilds'} \| Items dropped: {n} \| Remains at (x, y, z)" or "No remains dropped". `ADAPlayerState::OnDeathSummaryUpdated` fires on the server and on the owner when it changes.

**Respawn shrines.** `ADARespawnShrine` ([DARespawnShrine.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DARespawnShrine.h)) is a placeable actor:

| Property | Default | Meaning |
|---|---|---|
| `ShrineName` | "Ashen Shrine" | Display name |
| `bActive` | true | Inactive shrines are skipped by `FindNearestShrine` |
| `RespawnOffset` | (160, 0, 92) cm, local space | Where the player appears relative to the shrine |

`FDARespawnResolver::ResolveTransform` can pick a guild hall or keep transform when given one, falling back to the nearest shrine and then to the death location. It is tested but not yet called by `ServerRespawn`, which always uses the nearest shrine (see Known gaps).

### Projectiles and arrows

Ranged weapons (`FDAWeaponStats::bRanged`) take one ammo item (`AmmoItemId`) from the shooter's inventory on the server at the hit frame. No ammo means no shot, and the stamina is already spent. Aim is the server's view of the controller rotation (`GetActorEyesViewPoint`); the client only steers. A line trace against world static and dynamic geometry finds where walls stop the shot.

- **`ProjectileSpeed` 0 (preset Bow):** hitscan. A sphere of the weapon's `Radius` is swept along the aim to `Reach`; the nearest living target closer than the first wall takes the hit. One arrow, one target.
- **`ProjectileSpeed` > 0 (War Bow, 4200 cm/s):** the server spawns an `ADAProjectile` 60 cm in front of the eyes, aimed at the wall hit or the end of the reach (so the muzzle and camera converge, `ADAProjectile::ComputeLaunchVelocity`).

`ADAProjectile` ([DAProjectile.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DAProjectile.h)) defaults: replicated with movement, `InitialLifeSpan` 4 s, sphere collision radius 8 cm ("Projectile" profile, blocks everything, ignores the shooter), `InitialSpeed` 4200, `MaxSpeed` 6000, gravity scale 0.35, no bounce, rotation follows velocity. On its first impact (server only) it lands its `FDACombatHit` through `ServerApply` with `Origin` = where it was launched (a guard faces the archer, not the point of impact), trains the bow skill if it landed, and destroys itself.

Arrows are not melee (`bMelee` false): a parry stops the damage but does not stagger the archer, and arrows cannot riposte or execute.

### Lock-on

`UDALockOnComponent` ([DALockOnComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DALockOnComponent.h)) is on every `ADAPlayerCharacter`. It is client-side camera assistance only; it does not change what the server hits.

| Property | Default | Meaning |
|---|---|---|
| `MaxLockOnRange` | 1800 cm | Candidates further than this are not picked; a locked target further than 1.25x this (2250 cm) is dropped |
| `MaxHalfAngleDegrees` | 45 | Half-angle of the camera cone candidates must be in |
| `TrackingInterpSpeed` | 10 | How fast the camera turns to the target |

Tab toggles it. A candidate is any pawn with an ability system component that is not dead and not the owner. `FDACombatRules::ScoreLockOnCandidate` scores = 0.45 x (1 - distance/range) + 0.55 x (how close to the centre of the cone), and the highest score wins. While locked, `ADAPlayerCharacter::Tick` interpolates the control rotation towards a point 45 cm above the target's origin, pitch clamped to -65..65. The HUD shows the locked target's health bar.

### Armour and mobility

The heaviest worn armour slows the wearer and makes dodging dearer (`FDACombatRules`):

| Heaviest armour | Move speed (`GetArmourMoveSpeedMultiplier`) | Dodge stamina (`GetArmourDodgeStaminaMultiplier`) | Dodge cost (base 20) |
|---|---|---|---|
| None | 1.00 | 0.90 | 18 |
| Cloth | 1.00 | 0.90 | 18 |
| Leather | 0.96 | 1.00 | 20 |
| Mail | 0.88 | 1.20 | 24 |
| Plate | 0.82 | 1.35 | 27 |

Move speed multipliers stack in `UDACharacterMovementComponent::GetMaxSpeed`: armour x one state multiplier (downed 0.35, else posture-broken 0.2, else staggered 0.3, else guarding 0.55), then x sprint 1.55 when sprinting on foot. The player's walk speed is 500 cm/s (`ADAPlayerCharacter` constructor), so plate walks at 410 and sprints at about 636.

### Bandage healing

`UDAGA_Heal` ([DAGA_Heal.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Abilities/DAGA_Heal.cpp)):

| Setting | Default | Effect |
|---|---|---|
| `BandageTotalHeal` | 45 | Base health over the channel (before the Herbalism roll) |
| `BandageDurationSeconds` | 4.5 s (min 0.5) | Channel length |
| `BandageTickIntervalSeconds` | 0.5 s (min 0.1) | Tick interval (9 ticks of 5 health at base) |
| `BandageOutOfCombatDelaySeconds` | 4.0 s | Read only by `FDACombatRules::CanBandageHeal`, which the ability does not call yet |

1. Can only start with health above 0 and below max, and not while attacking, dodging, guarding, already bandaging, or locked out by a parry stagger.
2. On the server, the total is rolled once: a d20 on Herbalism against `BandageDC` (8). Met: full 45. Missed: half (22.5). Natural 20: 1.5x (67.5). Natural 1: none, and the bandage ends at once. One roll counts for `BandageRollSeconds` (20 s): starting again sooner reuses it, so a bad roll can't be thrown away (a spoiled one says "The bandage is spoiled. Give it a moment before you try again."). `bBandageRolls` off = always 45. The try trains Herbalism through `Check.Medicine`. See [Dice and Checks](Dice-and-Checks).
3. Each tick heals `TotalHeal x (interval / duration)`, never past max health.
4. The channel ends early if health drops (you were hit), or you start attacking, guarding or dodging, or die or go down; it also ends at full health or when the duration runs out.

Starting a bandage does not consume an `Item_Bandage` (see Known gaps).

### Hit reaction and crits

- **Crits** are decided in `UDAExecCalc_Damage` (above): player default `CritChance` 10%, `CritDamage` 50 (x1.5). Enemies have both set to 0 (`ADAEnemyCharacter::ApplyStats`), so they only crit on a natural 20 when the d20 roll is on. The crit flag is stored on `FDAGameplayEffectContext`.
- **Hit reactions:** there is no flinch or hit-react animation on master. The only reactions are the parry stagger (montage and sound slots, empty), the posture break (`ADAEnemyCharacter::OnStaggered` Blueprint hook, and for players only the tag), downed and death ragdoll.

### Enemy combat weights

Enemies (`ADAEnemyCharacter`, module `DAEncounters`; see [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)) use the same ability system component class and attribute set, and their attacks go through `ServerApply`. Each `FDAEnemyAttack` is telegraphed: the server replicates an `FDAAttackTelegraph` (shape, origin, facing, wind-up), and after `WindupSeconds` every live, targetable player inside the shape (nudged inwards by their capsule radius) takes a blow with `Origin` = the telegraph origin. `FDAEnemyAttack::MinWindupSeconds` is 0.6 s so players can always react; data validation rejects shorter wind-ups. Damage = `Attack.Damage` x the enemy's damage multiplier (a boss phase's `DamageMultiplier`).

Relevant `UDAEnemyDefinition` fields:

| Field | Default | Meaning |
|---|---|---|
| `MaxHealth` | 100 | |
| `DamageReduction` | 0 (0..90) | Percent |
| `MaxPosture` | 100 | 0 = never staggers from posture or parries |
| `ParryStaggerScale` | 1 (0..5) | Multiplies stagger and riposte window times; 0 = shrugs parries off |
| `ParryStaggerMontage`, `ParryStaggerSound` | empty | Enemy's own stagger art; sound falls back to the combat settings |
| `ArmourClass` | None | How weapon damage types land |
| `FDAEnemyAttack::bHeavy` | false | Wears a guard down like a player's heavy attack (35 posture) |

Code presets get their posture and heavy flags from one table, `DAEnemyCombatWeight` ([DAEnemyCombatWeight.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Private/Enemies/DAEnemyCombatWeight.cpp)); a `DAEnemy` asset sets its own values instead.

| Preset ID | MaxPosture |
|---|---|
| `Boss_Warlord` | 300 |
| `Boss_SealEater` | 300 |
| `Boss_PyreWarden` | 320 |
| `Boss_HillReturned` | 360 |
| `Boss_GraftKnot` | 450 |
| `Enemy_Rootrot_Rejoined` | 220 |
| `Enemy_Rootrot_Bear` | 200 |
| `Animal_Bear` | 180 |
| `Enemy_Brute` | 160 |
| `Enemy_Deserter_IronholdClans` | 150 |
| Every other preset | 100 (the definition default) |

Heavy attack names (every one telegraphs 0.8 s or more): Ground Slam, Rear and Slam, Anvil Slam, Upheaval, Thorn Ring, Burn It Standing, Burst, Root Grasp, Charge, Tendril Charge, Runner Strike, Rush, Firebreak, Overhead, Heavy Swing, Whirlwind, Captain's Whirl.

A 300-posture boss takes 7 parries (45 each) to break on parries alone. A parried enemy within 4 m reels (its attack is cut short and it stands still); one further away, like an archer, only loses posture. Enemies have no stamina, so they never run out of guard (they do not block) and their posture regenerates from their think timer.

### Combat states (gameplay tags)

Defined in [DAGameplayTags.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/DAGameplayTags.cpp):

| Tag | Set by | Meaning |
|---|---|---|
| `State.Dead` | `Die`, enemy death | Dead |
| `State.Downed` | `HandleOutOfHealth` | Awaiting revive, execution or bleedout |
| `State.Attacking` | Melee abilities (activation-owned); enemy attacks | Mid-attack |
| `State.Dodging` | `UDAGA_Dodge` | Mid-dodge |
| `State.Blocking` | `UDAGA_Block` | Guard held |
| `State.Parrying` | `UDAGA_Block` (loose, for the parry window) | Inside the parry window |
| `State.PostureBroken` | Posture handlers | Stunned |
| `State.Staggered` | `ServerStaggerFromParry` | Reeling from a parry |
| `State.Lockout.Attack/Guard/Dodge/Heal` | `ServerStaggerFromParry` | Cannot start that action |
| `State.Invulnerable` | `UDAGA_Dodge` (i-frames), admin god mode | Damage ignored |
| `State.Healing` | `UDAGA_Heal` | Bandaging |
| `State.Stamina.RegenBlocked` | `UDAGA_Block` | No stamina regen |
| `Data.Damage` | `ServerApply` | Set-by-caller damage |
| `Data.PostureDamage`, `Data.Heal` | (defined, not used on master) | |

---

## How it works

### Classes and modules

| Class / struct | Module | File | Role |
|---|---|---|---|
| `UDAAbilitySystemComponent` | DAGameplay | [DAAbilitySystemComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/DAAbilitySystemComponent.h) | Grants abilities keyed by input tag, routes input, retries refused inputs, server stamina and posture regen, posture damage and break, parry stagger and riposte window, `OnExecuted` |
| `UDAAttributeSet` | DAGameplay | [DAAttributeSet.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/DAAttributeSet.h) | Health, MaxHealth, Shield, MaxShield, Stamina, MaxStamina, StaminaRegenRate, StaminaRegenDelay, Mana, MaxMana, Posture, MaxPosture, DamageReduction, CritChance, CritDamage, and meta attributes IncomingDamage and IncomingPostureDamage |
| `DAVitalRules` | DAGameplay | [DAVitalRules.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/DAVitalRules.h) | Floors for max values (`MinMaxHealth` 1, `MinMaxStamina` 1, 0 for Shield and Mana) and "current follows a lower max only" |
| `UDAGameplayAbility` | DAGameplay | [DAGameplayAbility.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGameplayAbility.h) | Base ability: instanced per actor, locally predicted, `InputTag`, `StaminaCost`, blocked while dead, downed or posture-broken |
| `UDAGA_MeleeAttack`, `UDAGA_HeavyAttack` | DAGameplay | [DAGA_MeleeAttack.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGA_MeleeAttack.h) | Weapon attack (melee sweep or ranged shot); heavy variant |
| `UDAGA_Block` | DAGameplay | [DAGA_Block.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGA_Block.h) | Guard and timed parry |
| `UDAGA_Dodge` | DAGameplay | [DAGA_Dodge.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGA_Dodge.h) | Dash with i-frames |
| `UDAGA_Heal` | DAGameplay | [DAGA_Heal.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Abilities/DAGA_Heal.h) | Bandage heal over time |
| `UDAGE_Damage` | DAGameplay | [DAGameplayEffects.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Effects/DAGameplayEffects.h) | Instant damage effect running `UDAExecCalc_Damage` |
| `UDAGE_StaminaCost` + `UDAMMC_StaminaCost` | DAGameplay | same, and `DAMMC_StaminaCost.h` | Shared ability cost |
| `UDAGE_PlayerDefaultAttributes` | DAGameplay | same | Starting attributes, re-applied every spawn |
| `UDAExecCalc_Damage` | DAGameplay | [DAExecCalc_Damage.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Effects/DAExecCalc_Damage.h) | Crit, d20 roll, armour, season, damage reduction |
| `FDACombatHit`, `FDACombatHits` | DAGameplay | [DACombatHit.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DACombatHit.h) | One blow and the single server hit path |
| `FDACombatTuningSettings`, `UDACombatTuningDataAsset`, `FDACombatRules`, `FDADefenseResolution` | DAGameplay | [DACombatTuning.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DACombatTuning.h) | Tunables, per-class override asset, pure combat math |
| `UDACombatSettings` | DAGameplay (private) | `Private/Combat/DACombatSettings.h` | Project Settings page |
| `FDAReviveRules`, `FDAReviveCheck` | DAGameplay | [DAReviveRules.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DAReviveRules.h) | Revive interruption and progress rules |
| `FDADeathSummary`, `FDARespawnResolver`, `EDARespawnTarget` | DAGameplay | [DADeathSummary.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DADeathSummary.h) | Death screen data and respawn choice |
| `ADARespawnShrine` | DAGameplay | [DARespawnShrine.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DARespawnShrine.h) | Placeable respawn point |
| `ADAProjectile` | DAGameplay | [DAProjectile.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DAProjectile.h) | Ballistic arrow |
| `UDALockOnComponent` | DAGameplay | [DALockOnComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Combat/DALockOnComponent.h) | Soft lock-on |
| `FDAWeaponStats`, `FDAWeaponRules`, `EDADamageType`, `EDAArmourClass`, `EDAWeaponKind` | DAGameplay | [DAWeaponTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Items/DAWeaponTypes.h) | Weapon numbers and armour matrix |
| `ADACharacterBase` | DACharacters | [DACharacterBase.h](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Public/DACharacterBase.h) | Startup abilities, default attributes, downed/revive/execute, posture break, death, respawn |
| `ADAPlayerCharacter` | DACharacters | [DAPlayerCharacter.h](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Public/DAPlayerCharacter.h) | Input bindings, guard facing, lock-on camera, jump and sprint stamina |
| `UDACharacterMovementComponent` | DACharacters | [DACharacterMovementComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Public/DACharacterMovementComponent.h) | Speed multipliers (armour, combat states, sprint) |
| `ADAEnemyCharacter`, `FDAEnemyAttack`, `FDAAttackTelegraph`, `FDAAttackShape`, `DAEnemyCombatWeight` | DAEncounters | `Source/DAEncounters/...` | Enemy fighters and their telegraphed attacks |

### Where the ability system lives

The player's ASC and attribute set live on `ADAPlayerState`, so skills, gear and the ASC survive death and respawn. `ADACharacterBase::InitAbilitySystem` binds actor info (owner = player state, avatar = pawn) on the server at possession and on clients in `OnRep_PlayerState`. Enemies own their own ASC on the actor. `UDASkillComponent::FindFor` and `FDACombatHits::ServerTrainWeaponSkill` accept either the pawn or the player state.

### Data flow of a light swing

```mermaid
sequenceDiagram
    participant C as Owning client
    participant S as Server
    participant T as Target ASC
    C->>C: Press LMB: AbilityInputPressed(Input.Melee.Light)
    C->>C: Predict activation: ResolveWeapon, skill stamina multiplier, CommitAbility (cost), montage
    C->>S: GAS replicates activation (prediction key)
    S->>S: Same ResolveWeapon and cost from server's own catalog and gear
    S->>S: CommitAbility (fails cleanly if stamina too low, GAS rolls the client back)
    S->>S: WaitDelay(HitDelay) then sphere sweep
    S->>T: FDACombatHits::ServerApply per actor hit
    T-->>S: Outcome (Hit, Blocked, Parried...)
    S->>S: Landed? train Weapon.<Kind> skill
    S->>S: WaitDelay(SwingDuration) then EndAbility
```

### Attribute rules

- `PreAttributeChange` clamps Health, Shield, Stamina, Mana and Posture to 0..their max; floors MaxHealth and MaxStamina at 1, MaxPosture at 1, MaxShield and MaxMana at 0; StaminaRegenRate and StaminaRegenDelay at 0; DamageReduction and CritChance to 0..100.
- When a max value drops (gear taken off, a debuff), the server pulls the current value down with it (`ClampCurrentToMax`). Raising a max never refills the current value.
- `OnOutOfHealth` and `OnPostureBroken` fire once each; they re-arm as soon as the value goes back above 0 by any route (an effect, a revive, a posture reset).
- `ForceOutOfHealth` drops shield and health to 0 and fires `OnOutOfHealth` as a killing blow would (used by the admin `kill` command).

Starting attributes (`UDAGE_PlayerDefaultAttributes`, overrides, max values first):

| Attribute | Value | Attribute | Value |
|---|---|---|---|
| MaxHealth / Health | 100 / 100 | MaxMana / Mana | 50 / 50 |
| MaxShield / Shield | 50 / 0 | MaxPosture / Posture | 100 / 100 |
| MaxStamina / Stamina | 100 / 100 | DamageReduction | 0 |
| StaminaRegenRate | 15 per second | CritChance | 10 |
| StaminaRegenDelay | 1 s | CritDamage | 50 |

The attribute set constructor has the same values except MaxShield 0 and CritChance/CritDamage 0 until the effect is applied.

---

## Server authority and replication

| What | Runs on | Replicates to |
|---|---|---|
| Hit detection (sweep, trace, projectile impact) | Server only | Nothing; outcome shows through attributes and tags |
| `FDACombatHits::ServerApply`, damage effect, posture, stagger, riposte | Server only | Attributes and tags |
| Ability activation and stamina cost | Predicted on owning client, confirmed by server | GAS prediction |
| Health, MaxHealth, Shield, MaxShield, Posture, MaxPosture | Server | Everyone (`COND_None`) |
| Stamina, MaxStamina, StaminaRegenRate, StaminaRegenDelay, Mana, MaxMana, DamageReduction, CritChance, CritDamage | Server | Owner only |
| Loose state tags (`State.Downed`, `State.Dead`, `State.PostureBroken`, `State.Staggered`, lockouts, `Armour.Class.*`) | Server | Tag-only replication |
| `State.Invulnerable` from a dodge | Each machine running the ability | Only the server's copy decides damage; the client's drives the HUD |
| `FDADownedState` | Server | Everyone (`DOREPLIFETIME`) |
| `FDADeathSummary` | Server | Owner only |
| `ADAPlayerCharacter::bInFirstPerson` | Owning client, then `ServerSetFirstPerson` | Simulated proxies (`COND_SkipOwner`) |
| Lock-on | Owning client only | Not replicated |
| Enemy telegraph | Server | Everyone |

Client inputs never pick numbers. The server reads weapon stats from its own item catalog for the item it knows is wielded (`UDAEquipmentComponent::GetWieldedWeaponItem`), aims ranged shots from its own view of the controller rotation, times every stun, bleedout and revive, and checks revive distance and interruptions itself. The only client-to-server requests in combat are GAS ability activation (validated by GAS tag and cost checks), the interaction request to help someone up (validated by `ServerInteract`), `RequestSetPreferredRespawn`, and `ServerSetFirstPerson`.

**Settings must match.** Server and clients must ship the same Project Settings > DarkAge Combat values: the client predicts movement speed (`GetMaxSpeed`) and the parry window from them.

---

## Data assets, settings and content

### Project Settings > Game > DarkAge Combat

`UDACombatSettings` (config `Game`, saved to `Config/DefaultGame.ini` as `[/Script/DAGameplay.DACombatSettings]`) holds one `FDACombatTuningSettings`. Code reads it with `FDACombatTuningSettings::Get()`. Every setting and its default:

| Category | Setting | Default | Limits |
|---|---|---|---|
| Block & Parry | `ParryWindowSeconds` | 0.22 s | 0.05..1.0 |
| Block & Parry | `ParryRetrySeconds` | 0.8 s | >= 0 |
| Block & Parry | `GuardArcDegrees` | 120 deg | 10..360 |
| Block & Parry | `BlockDamageMitigation` | 0.75 | 0..1 |
| Block & Parry | `BlockStaminaCostPerHit` | 12 | >= 0 |
| Parry Stagger | `ParryStaggerSeconds` | 1.0 s | 0..10 |
| Parry Stagger | `ParryStaggerMaxDistance` | 400 cm | >= 0 (0 = no limit) |
| Parry Stagger | `bParryStaggerLocksAttacks` | true | |
| Parry Stagger | `bParryStaggerLocksGuard` | true | |
| Parry Stagger | `bParryStaggerLocksDodge` | true | |
| Parry Stagger | `bParryStaggerLocksHealing` | true | |
| Parry Stagger | `ParryStaggerMoveSpeedMultiplier` | 0.3 | 0..1 |
| Parry Stagger | `ParryStaggerMontage` | empty | |
| Parry Stagger | `ParryStaggerSound` | empty | |
| Riposte | `RiposteWindowSeconds` | 1.0 s | 0..10 |
| Riposte | `RiposteDamageMultiplier` | 1.5 | >= 1 |
| Riposte | `bRiposteOnlyByParrier` | true | |
| Riposte | `bRiposteEndsOnHit` | true | |
| Posture | `PostureDamageFromLight` | 15 | >= 0 |
| Posture | `PostureDamageFromHeavy` | 35 | >= 0 |
| Posture | `UnguardedPostureFraction` | 0.5 | 0..2 |
| Posture | `PostureBrokenDamageMultiplier` | 1.5 | >= 1 |
| Posture | `ParryAttackerPostureDamage` | 45 | >= 0 |
| Posture | `PostureBreakDurationSeconds` | 2.5 s | >= 0.2 |
| Posture | `PostureRegenPerSecond` | 12 | >= 0 |
| Posture | `PostureRegenDelaySeconds` | 2.0 s | >= 0 |
| Movement | `BlockingMoveSpeedMultiplier` | 0.55 | 0..1 |
| Movement | `PostureBrokenMoveSpeedMultiplier` | 0.2 | 0..1 |
| Movement | `DownedMoveSpeedMultiplier` | 0.35 | 0..1 |
| Heavy | `HeavyAttackDamageMultiplier` | 1.65 | >= 1 |
| Heavy | `HeavyAttackStaminaMultiplier` | 1.75 | >= 1 |
| Heavy | `HeavyAttackDurationMultiplier` | 1.35 | >= 1 |
| Downed | `DownedDurationSeconds` | 20 s | >= 1 |
| Downed | `ReviveHealthFraction` | 0.35 | 0.05..1 |
| Downed | `ReviveDurationSeconds` | 4 s | >= 0.5 |
| Downed | `ReviveMaxDistance` | 350 cm | >= 100 |
| Downed | `bHeavyAttackExecutes` | true | |
| Healing | `BandageTotalHeal` | 45 | >= 1 |
| Healing | `BandageDurationSeconds` | 4.5 s | >= 0.5 |
| Healing | `BandageTickIntervalSeconds` | 0.5 s | >= 0.1 |
| Healing | `BandageOutOfCombatDelaySeconds` | 4.0 s | >= 0 (not read by the ability yet) |

### Per-class overrides: `UDACombatTuningDataAsset`

A `UDACombatTuningDataAsset` (one `FDACombatTuningSettings`) set in a class's `CombatTuning` slot replaces the project numbers for that class only:

| Slot | Reads from it |
|---|---|
| `UDAGA_MeleeAttack::CombatTuning` (and heavy) | Heavy multipliers; the blow's `FDACombatHit::Tuning`, so the target's guard, parry, posture and riposte maths use it too |
| `UDAGA_Block::CombatTuning` | Parry window and retry |
| `UDAGA_Heal::CombatTuning` | Bandage numbers |
| `ADACharacterBase::CombatTuning` | Downed time, revive health/time/distance, posture break time, stagger montage and sound |
| `UDAAbilitySystemComponent::CombatTuning` | Posture regen rate and delay |

Movement speed multipliers always come from the project settings (`UDACharacterMovementComponent::GetMaxSpeed` calls `Get()` with no override), and enemies always use project settings for their posture break time.

### Other per-class defaults

| Class | Property | Default |
|---|---|---|
| `ADACharacterBase` | `RespawnDelay` | 5 s |
| `ADACharacterBase` | `bEnableDownedState` | true |
| `ADACharacterBase` | `DefaultAttributesEffect` | `UDAGE_PlayerDefaultAttributes` |
| `UDAAbilitySystemComponent` | `StaminaRegenInterval` | 0.1 s (also the player posture regen step) |
| `UDAGA_MeleeAttack` | `Montage` | `/Game/Variant_Combat/Anims/AM_ComboAttack` (a weapon's own `Montage` wins) |
| `UDAGA_Dodge` | `Montage` | empty |

### Content

- Weapons: `bIsWeapon` and `Weapon` (`FDAWeaponStats`) on `UDAItemDefinition`, from code presets or `DAItem` assets; see [Items, Recipes and Inventory](Items-Recipes-and-Inventory).
- Armour class: `ArmourClass` on item definitions and enemy definitions.
- Enemy combat numbers: `UDAEnemyDefinition` and the `DAEnemyCombatWeight` table.
- Respawn shrines: place `ADARespawnShrine` actors in the level.

---

## Saving

Combat state is not saved. Health, posture, stamina, downed state, staggers and lock-on are reset on every spawn (`UDAGE_PlayerDefaultAttributes` is re-applied in `PossessedBy`). The weapon skills that scale combat are saved in the `DASkills` player section (see [Skills and Progression](Skills-and-Progression)); dropped loot and the death event's consequences are saved by their own systems ([Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)). `FDADeathSummary` lives on the player state for the session only.

---

## Console and admin commands

| Command | Where | What it does |
|---|---|---|
| `DADebugAttack` | Exec on `ADAPlayerCharacter` (non-Shipping) | Presses light attack once |
| `DADebugDodge` | Exec on `ADAPlayerCharacter` (non-Shipping) | Presses dodge once |
| `DADebugWalk <seconds>` | Exec on `ADAPlayerCharacter` (non-Shipping) | Walks forward with normal predicted input (default 2 s) |
| `da.Debug.AutoEngage <n>` | Console variable (non-Shipping) | 4 s after spawn the server moves the local player 110 cm in front of the nearest other player, facing them, then attacks n times, once a second from 5.5 s |
| `da.Debug.AutoWalk <seconds>` | Console variable (non-Shipping) | Locally controlled players walk forward once, 2 s after possession (headless net tests) |
| `da.Debug.LogMovement 1` | Console variable (non-Shipping) | Logs each player's location, velocity, health, stamina and dead flag once a second |
| `da.DnDRolls 0/1` | Console variable | Mirrors the d20 roll switch (see [Dice and Checks](Dice-and-Checks)) |
| `da heal [me\|target\|player]` | Admin (GameMaster) | Fills health, shield, stamina and mana |
| `da god [on\|off] [player]` | Admin (Developer builds) | Adds or removes a counted `State.Invulnerable` tag, so the player takes no damage |
| `da kill [target\|me\|player]` (alias `slay`) | Admin (Developer builds) | `ForceOutOfHealth` on the target, credited to the caller's pawn |
| `da killall [radius m]` | Admin (Developer builds) | Kills every enemy and animal nearby; they die normally and drop loot |
| `da setattr <attribute> <value> [player]` | Admin (Developer builds) | Sets an attribute's base value (Health, Stamina, MaxHealth...) |

See [Admin Suite and Debugging](Admin-Suite-and-Debugging) for the admin command system.

---

## Tests

Run with the filter `DA.` (with the dot). Combat tests live in `Source/DAGameplay/Private/Combat/DACombatTests.cpp` and `Source/DAGameplay/Private/Tests/` (`DACombatHitTests.cpp`, `DAReviveTests.cpp`, `DADeathSummaryTests.cpp`, `DAWeaponTests.cpp`, `DAVitalClampTests.cpp`, `DAVitalRulesTests.cpp`).

| Test | Covers |
|---|---|
| `DA.Gameplay.Combat.BlockMitigation` | Blocked damage and costs |
| `DA.Gameplay.Combat.ParryNegatesDamageAndCountersPosture` | Parry: no damage, attacker posture loss |
| `DA.Gameplay.Combat.PostureBreakThreshold` | When a guard breaks |
| `DA.Gameplay.Combat.PostureRegen` | Regen rate and delay |
| `DA.Gameplay.Combat.HeavyAttackScaling` | `ComputeHeavyStats` |
| `DA.Gameplay.Combat.HeavyAbilityDefaults`, `BlockAbilityDefaults`, `HealAbilityDefaults`, `DownedAndReviveDefaults` | Ability and tuning defaults |
| `DA.Gameplay.Combat.ReviveHealthCalculation` | `ComputeReviveHealth` |
| `DA.Gameplay.Combat.BandageHealRules` | `CanBandageHeal`, tick heal |
| `DA.Gameplay.Combat.LockOnCandidateScoring` | `ScoreLockOnCandidate` |
| `DA.Gameplay.Combat.ProjectileAimConvergence` | `ComputeLaunchVelocity` |
| `DA.Gameplay.Combat.ArmourMobilityDifferences` | Armour move speed and dodge cost |
| `DA.Gameplay.Combat.ShrineRespawnHelper` | Shrine respawn transform |
| `DA.Gameplay.Combat.ItemAndRecipeCatalogExpanded` | The combat items and recipes exist |
| `DA.Gameplay.Combat.Hit.GuardArc`, `.GuardAgainstRealHits`, `.ParryRetry`, `.PostureBreaksOnce`, `.StunnedCantAct`, `.UnguardedAndBrokenPosture`, `.CanFallAgainAfterRevive` | The single hit path against real ASCs |
| `DA.Gameplay.Combat.Parry.Stagger`, `.Riposte` | Parry stagger, lockouts, riposte window |
| `DA.Gameplay.Combat.Revive.Interruptions`, `.Progress` | `FDAReviveRules` |
| `DA.Gameplay.Combat.Execute` | Executions and their exceptions |
| `DA.Gameplay.Combat.DeathSummary.FormatAndRespawnResolver` | Death text and respawn resolver |
| `DA.Gameplay.Weapons.ArmourMatrixFavoursTheRightTool`, `.HeaviestWornArmour`, `.PresetsAreValidAndTradeOff`, `.TagsRoundTrip` | Weapon and armour rules |
| `DA.Gameplay.Vitals.GAS.LoweringMaxClampsCurrent`, `DA.Gameplay.Vitals.Rules.CurrentFollowsLowerMaxOnly` | Max value clamps |
| `DA.Encounters.CombatWeight.BossesAreHardToBreak`, `.HeavyHitsAreSlowToCome` | Enemy posture and heavy attack table |

Build status of individual features: see CHANGELOG.

---

## Known gaps and open work

- **No hit reactions.** There are no flinch or hit-react animations; only stagger, posture break, downed and ragdoll.
- **No stagger, revive, execution or riposte art.** `ParryStaggerMontage` and `ParryStaggerSound` are empty; animals have no stagger clip in `CreatureLooks.json` (their swing just stops). A riposte has no animation, sound or number of its own.
- **Downed HUD.** The downed player's HUD says only "DOWNED - bleedout"; `ADACharacterBase::GetDownedState` has the seconds and revive progress for a richer widget.
- **Shields.** Holding the guard drains stamina and blocked hits wear the shield down by the attacker's weapon class; when stamina or the shield runs out the guard breaks. Shield art and per-shield block values beyond that are still to come.
- **Respawn choice is not used.** `PreferredRespawn` can be set and `FDARespawnResolver` can resolve a guild hall or keep, but `ADACharacterBase::ServerRespawn` always uses the nearest shrine. No death screen widget reads `FDADeathSummary` yet.
- **Bandages are free.** `UDAGA_Heal` does not consume `Item_Bandage` or `Item_HealingPoultice` (the HUD shows their counts), and `BandageOutOfCombatDelaySeconds` is not enforced: only taking damage or acting during the channel stops it.
- **Unarmed numbers.** With no weapon, the ability's own defaults (20 damage, 10 stamina, sword timing) replace the Unarmed preset's 8 damage and 6 stamina.
- **Perfect dodge.** The dodge now has a cooldown (`DodgeCooldownSeconds`, 0.8 s, in DarkAge Combat), but the GDD's perfect dodge is not built.
- **Enemies do not block or dodge.**
- **Unused tags.** `Data.PostureDamage`, `Data.Heal` and the `IncomingPostureDamage` meta attribute exist but nothing applies them; posture changes go through `ServerDamagePosture`.
- **Template code.** `Source/DA/Variant_Combat` (`CombatCharacter`, `CombatEnemy` and friends) is Unreal template code from the project's start, separate from the DarkAge combat system described here.

### Designed, not yet in code

`Docs/GDD/04-Combat-Systems.md` describes a fuller design that is not on master: an input buffer and combo chains (Light 1 to 4 with frame data), chargeable heavy attacks with three charge levels, stances (Speed, Power, Range, Defense) with 16 stance abilities and a Focus resource, perfect dodge and perfect parry with slow motion, projectile deflection, a style meter, ten damage types (DarkAge has four: Slash, Pierce, Blunt, Arcane), status effects (bleed, burn, freeze), random damage variance, damage numbers, hit pause and screen shake, knockback, launch, wall splat and crumple reactions, and a StateTree enemy AI with weighted combo, feint and retreat choices (DarkAge enemies use `FDAEnemyBrain` with weighted telegraphed attacks instead).

---

## Related pages

- [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge)
- [Skills and Progression](Skills-and-Progression)
- [Dice and Checks](Dice-and-Checks)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Parties and Chat](Parties-and-Chat)
- [Seasonal PvP Rules](Seasonal-PvP-Rules)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Architecture and Modules](Architecture-and-Modules)
