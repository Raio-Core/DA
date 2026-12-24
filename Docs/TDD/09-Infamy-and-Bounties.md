# Infamy and Bounties

[← Zone Risk and Death Loot](08-Zone-Risk-and-Death-Loot.md) | [TDD Overview](00-Overview.md) | [Guild Territory and Sieges →](10-Guild-Territory-and-Sieges.md)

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
| `FDAPowerRating` | `Infamy/DAPowerRating.h` | Gear score plus combat skill, the power rating on death events |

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
5. Every damage hit between players is seen through `UDAAttributeSet::OnAnyDamageTakenNative` and noted in the
   ledger, so the server knows who started each fight (see Self-defence).
6. Every `TickIntervalSeconds` (5 s) the subsystem decays infamy of online players, expires player bounties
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
and victim are associated (alts, guildmates), when the victim started the fight (self-defence, below), or for a
suicide. Non-finite power values are ignored.

Default tuning (placeholders until playtests):

| Zone tier | Gap multiplier | Flat per kill | Meaning |
| --- | --- | --- | --- |
| Safe (heartland) | 2.0 | 60 | Preying counts double, and any kill is a crime |
| Partial (borderland) | 1.0 | 0 | Normal rate |
| Full (wilds) | 0.0 | 0 | Risk is expected; no infamy |

With base 40, a 25% gap gives 40, a 100% gap gives 120 (3x). Infamy is capped at `MaxInfamy` (1000).
Tiers: Wanted 100, Notorious 300, Infamous 600.

## Law: witnesses and towns

Outside towns, a kill that earned infamy counts only once word of it reaches the law. `FDAInfamyRules` holds every number
below (category Law), and `bRequireWitnesses=False` turns the waiting off.

- **Whose land.** `UDASettlementLawSubsystem` answers from the placed `ADASettlement` actors: inside a settlement's radius
  is its town; within `JurisdictionRadiusCm` (2.5 km) the nearest settlement gives the region and faction; beyond that it
  is no one's land.
- **Who saw.** The NPC simulation records the kill as a fact NPCs nearby witness. When `BelieversToReport` (2) or more
  of the region believe it, it counts at once. Fewer, and its infamy waits as an `FDAPendingCrime`. With no witness source
  running, every kill counts as seen.
- **Word gets out.** Each way gives a share of the held infamy: gossip reaching enough believers 100%, someone else
  looting the remains 75% (`DiscoveryReportShare`), the victim or their party or guild reporting it in a town of that
  region 50% (`VictimReportShare`, through `UDAInfamyComponent::RequestReportCrimes`). No screen calls that request yet.
- **Cold trail.** After `UnreportedCrimeExpirySeconds` (2 hours) an unreported crime is dropped and never counts.
- **Towns** always see. A kill there adds `TownFlatInfamyPerKill` (15) and is multiplied by 1.5, or by 2 on the
  settlement's market day (`MarketDayInterval` and `MarketDayOffset` on `ADASettlement`). `OnTownCrimeNative` sets the
  town's guards on the killer.
- **Renown and amnesty** build on this: `OnCrimeCommittedNative` says a crime happened and whether it is known, and
  `Pardon` forgives infamy for a paid fine. Player-funded bounties stay up. See [Renown](16-Renown.md).

Self-defence, sieges and hunting outlaws still leave no crime, seen or not. Pending crimes are saved with the ledger.

## Redemption: settling up with the local faction

Besides waiting it out or being hunted, an outlaw can settle infamy in a town, the way that town's faction does it
(`FactionRedemption` on `FDAInfamyRules`, category Redemption; factions not listed use `DefaultRedemption`, a fine):

- **The Hearthcrown** (`Faction_EmberCrown`) fines: `FineCoinsPerInfamy` (2) coins a point, destroyed (a coin sink).
- **The Barrow Clans** (`Faction_Wyrdkin`) take blood-price: `BloodPriceCoinsPerInfamy` (3) coins a point, split between
  the outlaw's recent victims (kept owed to any the wallet bank can't pay now, and saved).
- **The Order of the Ashen Bell** (`Faction_GreyCloister`) sets penance: `UDAInfamySubsystem::CreditPenanceLabour` clears
  `PenanceInfamyPerUnit` (10) a unit while the player stands in one of its towns. Nothing calls it yet: hauling salt or
  clearing Rootrot should, once those jobs exist.

**Own land only.** Each record keeps how much of its infamy was earned in each faction's land (`InfamyByLand`, from the
crime's jurisdiction; shares shrink in proportion with decay and claimed bounties). A faction settles only its own share:
a Hearthcrown fine never clears crimes done in Barrow land. Infamy from no one's land (and from saves older than version 3)
can be settled only on a server with no towns.

**Sentences** instead of paying, in any town whose faction has a path: **jail** (`JailSecondsPerInfamy`, 6 s a point, so
100 infamy is 10 minutes; counts only while inside a town of that land) or **hindered** (`HinderedSecondsPerInfamy`, 30 s a
point, 50 minutes for 100; counts anywhere, with max stamina x`HinderedMaxStaminaScale` 0.75 and stamina recovery
x`HinderedStaminaRegenScale` 0.5 through an infinite gameplay effect). Both cap at `MaxSentenceSeconds` (4 hours), count only
online time, are saved (version 3), and when served clear the land's share as it stood at the start. One at a time.
Serious crimes are served in **prison** instead of jail, and prisoners have things to do inside: see
[Justice: Crimes, Jail and Prison](26-Justice-Jail-and-Prison.md).

Clients ask through `UDAInfamyComponent::RequestRedemptionQuote` (path, coins to clear all, each sentence's length),
`RequestSettleInfamy(MaxCoins)` and `RequestServeSentence(Kind)`; the server checks the town, the path, the land and the
coins. Clearing withdraws the automatic bounty below the clear level, like decay; player-funded bounties stay up.
`UDAInfamySubsystem::IsLockedOutOf` says when a lockout faction (the Hearthcrown) shuts its gates (Notorious or
worse); no gate reads it yet. No screen calls the requests yet.

## Decay

Infamy waits `DecayDelaySeconds` (30 min) after the last gain, then drops `DecayPerHour` (20). Only online
time counts by default (`bDecayWhileOffline = false`), so logging out is not a way to wait it out. The delay is
stored as remaining decaying seconds, not as a timestamp, so it survives restarts once records are saved.
At zero the player is forgotten.

## Self-defence

The server remembers who started each fight between two players, so a weaker player who attacks first and loses
doesn't hand the winner infamy.

- **First hostile hit wins.** When a player lands a damage hit (shield hits included) on another player and the two
  have no live fight, a fight starts with the attacker as the aggressor. Hitting back never changes who started it.
- **Expiry.** A fight stays live while hits keep landing between the two. It is forgotten once no hit has landed for
  `AggressionExpirySeconds` (300 s). The next hit after that starts a new fight with whoever landed it as aggressor.
- **Killing the aggressor** inside a live fight gives no infamy at all, in any zone (the heartland's flat crime
  included). It is logged as self-defence.
- **A kill ends the fight.** After the death, the old first hit is gone, so a defender who hunts the respawned
  aggressor later is judged as a new fight.
- Bounties are unaffected: an eligible hunter still claims a bounty on an aggressor they kill.
- `AggressionExpirySeconds = 0` turns self-defence off.

Hits come from `UDAAttributeSet::OnAnyDamageTakenNative`, a server-only static hook fired for every hit that dealt
damage; the subsystem keeps only hits in its own world and resolves both actors to player states. Hostile acts that
don't go through GAS damage (traps, knock-offs) can call `UDAInfamySubsystem::ReportHostileHit`. Fights live in a
small array that the tick prunes; it can move to a map if profiling ever shows it in big battles.

Known limits: helping a guildmate doesn't count as self-defence (the aggression is between the two players only),
and a hit on a Wanted player starts a fight like any other, which doesn't matter because killing them gives no
infamy anyway.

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

`FDAWalletBountyBank` (`Economy/DAWalletBountyBank.h`) is that adapter. The infamy subsystem installs it on
server worlds. It finds the connected `ADAPlayerState` for a key and uses its wallet. A player who isn't
connected has no wallet, so `GiveCoins` returns false and the payment is kept owed and retried every tick.
A connected player whose save isn't loaded or isn't written (still loading, the load failed, a second login with
the same ID, or a session-only ID while saving runs) is treated as not connected too: posting is refused and
payments stay owed until they're properly back. Otherwise coin could move between a wallet that won't be saved
and the board, which is saved, and the next restart would duplicate or lose it.

Every coin movement goes through `FDABountyPayouts` (`Infamy/DABountyPayouts.h`), plain data the subsystem owns:

- **Post:** check the rules, take the coins from the funder, and only then put the bounty up.
- **Claim:** pay the hunter the escrow and any minted reward; with the first automatic bounty, take
  `TargetForfeitBasisPoints` of the victim's coins first and then pay them to the hunter.
- **Expiry:** refund the escrow to the funder.
- **Refused payments** (offline, purse full, no bank yet) go into `Owed` and are retried every tick.

No coin is created or lost there except the minted reward of an automatic bounty, which is the one faucet.

Until a bank is set, claimed rewards are recorded as owed (`GetOwedCoins`) and paid as soon as one is set.
Player-funded bounties can't be posted without a bank, because nothing could be escrowed.

## Saving

`DAInfamyPersistence` saves the ledger and the owed payments as the world section `DAInfamy`, registered by the
infamy subsystem with `UDAPersistenceSubsystem`. It goes into the same atomic world checkpoint as the online
players' wallets, so a coin that left a funder for the board is saved on exactly one side of that move.

- **Saved:** every infamy record, the bounty board in board order, recent kills and claims (anti-abuse), owed
  payments and, from version 2, pending crimes. Version 1 sections still load.
- **Not saved:** live fights for self-defence. A restart disconnects everyone, so those fights are over.
- **Times:** world time restarts at zero with every server start, so bounty times and history are saved relative
  to the moment of saving and rebased at load. A bounty with 2 days left still has 2 days left. One that was
  already past due is refunded on the first tick.
- **Checks on load:** keys, ids below `NextBountyId`, one automatic bounty per target, escrow only on player
  bounties, no negative or non-finite numbers, no coin total that overflows. A section that fails any check is
  refused whole, and the persistence layer keeps the original bytes so nothing is lost while someone fixes it.
- **Late load:** if a bounty was posted before the save arrived, its escrow is refunded to its funder and the save
  wins.

## Season rule

`UDAPvPSeasonRule` holds `FDAPvPSeasonModifiers`: a global gain multiplier, per-zone gap multipliers and flat
bonuses, a decay multiplier (0 = no decay this season), a bounty reward multiplier, and free-form `RuleTags` for
other systems. The active one comes from config and can be swapped at runtime with `SetSeasonRule`. Neutral
defaults change nothing.

The same asset now also carries loot and PvP damage numbers, and `UDASeasonSubsystem` switches it on a UTC season
calendar; see [14-Seasonal-PvP-Rules.md](14-Seasonal-PvP-Rules.md). Without a calendar, the `SeasonRule` below still applies.

```ini
[/Script/DAGameplay.DAInfamySubsystem]
RulesAsset=/Game/DarkAge/Infamy/DA_InfamyRules.DA_InfamyRules
SeasonRule=/Game/DarkAge/Infamy/Seasons/DA_Season_S1.DA_Season_S1
TickIntervalSeconds=5
bInstallGearScorePowerRating=True
```

`AggressionExpirySeconds` and every other rule live on the rules asset, not in config.

Neither asset is required; without them the built-in rules and a neutral season apply. Invalid rules
(thresholds out of order and the like) are rejected at load with an error, and the asset validator flags them
in the editor.

## Replication

`UDAInfamyComponent` replicates two properties to everyone: `EDAInfamyTier` and `bHasBounty`. Both change
rarely and only replicate when they change. Raw infamy, bounty amounts, funders and anti-abuse history never
leave the server. UI binds to `OnNameplateChanged`.

## Power rating

Power = gear score x `GearWeight` + combat skill, tuned by `FDAInfamyRules::PowerRating` (`FDAPowerRatingRules`)
and read at the moment of death, before anything drops.

- **Gear score** (`FDAPowerRating::GearScore`) sums `EquippedEffectLevel` over the gear that grants stats, using the
  same rule as gear stats (Tether gear counts only while it stands in for an empty regular slot).
- **Combat skill** (`CombatSkillFraction`, `SkillScore`): the best combat skill's progress (0 at level 1, 1 at its
  mastery level) plus `SecondarySkillShare` (0.1) of each other combat skill's progress, capped at 1. Only the best
  skill's own levels above mastery go past 1, in step with the damage they add and never reaching 1.2. Then
  `SkillPowerAtMax` (15) x fraction ^ `SkillCurveExponent` (0.5). Non-combat skills never count.

Why: rated by gear alone, a veteran in cheap gear scored as weak and could prey on newcomers without the gap
penalty. The square-root curve keeps veterans close to each other (level 90 vs 60 in the same gear is about 1.12x,
under `MinRelativeGap`) while a veteran and a newcomer stay far apart (level 80 vs 1 in ten level 1 items is 23.4
vs 10, past `FullRelativeGap`). Zone tiers, season modifiers, self-defence and sieges are unchanged: they act on
the gap exactly as before. `bIncludeCombatSkill=False` goes back to gear only. Anything else can replace the rating
with `UDAZoneRiskSubsystem::SetPowerRatingProvider` (set `bInstallGearScorePowerRating=False`).

## Hooks for later

- **Alt and guild detection:** `SetAssociationProvider`. Nothing detects alts yet; account IDs from the online
  subsystem and the guild system should plug in here.
- **NPC rumour:** `OnInfamyTierChangedNative` and `OnBountyPostedNative` are the events an NPC memory and rumour
  system can listen to, so NPCs near a crime hear of it and the news degrades as it spreads.
- **Defending allies:** extend self-defence so killing someone who attacked your guildmate or party counts too,
  once groups exist (use the association provider).

## Tests

`DA.Gameplay.Infamy.*` (20 tests in `Private/Tests/DAInfamyTests.cpp`, plain data) cover gain by gap and tier,
outlaws and associates, season modifiers, the cap, tier thresholds and validation, decay and its delay,
threshold bounties and raises, distinct-victim scaling, claims, funder and target blocks, associates, repeat
kills, the claim cooldown, self-defence (a weaker attacker who loses gives no infamy, fights expire when quiet,
a kill ends the fight), player bounty validation and expiry. `DA.Gameplay.Infamy.Power` covers the gear score; `DA.Gameplay.Infamy.Power.Skill.*`
(`DAPowerRatingSkillTests.cpp`) covers combat skill, diminishing returns, validation, the veteran in cheap gear,
veterans staying peers, zones and seasons, and self-defence.

`DA.Gameplay.Infamy.Payouts.*` (`DABountyPayoutTests.cpp`) run the coin flow against an in-memory bank: escrow on
post, insufficient funds changing nothing, claims paying the hunter, the minted reward and forfeit, refunds on
expiry, refused payments kept owed and paid exactly once, and that coins are conserved throughout.
`DA.Gameplay.Infamy.WalletBank.*` cover the wallet adapter. `DA.Gameplay.Infamy.Law.*` cover towns, pending crimes, report
shares, who may report and cold trails; `DA.Livelihoods.Settlements.Law.*` cover whose land a spot is and market days. `DA.Gameplay.Persistence.Infamy.*`
(`DAInfamyPersistenceTests.cpp`) cover the save: round trip with times rebased, the same bytes for the same
data, refusal of damaged or impossible data, and escrow surviving a restart and being refunded on time.
