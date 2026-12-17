# Infamy and Bounties

[← Zone Risk and Death Loot](08-Zone-Risk-and-Death-Loot.md) | [TDD Overview](00-Overview.md)

Preying on players who are meaningfully weaker earns **infamy**. Infamy rises through tiers (Wanted,
Notorious, Infamous); crossing one puts an **automatic bounty** on the player, and a hunter who kills them
claims it. Players can also **fund bounties** with their own coins. One **seasonal PvP rule** tunes it all.
Everything runs on the server; clients see only each player's tier and whether a bounty is on them.

## Pieces

| Piece | Where | Job |
| --- | --- | --- |
| `FDAPlayerKey` | `Infamy/DAInfamyTypes.h` | Stable player identity (unique net ID) for all server records |
| `EDAInfamyTier`, `FDAInfamyRules`, `UDAInfamyRulesAsset` | `Infamy/DAInfamyTypes.h` | Tiers and all tuning, as a data asset |
| `FDAPvPSeasonModifiers`, `UDAPvPSeasonRule` | `Infamy/DAInfamyTypes.h` | The current season's rule as numbers the infamy rules read |
| `FDABountyBoard`, `FDABounty`, `IDABountyCoinBank` | `Infamy/DABountyBoard.h` | Open bounties, and the interface coins move through |
| `FDAInfamyLedger` | `Infamy/DAInfamyLedger.h` | Pure rules and state: gain, decay, posting, claims, anti-abuse |
| `UDAInfamySubsystem` | `Infamy/DAInfamySubsystem.h` | World subsystem (server): feeds deaths and time to the ledger, moves coins, updates nameplates |
| `UDAInfamyComponent` | `Infamy/DAInfamyComponent.h` | On `ADAPlayerState`; replicates tier and bounty flag to everyone |
| `FDAPowerRating` | `Infamy/DAPowerRating.h` | Gear score used as the power rating on death events |

All the rules live in `FDAInfamyLedger`, which touches no world, actor or coin, so every rule is covered by
automation tests that run in a second (`DA.Gameplay.Infamy`).

## Flow

1. `UDAZoneRiskSubsystem::HandlePlayerDeath` fires `OnPlayerDiedNative` with killer, victim, zone tier and power
   gap (PR 14). `UDAInfamySubsystem` binds to it on world begin play, server only.
2. On begin play the infamy subsystem also installs a power rating on the zone subsystem
   (`bInstallGearScorePowerRating`, on by default), so death events carry `bHasPowerGap = true`.
3. Each player kill becomes an `FDAKillReport` and goes through `FDAInfamyLedger::ResolveKill`:
   claims on the victim first, then infamy for the killer, then the killer's automatic bounty if they crossed a tier.
4. The subsystem carries out the coin movements the result asks for, logs everything and updates both
   players' `UDAInfamyComponent`.
5. Every `TickIntervalSeconds` (5 s) the subsystem decays infamy of online players, expires player bounties
   (refunding funders), retries owed payments and refreshes nameplates.

Deaths with no player killer (creatures, falls, suicide) change nothing: no infamy, and bounties stay up.

## Infamy gain

```
relative gap = (killer power - victim power) / max(victim power, MinVictimPowerForRatio)
counts       = gap >= MinAbsoluteGap and relative gap >= MinRelativeGap
gap part     = BaseInfamyPerKill x lerp(1, MaxGapMultiplier, t) x zone.GapGainMultiplier x season zone multiplier
               (t goes 0 -> 1 as the relative gap goes MinRelativeGap -> FullRelativeGap)
gain         = (gap part + zone.FlatInfamyPerKill + season zone flat bonus) x season.InfamyGainMultiplier
```

No gain at all when the victim was already Wanted or worse (hunting outlaws is never a crime), when killer
and victim are associated (alts, guildmates), or for a suicide. Non-finite power values are ignored.

Default tuning (placeholders until playtests):

| Zone tier | Gap multiplier | Flat per kill | Meaning |
| --- | --- | --- | --- |
| Safe (heartland) | 2.0 | 60 | Preying counts double, and any kill is a crime |
| Partial (borderland) | 1.0 | 0 | Normal rate |
| Full (wilds) | 0.0 | 0 | Risk is expected; no infamy |

With base 40, a 25% gap gives 40, a 100% gap gives 120 (3x). Infamy is capped at `MaxInfamy` (1000).
Tiers: Wanted 100, Notorious 300, Infamous 600.

## Decay

Infamy waits `DecayDelaySeconds` (30 min) after the last gain, then drops `DecayPerHour` (20). Only online
time counts by default (`bDecayWhileOffline = false`), so logging out is not a way to wait it out. The delay is
stored as remaining decaying seconds, not as a timestamp, so it survives restarts once records are saved.
At zero the player is forgotten.

## Bounties

**Automatic.** When a kill lifts the killer into a tier above the one their last automatic bounty was posted
for, the server posts (or raises) their single system bounty. Its reward is minted on claim:
Wanted 50, Notorious 150, Infamous 400 coins, scaled by the season's `BountyRewardMultiplier` and by
`distinct recent victims / DistinctVictimsForFullReward` (3). Infamy pumped on one alt therefore mints only a
third. The bounty is withdrawn when infamy decays below `BountyClearInfamy` (50).

**Player-funded.** `UDAInfamySubsystem::PostPlayerBounty(Funder, Target, Coins)` checks the rules (not on
yourself, at least `MinPlayerBounty`, at most `MaxActiveBountiesPerFunder` open), then takes the coins from the
funder through the coin bank, and only then puts the bounty up. Unclaimed bounties expire after 7 days and the
escrow goes back to the funder. There is no client RPC yet: the bounty board UI will add a validated server RPC
that calls this.

**Claiming.** When a player kills someone with bounties on them, each bounty is checked:

| Block | Rule |
| --- | --- |
| `NoHunter` | No player made the kill |
| `HunterIsTarget` | Suicide |
| `HunterIsFunder` | You can't collect your own bounty |
| `Associated` | The association check says the hunter is the target's or funder's alt or guildmate |
| `RepeatKills` | The hunter already killed this target `RepeatKillLimit` (1) times in the last `RepeatKillWindowSeconds` (10 min) |
| `ClaimCooldown` | The hunter claimed on this target in the last `ClaimCooldownSeconds` (30 min) |

An eligible kill takes every bounty it can. The hunter gets player escrow and minted rewards, and when an
automatic bounty was claimed, also `TargetForfeitBasisPoints` (10%) of the target's coins. The target's infamy
is cut by `ClaimInfamyReductionShare` (half), and a new automatic bounty needs a new climb past the tier they
are left at. Blocked claims are logged with their reason.

## Coins: plugging in the regional markets

Coins live on the regional-markets stack (PR 13: `FDACoinPurse` in `UDAWalletComponent` on the player state),
not on this branch. The infamy system only talks to `IDABountyCoinBank`:

```cpp
class IDABountyCoinBank
{
    virtual int64 GetCoins(const FDAPlayerKey& Player) const = 0;
    virtual bool TakeCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) = 0; // all or nothing
    virtual bool GiveCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) = 0; // online or offline
};
```

Once both stacks are merged, a small adapter (about 40 lines, in DAGameplay next to the wallet) does it:

1. Find the online `ADAPlayerState` whose `FDAPlayerKey::FromPlayerState` matches, and use its wallet
   component's server-only add and remove calls.
2. For an offline player (a refund or a reward owed after logout), `GiveCoins` either writes through the server
   persistence branch's store, or returns false; the infamy subsystem then keeps the amount owed and retries
   every tick.
3. Treat `BountyRewardMinted` as a faucet and `TargetForfeit` as a transfer in economy logs.
4. Register it in the game mode or a game instance subsystem on the server:
   `UDAInfamySubsystem::Get(this)->SetCoinBank(MakeShared<FDAWalletBountyBank>(GetWorld()));`

Until a bank is set, claimed rewards are recorded as owed (`GetOwedCoins`) and paid as soon as one is set.
Player-funded bounties can't be posted without a bank, because nothing could be escrowed.

## Season rule

`UDAPvPSeasonRule` holds `FDAPvPSeasonModifiers`: a global gain multiplier, per-zone gap multipliers and flat
bonuses, a decay multiplier (0 = no decay this season), a bounty reward multiplier, and free-form `RuleTags` for
other systems. The active one comes from config and can be swapped at runtime with `SetSeasonRule`. Neutral
defaults change nothing.

```ini
[/Script/DAGameplay.DAInfamySubsystem]
RulesAsset=/Game/DarkAge/Infamy/DA_InfamyRules.DA_InfamyRules
SeasonRule=/Game/DarkAge/Infamy/Seasons/DA_Season_S1.DA_Season_S1
TickIntervalSeconds=5
bInstallGearScorePowerRating=True
```

Neither asset is required; without them the built-in rules and a neutral season apply. Invalid rules
(thresholds out of order and the like) are rejected at load with an error, and the asset validator flags them
in the editor.

## Replication

`UDAInfamyComponent` replicates two properties to everyone: `EDAInfamyTier` and `bHasBounty`. Both change
rarely and only replicate when they change. Raw infamy, bounty amounts, funders and anti-abuse history never
leave the server. UI binds to `OnNameplateChanged`.

## Power rating

`FDAPowerRating::GearScore` sums `EquippedEffectLevel` over the gear that grants stats, using the same rule as
gear stats (Tether gear counts only while it stands in for an empty regular slot). It is a first rating:
classless skill totals should be added once progression exists. Anything else can replace it with
`UDAZoneRiskSubsystem::SetPowerRatingProvider` (set `bInstallGearScorePowerRating=False`).

## Hooks for later

- **Alt and guild detection:** `SetAssociationProvider`. Nothing detects alts yet; account IDs from the online
  subsystem and the guild system should plug in here.
- **NPC rumour:** `OnInfamyTierChangedNative` and `OnBountyPostedNative` are the events an NPC memory and rumour
  system can listen to, so NPCs near a crime hear of it and the news degrades as it spreads.
- **Persistence:** `GetLedger()` is plain data. Save records, the board (escrow is real coin) and owed
  payments. Bounty expiry and anti-abuse history use world time; save remaining seconds, not absolute times.
- **Self-defence:** there is no combat flagging yet, so a weaker player who attacks first and loses still gives
  the stronger player infamy. Add an aggressor check to `FDAKillReport` when flagging exists.

## Tests

`DA.Gameplay.Infamy.*` (17 tests in `Private/Tests/DAInfamyTests.cpp`, plain data) cover gain by gap and tier,
outlaws and associates, season modifiers, the cap, tier thresholds and validation, decay and its delay,
threshold bounties and raises, distinct-victim scaling, claims, funder and target blocks, associates, repeat
kills, the claim cooldown, player bounty validation and expiry. `DA.Gameplay.Infamy.Power` covers the gear score.
