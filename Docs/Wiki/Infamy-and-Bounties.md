# Infamy and Bounties

Preying on players who are meaningfully weaker than you earns **infamy**. Infamy climbs through three public tiers (Wanted, Notorious, Infamous); crossing one puts an **automatic bounty** on your head, and a hunter who kills you claims it. Players can also **fund bounties** with their own coin. One seasonal PvP rule tunes the whole thing. This is DarkAge's answer to open-world PvP griefing: killing is allowed, but killing the weak in the wrong place has a price that other players can collect.

Everything runs on the server. Clients only ever see each player's tier and whether a bounty is on them; raw infamy, bounty amounts per funder and anti-abuse history never leave the server. The code is in the `DAGameplay` module under `Infamy/`, with the wallet adapter in `Economy/` and saving in `Persistence/`. All the rules live in a plain-data ledger (`FDAInfamyLedger`) that touches no world, actor or coin, so every rule is covered by fast automation tests.


> **Since 2026-12-24:** infamy is witness-driven and crimes have kinds (trespass, theft, assault, murder) with jail or prison sentences, arrests, escapes and pickpocketing. See [Justice, Jail and Prison](Justice-Jail-and-Prison) and [Morality and Renown](Morality-and-Renown); parts of this page describe the kill rules from before that.

---

## How it plays

1. **You kill another player.** The server looks at where the victim died (zone tier), how strong each of you was at that moment (power rating) and the current season rule.
2. **Was it a crime?** You gain infamy if the victim was meaningfully weaker than you (at least 25 % weaker by default), or if you killed anyone at all in a Safe (heartland) zone. You gain nothing if:
   - the victim was already Wanted or worse (hunting outlaws is never a crime),
   - you are associated with the victim (guildmates, partymates, or partymates who left the party less than 10 minutes ago),
   - the victim started the fight with you and it was still live (self-defence),
   - the kill was part of a guild siege between the two sides (sanctioned war),
   - it was in a Full-loot (wilds) zone, where risk is expected,
   - it was a suicide or no player made the kill.
3. **Your tier shows.** Your nameplate tier (Clean, Wanted, Notorious, Infamous) and a bounty flag replicate to everyone. NPC greetings also react: from Wanted, townsfolk greet you warily; from Notorious, fearfully.
4. **A bounty goes up.** Crossing Wanted (100), Notorious (300) or Infamous (600) posts or raises your single automatic bounty: 50, 150 or 400 coins, minted when claimed.
5. **Someone hunts you.** When an eligible player kills you, they claim every bounty they can on you: player escrow plus the minted reward, and with an automatic bounty also 10 % of your coins. Your infamy is halved.
6. **Or you wait it out.** After 30 minutes of online time without a new gain, your infamy drains at 20 per hour. Logging out does not count down. Below 50 infamy your automatic bounty is withdrawn; at 0 you are forgotten.
7. **Anyone can put a price on someone.** Open the Bounties panel (default key **J**), pick an online player, type an amount and press Place. The coin leaves your wallet at once and sits on the board. If nobody claims it within 7 days, it comes back to you.

---

## Rules and numbers

All tuning is in `FDAInfamyRules` ([`DAInfamyTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamyTypes.h)), edited through a `UDAInfamyRulesAsset`. The code comment says "Placeholder numbers until playtests". Coins are whole coins (`int64`), the same unit as the regional markets.

### Gain

| Field | Default | Meaning |
| --- | --- | --- |
| `BaseInfamyPerKill` | 40 | Infamy for a victim just past the "meaningfully weaker" line, before zone and season scaling |
| `MinRelativeGap` | 0.25 | Victim counts as weaker from this relative gap up (killer at least 25 % stronger) |
| `MinAbsoluteGap` | 1 | The absolute gap must also be at least this, so tiny early ratings do not trip the rule |
| `FullRelativeGap` | 1.0 | Relative gap at which the gain reaches `MaxGapMultiplier` |
| `MaxGapMultiplier` | 3.0 | Gain multiplier at `FullRelativeGap` and beyond (clamp min 1) |
| `MinVictimPowerForRatio` | 1.0 | Victim power below this is treated as this (no divide by zero; clamp min 0.01) |
| `MaxInfamy` | 1000 | Cap |

Per zone tier (`FDAInfamyZoneRules`, set in the `FDAInfamyRules` constructor):

| Zone tier | Field | `GapGainMultiplier` | `FlatInfamyPerKill` | Meaning |
| --- | --- | --- | --- | --- |
| Safe (heartland) | `SafeZone` | 2.0 | 60 | Preying counts double, and any kill there is a crime |
| Partial (borderland) | `PartialZone` | 1.0 | 0 | Normal rate |
| Full (wilds) | `FullZone` | 0.0 | 0 | Risk is expected; no infamy |

### The gain formula

From `FDAInfamyLedger::ComputeKillInfamy` and `GetRelativeGap` ([`DAInfamyLedger.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Infamy/DAInfamyLedger.cpp)):

```
absolute gap  = KillerPower - VictimPower
relative gap  = absolute gap / max(VictimPower, max(0.01, MinVictimPowerForRatio))
counts        = bHasPowerGap and absolute gap >= MinAbsoluteGap and absolute gap > 0 and relative gap >= MinRelativeGap
t             = clamp((relative gap - MinRelativeGap) / (FullRelativeGap - MinRelativeGap), 0, 1)
gap part      = counts ? BaseInfamyPerKill x lerp(1, MaxGapMultiplier, t)
                         x zone.GapGainMultiplier x season.<Zone>GapMultiplier
                       : 0
flat part     = zone.FlatInfamyPerKill + season.<Zone>FlatBonus
gain          = (gap part + flat part) x season.InfamyGainMultiplier
infamy after  = min(max(1, MaxInfamy), infamy before + gain)
```

Every term is clamped to finite and non-negative. Non-finite power values mean "no gap" (only the flat part applies). Without a power rating on the event (`bHasPowerGap = false`), only the flat part applies.

Worked examples with the defaults and a neutral season:

| Situation | Partial zone | Safe zone | Full zone |
| --- | --- | --- | --- |
| Equal power (or gap under 25 %) | 0 | 60 (flat crime) | 0 |
| Killer 25 % stronger (`t = 0`) | 40 | 40 x 2 + 60 = 140 | 0 |
| Killer 62.5 % stronger (`t = 0.5`, x2) | 80 | 160 + 60 = 220 | 0 |
| Killer 100 % or more stronger (x3) | 120 | 240 + 60 = 300 | 0 |

So one heartland kill of a much weaker player goes straight to Notorious (300). The power tests in `DAPowerRatingSkillTests.cpp` check these same values (60, 0, 300, 120).

### Tiers

`EDAInfamyTier` (order matters, higher is worse):

| Tier | Threshold field | Default infamy |
| --- | --- | --- |
| `Clean` | | 0 |
| `Wanted` | `WantedThreshold` | 100 |
| `Notorious` | `NotoriousThreshold` | 300 |
| `Infamous` | `InfamousThreshold` | 600 |

`GetTierFor(Infamy)` returns Clean for non-finite values.

### Decay

| Field | Default | Meaning |
| --- | --- | --- |
| `DecayDelaySeconds` | 1800 s (30 min) | Decaying seconds after the last gain before decay starts. Reset by every gain |
| `DecayPerHour` | 20 | Infamy lost per hour once decay starts, times the season's `DecayMultiplier` |
| `bDecayWhileOffline` | false | Off: "logging out must not be a way to wait out infamy" |

`FDAInfamyLedger::AdvanceTime` first uses up `SecondsUntilDecay`, then decays at `DecayPerHour x DecayMultiplier / 3600` per second. The delay is stored as remaining seconds, not a timestamp, so it survives a restart. From 100 (just Wanted) it takes 30 min plus about 2.5 hours of online time to fall below 50 (bounty withdrawn), and 30 min plus 5 hours to reach 0.

When infamy reaches 0 the record's recent-victims list is cleared, and the record is removed entirely once no automatic bounty tier is outstanding.

### Automatic bounties

| Field | Default | Meaning |
| --- | --- | --- |
| `WantedBountyReward` | 50 | Coins minted for whoever claims a bounty posted at Wanted |
| `NotoriousBountyReward` | 150 | ... at Notorious |
| `InfamousBountyReward` | 400 | ... at Infamous |
| `DistinctVictimsForFullReward` | 3 | Minted reward scaled by distinct recent victims / this, up to 1. 0 or 1 = no scaling |
| `TargetForfeitBasisPoints` | 1000 (10 %) | Share of the target's coins the hunter also takes when an automatic bounty is claimed |
| `BountyClearInfamy` | 50 | The automatic bounty is withdrawn when infamy decays below this |
| `ClaimInfamyReductionShare` | 0.5 | Share of the target's infamy removed when any bounty on them is claimed |

`ComputeSystemBountyReward(Rules, Season, Tier, DistinctVictims)`:

```
reward = round(TierReward x season.BountyRewardMultiplier x clamp(DistinctVictims / DistinctVictimsForFullReward, 0, 1))
```

The record remembers up to `FDAInfamyRecord::MaxRecentVictims = 8` distinct victims (newest last). So infamy pumped by killing one alt over and over mints only a third of the reward.

A new automatic bounty is posted only when the killer's tier climbs **past** `FDAInfamyRecord::BountyTier` (the highest tier a bounty was posted for since infamy was last low). One crossing posts one bounty. The board keeps one system bounty per target: `PostOrRaiseSystemBounty` raises the tier and keeps the higher reward, and never lowers an existing one. System bounties never expire (`ExpiresAt = 0`); they are claimed or withdrawn.

### Player-funded bounties

| Field | Default | Meaning |
| --- | --- | --- |
| `MinPlayerBounty` | 10 | Smallest bounty a player may post (clamp min 1) |
| `PlayerBountyDurationSeconds` | 604800 s (7 days) | Then the funder is refunded. 0 = until claimed |
| `MaxActiveBountiesPerFunder` | 5 | Open bounties one funder may have at once |

`EDAPostBountyResult` values:

| Result | When |
| --- | --- |
| `Success` | Posted; coin escrowed |
| `InvalidPlayer` | Empty key, not a player state, coins <= 0 or above `FDACoinPurse::MaxCoins` (10^15), or the board refused after escrow (coin returned) |
| `FunderIsTarget` | Bounty on yourself |
| `BelowMinimum` | Under `MinPlayerBounty` |
| `TooManyActiveBounties` | Funder already has `MaxActiveBountiesPerFunder` open |
| `NoCoinBank` | No coin bank installed, so nothing can be escrowed |
| `NotEnoughCoins` | Funder does not have the coin, or the wallet refused (offline, save not ready) |
| `NoAuthority` | Not on the server |

### Claiming and anti-abuse

When a player kills someone with bounties, each bounty on the victim is checked in this order (`FDAInfamyLedger::CheckClaim`), before this kill is recorded so it does not count against itself:

| `EDABountyClaimBlock` | Rule |
| --- | --- |
| `NoHunter` | No player made the kill |
| `HunterIsTarget` | Suicide |
| `HunterIsFunder` | A funder cannot collect their own bounty |
| `Associated` | The association query says the hunter is associated with the target or the funder |
| `RepeatKills` | Hunter already killed this target `RepeatKillLimit` times inside `RepeatKillWindowSeconds` |
| `ClaimCooldown` | Hunter claimed on this target within `ClaimCooldownSeconds` |

| Field | Default |
| --- | --- |
| `RepeatKillWindowSeconds` | 600 s (10 min) |
| `RepeatKillLimit` | 1 (0 = no limit) |
| `ClaimCooldownSeconds` | 1800 s (30 min) |

An eligible kill takes every bounty it can. The hunter gets the escrow and minted rewards; with the first automatic bounty claimed in that kill, the target also forfeits `TargetForfeitBasisPoints` of their coins to the hunter. The victim's infamy is multiplied by `1 - ClaimInfamyReductionShare`, and their `BountyTier` is reset to the tier they are left at (if no system bounty remains), so a new automatic bounty needs a new climb. Blocked claims are logged with their reason.

### Self-defence

| Field | Default | Meaning |
| --- | --- | --- |
| `AggressionExpirySeconds` | 300 s | How long a fight remembers who started it, from the last hit. 0 turns self-defence off |

- **First hostile hit wins.** When a player lands a damage hit (shield hits included) on another player and the two have no live fight, a fight starts with the attacker as the aggressor (`FDAInfamyLedger::NoteHostileHit`). Hitting back only keeps the fight alive; it never changes who started it.
- **Expiry.** A fight stays live while hits keep landing. Once no hit has landed between the two for 300 s, it is forgotten; the next hit starts a new fight with whoever landed it as the aggressor.
- **Killing the aggressor** inside a live fight gives no infamy at all, in any zone, including the heartland's flat crime. It is logged as self-defence (`FDAKillResolution::bSelfDefence`).
- **A kill ends the fight.** After the death, the fight entry between the two is removed, so a defender who hunts the respawned aggressor later is judged as a new fight.
- **Bounties are unaffected:** an eligible hunter still claims bounties on an aggressor they kill.
- Hits come from `UDAAttributeSet::OnAnyDamageTakenNative`, a server-only static hook fired for every hit that dealt damage. The infamy subsystem keeps only hits in its own world (PIE runs several) and resolves both actors to player states with `UDAZoneRiskSubsystem::ResolvePlayerState`.
- Hostile acts that do not go through GAS damage (traps, a push off a ledge) can call `UDAInfamySubsystem::ReportHostileHit(Attacker, Defender)`.
- Live fights are a small array (`FDAInfamyLedger::Aggressions`) that the tick prunes.

### Guildmates, partymates and allies

Association is one yes/no question: "are these two players the same person or on the same side?" (`FDAPlayerAssociationQuery`). It is answered by:

| Source | Installed by | Rule |
| --- | --- | --- |
| Main provider | `UDAGuildSubsystem` (`SetAssociationProvider`) | `FDAGuildRoster::AreGuildmates(A, B)` |
| Extra provider "party" | `UDAPartySubsystem` (`SetExtraAssociationProvider`) | In the same party now, or were within `FDAPartyRules::AssociationGraceSeconds` (600 s) |

Two players count as associated when any source says so. Associated players earn no infamy for killing each other and cannot claim bounties on each other (or on bounties the other funded). This closes the "guildmate collects my bounty" and "leave the party, kill, regroup" exploits.

**Defending a guildmate is not self-defence.** Self-defence is tracked between the two players only. If someone attacks your guildmate or partymate and you kill the attacker, the normal gain rules apply to you. See [Known gaps](#known-gaps-and-open-work).

### Sanctioned war (sieges)

`UDAGuildSubsystem` also sets `SetSanctionedKillProvider`: a kill between members on opposite sides of a guild siege, during its window, at that spot, sets `FDAKillReport::bSanctionedWar`. Such a kill gives no infamy; bounties on the victim can still be claimed. See [Guild Territory and Sieges](Guild-Territory-and-Sieges).

### Power rating

The power gap comes from `FDAPowerRating` ([`DAPowerRating.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAPowerRating.h)), tuned by `FDAInfamyRules::PowerRating` (`FDAPowerRatingRules`), read at the moment of death, before anything drops. The code says "Every number is a proposal, not settled."

| Field | Default | Meaning |
| --- | --- | --- |
| `bIncludeCombatSkill` | true | Counts combat skill as well as gear. Off = gear only |
| `GearWeight` | 1.0 | Power per point of gear score |
| `SkillPowerAtMax` | 15 | Power a combat master adds on top of gear (about one and a half full kits of level 1 gear on the ten-slot layout) |
| `SkillCurveExponent` | 0.5 | Diminishing returns (clamp 0.1 to 1) |
| `SecondarySkillShare` | 0.1 | Share of each other combat skill's progress added to the best one |

```
gear score   = sum of EquippedEffectLevel over gear that grants stats
               (Tether gear counts only while it stands in for an empty regular slot)
fraction(s)  = (level - 1) / (MaxLevel - 1)          for each combat skill
skill frac   = clamp(best + SecondarySkillShare x (sum - best), 0, 1)
skill score  = SkillPowerAtMax x skill frac ^ SkillCurveExponent   (0 if bIncludeCombatSkill is off)
power        = gear score x GearWeight + skill score               (never negative or non-finite)
```

Non-combat skills, and skills the catalog does not know, never count. Why: rated by gear alone, a veteran in cheap gear scored as weak and could prey on newcomers without the gap penalty. The square-root curve keeps veterans close to each other (level 90 vs 60 in the same gear is about 1.12x, under `MinRelativeGap`) while a veteran and a newcomer stay far apart (level 80 vs 1 in ten level 1 items is 23.4 vs 10, past `FullRelativeGap`).

`FDAPowerRatingRules::Validate` refuses a negative or non-finite weight, an exponent outside 0.1..1, a secondary share outside 0..1, and rules that rate everyone 0.

The same power code is used by skills to rate how much hitting a player teaches (`FDAPowerRating::PlayerChallenge`, with `bRatePlayerTargetsBySkill` and `PlayerChallengePerGearPoint` in [`DASkillTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Skills/DASkillTypes.h)). See [Skills and Progression](Skills-and-Progression).

### Rules validation

`FDAInfamyRules::Validate` (run at load, and by the asset's editor validator) refuses:

- thresholds not above 0 and rising (Wanted < Notorious < Infamous),
- `InfamousThreshold` above `MaxInfamy`,
- `BountyClearInfamy` at or above `WantedThreshold` (bounties would be withdrawn as soon as posted),
- `FullRelativeGap` below `MinRelativeGap`,
- negative or non-finite `AggressionExpirySeconds`,
- invalid `PowerRating`.

Invalid rules log an error and the built-in defaults are used instead.

---

## How it works

### Pieces

| Piece | File | Job |
| --- | --- | --- |
| `FDAPlayerKey` | [`Infamy/DAInfamyTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamyTypes.h) | Stable player identity from the unique net ID. Falls back to `Session:<PlayerId>` (not stable) when there is none, for example offline PIE. Never built from client input |
| `EDAInfamyTier`, `FDAInfamyZoneRules`, `FDAInfamyRules`, `UDAInfamyRulesAsset` | same | Tiers and tuning |
| `FDAPvPSeasonModifiers`, `UDAPvPSeasonRule` | same | Season numbers the infamy rules read (see [Seasonal PvP Rules](Seasonal-PvP-Rules)) |
| `FDAInfamyRecord` | same | One player's infamy, decay delay, bounty tier, recent victims |
| `FDABounty`, `FDABountyBoard`, `EDABountySource`, `EDABountyClaimBlock`, `EDAPostBountyResult`, `EDABountyCoinReason`, `IDABountyCoinBank` | [`Infamy/DABountyBoard.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DABountyBoard.h) | Open bounties and the coin interface |
| `FDAKillReport`, `FDABountyClaim`, `FDABlockedClaim`, `FDAKillResolution`, `FDAInfamyLedger` | [`Infamy/DAInfamyLedger.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamyLedger.h) | Pure rules and state |
| `FDABountyPayouts`, `FDAOwedBountyPayment`, `FDABountyClaimPayout` | [`Infamy/DABountyPayouts.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DABountyPayouts.h) | Every bounty coin movement, as plain data |
| `FDABountyListing`, `FDABountyTargetSummary`, `DABountyListing::Summarize` | [`Infamy/DABountyListing.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DABountyListing.h) | The board as a client sees it |
| `UDAInfamySubsystem` | [`Infamy/DAInfamySubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamySubsystem.h) | World subsystem (server): feeds deaths, hits and time to the ledger, moves coin, updates nameplates, saves |
| `UDAInfamyComponent` | [`Infamy/DAInfamyComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamyComponent.h) | On `ADAPlayerState`; replicates tier and bounty flag; bounty board requests |
| `FDAPowerRatingRules`, `FDAPowerRating` | [`Infamy/DAPowerRating.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAPowerRating.h) | Power rating |
| `FDAWalletBountyBank` | [`Economy/DAWalletBountyBank.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Economy/DAWalletBountyBank.h) | `IDABountyCoinBank` on players' wallets |
| `DAInfamyPersistence` | [`Persistence/DAInfamyPersistence.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Persistence/DAInfamyPersistence.h) | The `DAInfamy` world save section |
| `UDAUIBountyPanel` | [`DAUI/Public/DAUIBountyPanel.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIBountyPanel.h) | The Bounties panel |

### Kill flow

```mermaid
flowchart TD
    A[UDAZoneRiskSubsystem::HandlePlayerDeath] -->|OnPlayerDiedNative| B[UDAInfamySubsystem::HandlePlayerDied]
    B --> C{Killer is a player?}
    C -- no --> Z[Nothing changes; bounties stay up]
    C -- yes --> D[Build FDAKillReport: keys, zone tier, powers, time, sanctioned war?]
    D --> E[FDAInfamyLedger::ResolveKill]
    E --> E1[1. Check and claim bounties on victim; cut victim infamy]
    E1 --> E2[Record the kill for repeat-kill rule]
    E2 --> E3[2. Self-defence? End the fight]
    E3 --> E4[3. Infamy for killer unless self-defence, war, associated, outlaw victim]
    E4 --> E5[4. Post or raise automatic bounty if tier climbed past BountyTier]
    E5 --> F[FDABountyPayouts::PayClaims through the coin bank]
    F --> G[Log, broadcast OnBountyClaimed / OnBountyPosted / OnInfamyTierChanged]
    G --> H[Refresh both nameplates on UDAInfamyComponent]
```

Step by step (`UDAInfamySubsystem::HandlePlayerDied`):

1. Ignore unless the victim exists, the world exists and this is the server.
2. Build `FDAKillReport` from the death event: victim and killer keys, zone tier, `bHasPowerGap`, both powers, world time.
3. No killer: return. "Creatures, falls and suicides: no infamy, and bounties stay up for a hunter."
4. Ask the sanctioned-kill provider (sieges) whether this kill was part of a war.
5. Run `FDAInfamyLedger::ResolveKill` with the rules, the season and the combined association query.
6. Pay the claims with `FDABountyPayouts::PayClaims`; anything a wallet refuses is kept owed.
7. Log every claim (`Bounty <id> on <target> claimed by <hunter> for <n> coins`), every blocked claim with its reason, self-defence, infamy gained (`Infamy: <killer> +<gain> (now <total>) for killing <victim> in <tier> zone, power <k> vs <v>`) and any posted or raised bounty.
8. Broadcast `OnBountyClaimedNative`, `OnBountyPostedNative`, `OnInfamyTierChangedNative` as they apply.
9. Refresh both players' nameplates.

### The tick

Every `TickIntervalSeconds` (5 s, minimum 0.5) on the server (`UDAInfamySubsystem::TickInfamy`):

1. Elapsed time since the last tick, clamped to 0..60 s ("so a long hitch or a paused world doesn't wipe infamy in one step").
2. Decay: `AdvanceTime` for online players (or every record if `bDecayWhileOffline`). Tier changes broadcast `OnInfamyTierChangedNative`.
3. `Expire`: removes player bounties past `ExpiresAt` (logged), and forgets kills older than the repeat-kill window, claims older than the claim cooldown and fights quiet past `AggressionExpirySeconds`.
4. `RefundExpired`: escrow back to funders (or kept owed).
5. `PayOwed`: retries every owed payment.
6. Refreshes every online player's nameplate.

### Startup

- `Initialize`: depends on `UDAZoneRiskSubsystem`. Loads `RulesAsset` (falls back to built-in rules with a warning), validates the rules (falls back with an error), installs `FDAWalletBountyBank` on server worlds, loads `SeasonRule` (falls back to neutral).
- `OnWorldBeginPlay` (server only): binds to `OnPlayerDiedNative`; if `bInstallGearScorePowerRating` is on, installs the power rating on the zone subsystem (it reads the current rules each time, so a rules change applies to the next death); binds to `UDAAttributeSet::OnAnyDamageTakenNative`; registers the `DAInfamy` world section with persistence (even if saving is off); starts the tick timer; logs `Infamy: active, season '<id>'`.
- `Deinitialize`: clears the timer, unbinds both hooks, drops the coin bank, every provider and every delegate.

### Coins: `IDABountyCoinBank` and `FDABountyPayouts`

The infamy system never touches a wallet directly. It talks to:

```cpp
class IDABountyCoinBank
{
    virtual int64 GetCoins(const FDAPlayerKey& Player) const = 0;
    virtual bool TakeCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) = 0; // all or nothing
    virtual bool GiveCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) = 0; // false = kept owed
};
```

`EDABountyCoinReason` tells the economy which movement is a faucet and which a transfer:

| Reason | Movement |
| --- | --- |
| `PlayerBountyEscrow` | Funder to board, when a player bounty goes up |
| `PlayerBountyRefund` | Board to funder, when a player bounty expires |
| `BountyRewardEscrow` | Board to hunter, escrow of a player bounty |
| `BountyRewardMinted` | New coins to hunter, reward of an automatic bounty (the one faucet) |
| `TargetForfeit` | Target to hunter, share of the target's coins with an automatic bounty |

`FDABountyPayouts` ([`DABountyPayouts.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Infamy/DABountyPayouts.cpp)) does every movement:

- **Post** (`PostPlayerBounty`): check the ledger's rules; refuse with `NoCoinBank` if there is no bank; take the coin from the funder (refuse with `NotEnoughCoins` if that fails); only then add the bounty. If the board refuses after the coin left, it goes straight back (or is kept owed).
- **Claim** (`PayClaims`): per claim, pay the escrow, then the minted reward. With the first system bounty in the kill, compute `ApplyBasisPoints(victim coins, TargetForfeitBasisPoints)` (rounded down, overflow-safe), **take it from the victim first**, and only if that worked give it to the hunter.
- **Expiry** (`RefundExpired`): pay escrow back to each funder.
- **Owed** (`Pay`, `PayOwed`): any payment the bank refuses goes into `Owed` and is retried every tick and whenever a bank is set.

No coin is created or destroyed there except the minted reward. Every coin taken from a player is either on the board (escrow), in a wallet, or in `Owed`, and `Owed` is saved.

### The wallet adapter (`FDAWalletBountyBank`)

- Looks up the connected `ADAPlayerState` for a key and uses its `UDAWalletComponent` (`RemoveCoins` / `AddCoins`, both all or nothing; `AddCoins` refuses past the purse cap).
- A player who is not connected has no wallet: `GiveCoins` returns false and the payment stays owed.
- A connected player whose save is not loaded or not written (still loading, the load failed, a second login with the same ID, or a session-only key while saving runs) is treated as not connected too, via `UDAPersistenceSubsystem::IsPlayerReadyToTrade`. Otherwise coin could move between a wallet that will not be saved and the board, which is saved, and a restart would duplicate or lose it.
- A second constructor takes any lookup function, for tests.

The same file has `FDAWalletGuildBank` for guild treasuries (see [Guild Territory and Sieges](Guild-Territory-and-Sieges)).

### Hooks for other systems

| Hook | Kind | Used by |
| --- | --- | --- |
| `SetCoinBank(TSharedPtr<IDABountyCoinBank>)` | C++, server | Installed automatically with `FDAWalletBountyBank`; pays anything owed right away |
| `SetAssociationProvider` | C++, server | Guild subsystem (guildmates) |
| `SetExtraAssociationProvider(Name, Query)` | C++, server | Party subsystem (source name for parties); empty query removes it |
| `SetSanctionedKillProvider` | C++, server | Guild subsystem (sieges) |
| `SetSeasonRule(const UDAPvPSeasonRule*)` | Blueprint, authority only | Season subsystem switches it on the calendar; null = neutral |
| `ReportHostileHit(Attacker, Defender)` | C++, server | Any non-GAS hostile act |
| `OnBountyClaimedNative(Claim, TotalCoinsPaid)` | C++ multicast | Living Chronicle recorder (`UDAChronicleRecorder`) |
| `OnBountyPostedNative(Bounty)` | C++ multicast | Free for rumour, UI and logs |
| `OnInfamyTierChangedNative(Player, Old, New)` | C++ multicast | Free for rumour, UI and logs |

Read functions (Blueprint callable, authority only): `GetInfamy(Player)`, `GetInfamyTier(Player)`, `GetBountiesOn(Player)`. C++: `GetRules()`, `GetSeasonModifiers()`, `GetLedger()`, `GetPayouts()`, `GetOwedCoins(Key)`.

---

## Server authority and replication

| What | Where | Who sees it |
| --- | --- | --- |
| Raw infamy, records, bounty amounts, funders, anti-abuse history, owed payments | Server only | Nobody (admins via `da infamy`) |
| `UDAInfamyComponent::Tier` (`EDAInfamyTier`) | Written only by `UDAInfamySubsystem` via `SetServerState` | Everyone (`ReplicatedUsing = OnRep_Nameplate`); replicates only on change |
| `UDAInfamyComponent::bHasBounty` | same | Everyone |
| Bounty board rows | Built on request | The requesting owner only |

`OnNameplateChanged(Tier, bHasBounty)` fires on every machine when either changes; UI and nameplates bind to it.

Client requests on `UDAInfamyComponent` (on the player state):

| Client call | RPC | Server checks | Answer |
| --- | --- | --- | --- |
| `RequestBountyBoard()` | `ServerRequestBountyBoard` (Server, Reliable) | Rate limit (0.5 s between requests) | `ClientBountyBoard(Listings)` (Client, Reliable) fires `OnBountyBoard` |
| `RequestPostBounty(Target, Coins)` | `ServerPostBounty` (Server, Reliable) | Rate limit (0.5 s; spam is dropped silently with a verbose log); target must be an `ADAPlayerState`; coins in 1..10^15; then `UDAInfamySubsystem::PostPlayerBounty` re-checks minimum, cap and funds | `ClientBountyPostResult(Result)` fires `OnBountyPostResult`; on success the board is sent again |

The RPC carries intent only: who and how much. The funder is always the requesting player state; keys are built on the server.

Board rows (`DABountyListing::Summarize`): one row per **online** target with bounties, summed (escrow plus minted), with the number of bounties, whether the row is the viewer, and whether the viewer funded one of them. Funders are never named. A player sees the total on their own head ("knowing there is a price on you is part of the pressure"). Rows are sorted by reward, highest first (ties by key for a stable order), and capped at `DABountyListing::MaxRows = 50`. Keys are never sent; rows carry the target's `APlayerState`.

---

## Data assets, settings and content

### Config

`UDAInfamySubsystem` is `UCLASS(Config = Game)`:

```ini
[/Script/DAGameplay.DAInfamySubsystem]
RulesAsset=/Game/DarkAge/Infamy/DA_InfamyRules.DA_InfamyRules
SeasonRule=/Game/DarkAge/Infamy/Seasons/DA_Season_S1.DA_Season_S1
TickIntervalSeconds=5
bInstallGearScorePowerRating=True
```

| Key | Default | Meaning |
| --- | --- | --- |
| `RulesAsset` | unset | `UDAInfamyRulesAsset`; unset uses built-in rules |
| `SeasonRule` | unset | `UDAPvPSeasonRule`; unset = neutral. The season calendar overrides it while a season is active |
| `TickIntervalSeconds` | 5 | Decay, expiry, owed payments and nameplate pass |
| `bInstallGearScorePowerRating` | true | Installs gear-plus-skill power rating on the zone subsystem. The name is kept from the gear-only version so old config still applies |

The repo's `Config/*.ini` does not set this section on master, so the code defaults apply. `AggressionExpirySeconds` and every other rule live on the rules asset, not in config.

### Data assets

| Class | Holds |
| --- | --- |
| `UDAInfamyRulesAsset` | `FDAInfamyRules Rules` (shown inline). Editor validation runs `FDAInfamyRules::Validate` |
| `UDAPvPSeasonRule` | `FDAPvPSeasonModifiers Modifiers` plus season loot and damage modifiers |

### Season modifiers that infamy reads

`FDAPvPSeasonModifiers` (neutral defaults change nothing):

| Field | Default | Effect |
| --- | --- | --- |
| `SeasonId`, `DisplayName`, `Description` | empty | Names |
| `InfamyGainMultiplier` | 1 | Scales all infamy gained |
| `SafeZoneGapMultiplier`, `PartialZoneGapMultiplier`, `FullZoneGapMultiplier` | 1 | Scale the gap part per tier |
| `SafeZoneFlatBonus`, `PartialZoneFlatBonus`, `FullZoneFlatBonus` | 0 | Extra flat infamy per kill per tier |
| `DecayMultiplier` | 1 | Scales decay; 0 = no decay this season |
| `BountyRewardMultiplier` | 1 | Scales minted rewards (player bounties pay what was put in) |
| `RuleTags` | empty | Free-form tags for other systems |

The six example season rules and their numbers are on [Seasonal PvP Rules](Seasonal-PvP-Rules).

### UI

`UDAUIBountyPanel` (DAUI module), opened with the Bounties hotkey (`EDAUIHotkey::Bounties`, default **J**):

- shows your own standing (tier text, red when a bounty is on you),
- lists online players with bounties and their totals,
- asks the server for the board when shown and every 5 s while open (`BoardRefreshInterval`),
- has a target picker, an amount box and a Place button that calls `RequestPostBounty`.

---

## Saving

`DAInfamyPersistence` saves the ledger and owed payments as the world section **`DAInfamy`** (`SectionVersion = 1`), registered by `UDAInfamySubsystem` with `UDAPersistenceSubsystem::RegisterWorldSection`. It goes into the same atomic world checkpoint as the online players' wallets, so a coin that left a funder for the board is saved on exactly one side of that move. See [Server Persistence](Server-Persistence).

| Saved | Not saved |
| --- | --- |
| Every infamy record (infamy, decay delay, bounty tier, recent victims) | Live fights for self-defence (a restart disconnects everyone, so those fights are over) |
| The bounty board, in board order, with `NextBountyId` | |
| Recent kills and claims (anti-abuse) | |
| Owed payments | |

- **Times:** world time restarts at zero with every server start, so bounty times and history are saved relative to the moment of saving and rebased at load. A bounty with 2 days left still has 2 days left; one already past due is refunded on the first tick.
- **Deterministic:** the same data gives the same bytes.
- **Checks on load:** keys, ids below `NextBountyId`, one automatic bounty per target, escrow only on player bounties, no negative or non-finite numbers, no coin total that overflows, list lengths at most `MaxEntries` (1,000,000). A section that fails any check is refused whole; the persistence layer keeps the original bytes so nothing is lost.
- **Late load:** if a bounty was posted before the save arrived, its escrow is refunded to its funder (logged as a warning) and the save wins. Owed payments from the live state carry over.
- After a load, owed payments are paid at once if a bank is set. The load logs `Infamy: restored N records, N bounties and N owed payments (N coins held)`.

`DAInfamyPersistence::CoinsHeld(Ledger, Payouts)` (board escrow plus owed) is what a save must carry for coin to be conserved.

---

## Console and admin commands

See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

| Command | Arguments | What it does | Role |
| --- | --- | --- | --- |
| `da infamy` | none | Shows your infamy value and tier | Developer, developer builds only |
| `da infamy` | `<value> [player]` | Sets a player's infamy (0 to 1,000,000; 0 clears the record) through `UDAInfamySubsystem::DevSetInfamy`, which also restarts the decay delay and refreshes the nameplate | Developer, developer builds only |

`DevSetInfamy` exists only outside Shipping builds and logs a warning. There is no admin command to list or edit bounties on master; the board is visible in the Bounties panel.

---

## Tests

Filter `DA.Gameplay.Infamy` (plus the related prefixes below). Run with the whole-suite filter `DA.` (with the dot); see [Build and Test Guide](Build-and-Test-Guide).

[`DAInfamyTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAInfamyTests.cpp):

| Test | Covers |
| --- | --- |
| `DA.Gameplay.Infamy.Gain.ScalesWithPowerGapPastTheLine` | No gain under the line; linear to x3 |
| `DA.Gameplay.Infamy.Gain.ScalesByZoneTier` | Safe x2 plus flat 60, Partial x1, Full 0 |
| `DA.Gameplay.Infamy.Gain.NoneForOutlawsAltsOrSuicide` | Wanted victims, associated players, suicide |
| `DA.Gameplay.Infamy.Gain.SeasonRuleModifiesGain` | Season multipliers and flat bonuses |
| `DA.Gameplay.Infamy.Gain.ClampedToMaxInfamy` | Cap |
| `DA.Gameplay.Infamy.Rules.TiersAndValidation` | Thresholds and `Validate` |
| `DA.Gameplay.Infamy.Decay.WaitsThenDrainsAndForgets` | Delay, drain, record removed |
| `DA.Gameplay.Infamy.Decay.NewGainRestartsDelay` | Delay reset |
| `DA.Gameplay.Infamy.Bounty.PostedAtThresholdsAndRaised` | Automatic bounties per crossing |
| `DA.Gameplay.Infamy.Bounty.OneVictimFarmMintsLess` | Distinct-victim scaling |
| `DA.Gameplay.Infamy.Bounty.BoardNeverLowersSystemBounty` | Raise only |
| `DA.Gameplay.Infamy.Claim.EligibleHunterClaimsAndCutsInfamy` | Claim and infamy cut |
| `DA.Gameplay.Infamy.Claim.FunderAndTargetCannotClaim` | `HunterIsFunder`, `HunterIsTarget` |
| `DA.Gameplay.Infamy.Claim.AltsAndGuildmatesCannotClaim` | `Associated` |
| `DA.Gameplay.Infamy.Claim.RepeatKillsInWindowCannotClaim` | `RepeatKills` |
| `DA.Gameplay.Infamy.Claim.CooldownStopsBountyTrading` | `ClaimCooldown` |
| `DA.Gameplay.Infamy.SelfDefence.WeakerAttackerWhoLosesGivesNoInfamy` | Self-defence |
| `DA.Gameplay.Infamy.SelfDefence.FightExpiresWhenQuiet` | 300 s expiry |
| `DA.Gameplay.Infamy.SelfDefence.KillEndsTheFight` | Fight removed on death |
| `DA.Gameplay.Infamy.SanctionedWar.SiegeKillsGiveNoInfamyButClaimBounties` | Sieges |
| `DA.Gameplay.Infamy.PlayerBounty.ValidationAndExpiry` | Post checks and 7-day expiry |

Other files:

| Prefix | File | Covers |
| --- | --- | --- |
| `DA.Gameplay.Infamy.Payouts.*` | [`DABountyPayoutTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DABountyPayoutTests.cpp) | `PostEscrowsFromFunder`, `InsufficientFundsChangesNothing`, `ClaimPaysHunterFromEscrow`, `AutomaticBountyMintsAndTakesForfeit`, `ExpiryRefundsFunder`, `RefusedPaymentsStayOwed`, `ForfeitShareNeverOverflows`; coins conserved throughout |
| `DA.Gameplay.Infamy.WalletBank.*` | `DAWalletBountyBankTests.cpp` | `GiveAndTake`, `AllOrNothing`, `OfflinePlayersStayOwed` |
| `DA.Gameplay.Infamy.Power.GearScoreCountsStatActiveGear` | `DAPowerRatingTests.cpp` | Gear score with the Tether rule |
| `DA.Gameplay.Infamy.Power.Skill.*` | `DAPowerRatingSkillTests.cpp` | `CountsCombatSkillsOnly`, `DiminishingReturns`, `OffMeansGearOnly`, `RulesValidate`, `VeteranInCheapGearIsNotWeak`, `VeteransStayPeers`, `ZoneAndSeasonStillApply`, `VeteranMayStillDefendThemselves` |
| `DA.Gameplay.Skills.PvP.*` | `DAPowerRatingSkillTests.cpp` | `ChallengeFollowsTargetSkill`, `VeteransStillGainFromEachOther` |
| `DA.Gameplay.BountyListing.*` | `DABountyListingTests.cpp` | `SumsPerTargetAndShowsViewerTotal`, `OnlyOnlineTargetsAndRowCap` |
| `DA.Gameplay.Party.Infamy.*` | `DAPartyInfamyTests.cpp` | `NoInfamyBetweenMembers`, `NoBountyClaimsOnMembers` |
| `DA.Gameplay.Persistence.Infamy.*` | `DAInfamyPersistenceTests.cpp` | `RoundTripRebasesTimes`, `SameDataSameBytes`, `RefusesBadData`, `EscrowSurvivesRestartAndRefunds` |

---

## Known gaps and open work

- **Defending allies is not self-defence.** Killing someone who attacked your guildmate or partymate is judged as an ordinary kill. The association provider is the intended place to extend this.
- **No alt detection.** Association covers guildmates and partymates only. Nothing links two accounts of one person; account IDs from the online subsystem would plug in as another association source.
- **Rumour hook is free but unused.** `OnInfamyTierChangedNative` and `OnBountyPostedNative` have no listeners on master. NPC greetings ask the infamy subsystem for the tier on the server (`UDANpcAttentionComponent` calls `GetInfamyTier`; `FDANpcGreetingTuning`: `WaryFromTier = Wanted`, `FearfulFromTier = Notorious`), and the NPC simulation's `GetBeliefsAbout` is not yet wired to infamy.
- **Offline targets do not appear on the board.** Rows are built only for online targets; their bounties still exist and can be claimed.
- **No admin view of the board** and no admin way to cancel a bounty.
- **Numbers are placeholders** until playtests.
- Session keys (`Session:<PlayerId>`) are not stable across sessions; with no online subsystem, records do not follow a player between sessions.

---

## Related pages

- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot) (death event, power gap hook)
- [Seasonal PvP Rules](Seasonal-PvP-Rules) (season modifiers)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges) (guildmates, sanctioned war)
- [Parties and Chat](Parties-and-Chat) (party association, grace period)
- [Regional Markets and Coin](Regional-Markets-and-Coin) (wallets, coin)
- [Skills and Progression](Skills-and-Progression) (power rating, PvP training)
- [Living Chronicle](Living-Chronicle) (records claimed bounties)
- [Server Persistence](Server-Persistence)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
