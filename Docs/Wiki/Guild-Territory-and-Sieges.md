# Guild Territory and Sieges

Players form **guilds** with ranks and a shared treasury. A guild can **claim territory** in the contested zones, pay daily upkeep to keep it, and choose a weekly **siege window**. Another guild can **declare a siege**, which starts at the defender's first window at least a day away. During the two-hour window the attackers must take every **siege objective** and hold them all at once for a minute to win the land; otherwise the defenders keep it. This is DarkAge's large-scale PvP and the main sink for guild coin.

Everything runs on the server; clients send requests and see results. The rules live in two plain-data structs, `FDAGuildRoster` and `FDATerritoryMap`, that touch no world, actor or coin, so they are covered by fast automation tests. The code is in the `DAGameplay` module under `Guilds/` and `Territory/`, with saving in `Persistence/DAGuildPersistence` and the wallet bridge in `Economy/DAWalletBountyBank.h`.

Guild alliances do not exist on master: there is no alliance type, and two guilds are either the same guild or strangers.


> **Since 2026-12-24:** guilds hold up to 200 members, build a Keep to claim a region, fight daily one-hour sieges over it and set region taxes, and can't disband while the treasury holds coin. See the [Changelog](Project-Changelog); parts of this page describe the weekly siege rules from before that.

---

## How it plays

### Guilds

1. **Found a guild** with a name (3 to 24 characters) and a tag (2 to 4 letters or digits, shown on nameplates in upper case). You become the Leader. The treasury starts empty.
2. **Invite players.** Officers and the Leader can invite (by default). An invite lasts 10 minutes. The invited player must not be in a guild or on a join cooldown.
3. **Accept** an invite to join as a Recruit. Your other open invites are dropped.
4. **Ranks:** Leader > Officer > Member > Recruit. Officers can kick and change ranks of players below them. Nobody can act on a peer or superior, nobody can promote someone to their own rank or above, and only the Leader can hand over leadership (the old Leader becomes an Officer).
5. **Leaving or being kicked** starts a 24-hour join cooldown, so nobody can hop sides around a siege.
6. **The Leader cannot just leave** while others remain; they must hand over first. If the last member leaves, the guild disbands.
7. **Disbanding** (Leader only) is refused while the guild is in a scheduled or running siege. Every member gets the join cooldown. The treasury is lost (a coin sink), and the guild's land is released on the next clock pass.

### Treasury

- **Deposit:** any member can move coin from their wallet into the treasury.
- **Withdraw:** the Leader (by default) can move coin out to their wallet.
- Both work only while server saving is running and your own save is loaded, because the treasury is saved with the world and your wallet with your player record.
- The treasury pays claim costs, daily upkeep and siege declarations.

### Territory

1. A territory is a marked area of land (an `ADATerritoryVolume`) in a Partial or Full zone. The heartland is crown land and cannot be claimed.
2. To **claim** it, an Officer or the Leader must be **alive and standing inside it**. The guild needs at least 3 members, may hold at most 3 territories, and pays the claim cost (1000 coins by default).
3. A fresh claim is **protected** from sieges for 24 hours.
4. **Upkeep** (100 coins by default) is taken from the treasury every 24 hours. Missing it 3 times in a row releases the land (but never while a siege there is scheduled or running).
5. The Leader can **release** the land (not while a siege is scheduled or running).
6. The Leader can **move the weekly siege window** once a week. A new owner starts with the territory's default window (Saturday 02:00 UTC, Friday evening in North America).

### Sieges

1. An Officer or the Leader of another guild **declares a siege**. Their guild needs at least 5 members, no other open siege, room to hold one more territory, and the declaration cost (500 by default) in the treasury, which is taken and held.
2. The siege is **scheduled** for the territory's first window that opens at least 24 hours later.
3. **Who fights:** members of the two guilds who joined **before the declaration**. Anyone who joined later can stand there but does not count and is not protected from infamy, so a guild cannot hire fighters mid-week.
4. **During the window** (2 hours), each objective has a capture bar. Attackers alone on it push it to full over 120 s and it flips to them. Defenders alone push it back at the same speed; it flips back only at empty. Both sides present, or nobody: it holds.
5. **Attackers win** when they hold every objective at once, with no defender standing on any of them, for 60 s in a row. A single defender on any objective stops and resets that clock.
6. **Defenders win** if the window closes first.
7. Kills between fighters of the two sides inside the territory during the siege are **sanctioned war**: no infamy for the killer. Bounties can still be claimed.

| Outcome | Result |
| --- | --- |
| Attackers win | The land changes hands (if the attackers can still hold another territory; otherwise the old owners lose it and it becomes unowned), upkeep starts fresh, 72 hours of protection, the declaration cost is spent |
| Defenders win | Land stays, 48 hours of protection, the attacker cannot redeclare on it for 7 days, the declaration cost is spent |
| Attacking guild gone before it ends | Siege cancelled, no refund |
| Defending guild gone before it ends | Siege cancelled, declaration cost refunded to the attackers |

---

## Rules and numbers

The code calls every number a placeholder until playtests.

### Guild rules (`FDAGuildRules`)

From [`Guilds/DAGuildTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Guilds/DAGuildTypes.h).

| Field | Default | Meaning |
| --- | --- | --- |
| `MinNameLength` / `MaxNameLength` | 3 / 24 | Guild name length |
| `MinTagLength` / `MaxTagLength` | 2 / 4 | Tag length |
| `MaxMembers` | 100 | Member cap |
| `InviteLifetimeSeconds` | 600 (10 min) | Invite life |
| `MaxOpenInvitesPerGuild` | 20 | Open invites one guild may have |
| `JoinCooldownSeconds` | 86400 (24 h) | After leaving, being kicked or a disband, before joining or founding another guild |
| `InviteRank` | Officer | Lowest rank that may invite |
| `KickRank` | Officer | ... remove a (strictly lower) member |
| `SetRankRank` | Officer | ... change a (strictly lower) member's rank, never to their own rank or above |
| `WithdrawRank` | Leader | ... withdraw from the treasury |
| `ClaimTerritoryRank` | Officer | ... claim land |
| `ReleaseTerritoryRank` | Leader | ... release land |
| `DeclareSiegeRank` | Officer | ... declare a siege |
| `SetSiegeWindowRank` | Leader | ... move the weekly window |

Name rules (`FDAGuildRoster::IsValidName`): ASCII letters, digits, spaces, apostrophes and hyphens; at least one letter; no leading, trailing or double spaces. Tag rules (`IsValidTag`): ASCII letters and digits only, stored upper case. Names and tags are unique, ignoring case.

`EDAGuildRank` order matters: `Recruit` < `Member` < `Officer` < `Leader`.

### Territory and siege rules (`FDATerritoryRules`)

From [`Territory/DATerritoryTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Territory/DATerritoryTypes.h).

| Group | Field | Default |
| --- | --- | --- |
| Claims | `bAllowSafeZoneClaims` | false |
| | `MinMembersToClaim` | 3 |
| | `MaxTerritoriesPerGuild` | 3 |
| | `ClaimProtectionSeconds` | 86400 (24 h) |
| Upkeep | `UpkeepIntervalSeconds` | 86400 (24 h), min 60 |
| | `MaxMissedUpkeep` | 3 in a row |
| Declaring | `MinMembersToDeclare` | 5 |
| | `MaxSiegesPerAttacker` | 1 (scheduled or running) |
| | `MinNoticeSeconds` | 86400 (24 h) |
| | `RedeclareCooldownSeconds` | 604800 (7 days), same attacker and territory after a failed siege |
| Windows | `WindowDurationSeconds` | 7200 (2 h), min 600 |
| | `WindowChangeCooldownSeconds` | 604800 (7 days) |
| Fighting | `CaptureSeconds` | 120 s, min 1 |
| | `DefenderRecaptureMultiplier` | 1.0 |
| | `HoldAllSecondsToWin` | 60 s |
| | `MaxObjectiveStepSeconds` | 5 s (one step never covers more, so a server hitch cannot hand out a capture) |
| After | `CaptureProtectionSeconds` | 259200 (72 h) |
| | `DefenceProtectionSeconds` | 172800 (48 h) |

### Per-territory numbers (`FDATerritoryDefinitionData`)

Set on a `UDATerritoryDefinition` asset.

| Field | Default | Meaning |
| --- | --- | --- |
| `TerritoryId` | None | Stable ID for saves and logs, unique per world ("Ashford_Keep") |
| `DisplayName` | empty | |
| `ZoneTier` | Partial | Filled in by the server from the zone risk volumes at the territory's centre; never from the asset |
| `ClaimCost` | 1000 | From the claimer's treasury |
| `UpkeepCost` | 100 | Per upkeep interval |
| `DeclarationCost` | 500 | From the attacker's treasury; spent once fought, refunded if called off |
| `NumObjectives` | 3 (1 to 8) | Capture points; place one `ADASiegeObjective` per index |
| `DefaultWindowHourOfWeek` | 122 (Saturday 02:00 UTC) | Window a new owner starts with |
| `MarketRegionId` | None | The regional market this land covers, "for a future owner's tax share"; nothing reads it on master |

### Siege windows and time

- Guild time is real UTC time in Unix seconds (`UDAGuildSubsystem::GetNow()`, plus a dev offset outside Shipping).
- Windows are an **hour of the week in UTC**: Monday 00:00 = 0, Sunday 23:00 = 167 (`FDATerritoryMap::HourOfWeek`; Unix time 0 was a Thursday). North American evenings are roughly 00 to 06 UTC.
- `NextWindowStart(Now, Hour)` is the first start of that weekly window at or after `Now`. A declared siege starts at `NextWindowStart(DeclaredAt + MinNoticeSeconds, Window)` and ends `WindowDurationSeconds` later.
- Moving the window never changes a siege already scheduled.

### Capture maths

From `FDATerritoryMap::StepSiege` ([`DATerritoryMap.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Territory/DATerritoryMap.cpp)):

```
step   = clamp(delta seconds, 0, MaxObjectiveStepSeconds)
rate   = step / max(1, CaptureSeconds)
attackers only on objective : progress += rate
defenders only              : progress -= rate x DefenderRecaptureMultiplier
both or neither             : unchanged
progress snaps to 0 or 1 near the ends
holder -> Attacker when progress reaches 1 (event ObjectiveTaken)
holder -> Defender when progress returns to 0 (event ObjectiveRetaken)
all held = every objective held by Attacker AND no defender on any objective
AllHeldSeconds = all held ? AllHeldSeconds + step : 0
attackers win when AllHeldSeconds >= HoldAllSecondsToWin
```

With the defaults: 120 s per objective, then 60 s holding all three. Defenders only have to step onto any one objective to reset the win clock, without retaking it first.

### Upkeep catch-up

Each clock pass charges every interval that has passed, up to 64 at once (`MaxUpkeepCatchUp`). Still behind after that (a very long outage), it skips ahead instead of charging for the whole outage. A missed payment increments `MissedUpkeep`; a paid one resets it to 0.

### Result codes

`EDAGuildResult` (everything but `Ok` changed nothing): `Ok`, `InvalidPlayer`, `AlreadyInGuild`, `NotInGuild`, `NoSuchGuild`, `NameInvalid`, `NameTaken`, `TagInvalid`, `TagTaken`, `RankTooLow`, `TargetNotInGuild`, `TargetOutranks`, `GuildFull`, `NoInvite`, `InviteExpired`, `AlreadyInvited`, `TooManyInvites`, `JoinCooldown`, `LeaderMustTransfer`, `InvalidRank`, `InvalidAmount`, `NotEnoughTreasury`, `NoCoinBank`, `CoinTransferFailed`, `SiegeLocked`, `RateLimited`, `ServerError`, `SaveNotReady`.

`EDATerritoryResult`: `Ok`, `UnknownTerritory`, `SafeZone`, `AlreadyOwned`, `Unowned`, `NotOwner`, `OwnGuild`, `NotInGuild`, `RankTooLow`, `NotEnoughMembers`, `TooManyTerritories`, `NotEnoughTreasury`, `SiegePending`, `Protected`, `TooManySieges`, `RedeclareCooldown`, `InvalidWindow`, `WindowCooldown`, `NoSuchSiege`, `SiegeNotActive`, `BadObjectiveData`, `NotInTerritory`, `RateLimited`, `ServerError`.

Claim checks, in order (`FDATerritoryMap::Claim`, after the subsystem's own body check): territory known; not Safe (unless allowed); not owned; claimer in a guild; claim rank; enough members; under the territory cap; treasury pays `ClaimCost`.

Declare checks, in order (`CanDeclareSiege`): territory known; owned; attacker in a guild; not the owner; declare rank; no open siege there; not protected; attacker under `MaxSiegesPerAttacker`; enough members; attacker under the territory cap ("a guild that couldn't hold the territory if it won may not attack it"); not in the redeclare cooldown; treasury covers `DeclarationCost`.

Window checks (`SetSiegeWindow`): territory known; in a guild; owner; window rank; hour 0..167; not within `WindowChangeCooldownSeconds` of the last move.

---

## How it works

### Pieces

| Piece | File | Job |
| --- | --- | --- |
| `FDAGuildId`, `EDAGuildRank`, `EDAGuildResult`, `FDAGuildMember`, `FDAGuild`, `FDAGuildInvite` | [`Guilds/DAGuildTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Guilds/DAGuildTypes.h) | Plain guild data |
| `FDAGuildRules`, `UDAGuildRulesAsset` | same | Guild tuning |
| `IDAGuildCoinBank` | same | `TakeFromPlayer` / `GiveToPlayer` interface for deposits and withdrawals |
| `FDAGuildRoster` | [`Guilds/DAGuildRoster.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Guilds/DAGuildRoster.h) | Pure rules and state: create, invite, join, leave, kick, ranks, leadership, disband, treasury |
| `DAGuildTreasury::Deposit`, `DAGuildTreasury::Withdraw` | [`Guilds/DAGuildTreasury.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Guilds/DAGuildTreasury.h) | Actor-free coin moves with undo |
| `EDATerritoryResult`, `EDASiegePhase`, `EDASiegeSide`, `FDATerritoryRules`, `UDATerritoryRulesAsset`, `FDATerritoryDefinitionData`, `UDATerritoryDefinition`, `FDATerritoryState`, `FDASiegeObjectiveState`, `FDASiegePresence`, `FDASiege`, `EDATerritoryEventType`, `FDATerritoryEvent` | [`Territory/DATerritoryTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Territory/DATerritoryTypes.h) | Territory data and tuning |
| `FDATerritoryMap` | [`Territory/DATerritoryMap.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Territory/DATerritoryMap.h) | Pure rules and state: claims, upkeep, windows, declaring, capture, outcomes, sanctioned kills |
| `UDAGuildSubsystem` | [`Guilds/DAGuildSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Guilds/DAGuildSubsystem.h) | World subsystem (server): owns roster and map, runs the clock, counts who stands on objectives, updates views, saves |
| `UDAGuildComponent` | [`Guilds/DAGuildComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Guilds/DAGuildComponent.h) | On `ADAPlayerState`: request RPCs; public guild view; owner-only lists |
| `ADATerritoryVolume` | [`Territory/DATerritoryVolume.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Territory/DATerritoryVolume.h) | Placed brush marking the land; replicates status |
| `ADASiegeObjective` | [`Territory/DASiegeObjective.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Territory/DASiegeObjective.h) | Placed capture point; replicates progress and holder |
| `FDAWalletGuildBank` | [`Economy/DAWalletBountyBank.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Economy/DAWalletBountyBank.h) | `IDAGuildCoinBank` on players' wallets |
| `DAGuildPersistence` | [`Persistence/DAGuildPersistence.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Persistence/DAGuildPersistence.h) | The `DAGuilds` world save section |

### Data flow

```mermaid
flowchart TD
    C[Client: UDAGuildComponent::Request*] -->|Server RPC, rate limited| S[UDAGuildSubsystem request functions]
    S -->|validated key, UTC now| R[FDAGuildRoster]
    S -->|validated key, UTC now| M[FDATerritoryMap]
    T[Timer every 1 s] --> Tick[TickGuilds]
    Tick --> Flush[FlushPendingTerritories: register placed volumes, zone tier from UDAZoneRiskSubsystem]
    Tick --> Exp[Roster.Expire]
    Tick --> Adv[Map.Advance: siege phases, upkeep, cleanup]
    Tick --> Pres[CountPresence per active siege] --> Step[Map.StepSiege]
    Adv --> Ev[FDATerritoryEvents]
    Step --> Ev
    Ev --> HE[HandleEvents: log, OnTerritoryEventNative]
    Tick --> RV[RefreshViews: guild components, volumes, objectives]
    RV -->|replication| Clients
```

### The clock pass (`UDAGuildSubsystem::TickGuilds`)

Every `TickIntervalSeconds` (1 s, minimum 0.25):

1. **Flush pending territories.** Territory volumes that registered since the last pass are added to the map with `RegisterTerritory`. Their `ZoneTier` comes from `UDAZoneRiskSubsystem::GetTierAt` at the volume's location (Safe if there is no zone subsystem). Re-registering a known territory refreshes its definition and keeps its owner.
2. **`Roster.Expire(Now)`** drops expired invites and finished join cooldowns.
3. **`Map.Advance(Now, ...)`**:
   1. Drops sieges that closed on the last pass (closed sieges stay readable for one pass).
   2. For each open siege: attacker guild gone, cancel without refund; defender guild gone, cancel with refund; scheduled and window opened, becomes `Active` (event `SiegeStarted`); active and window closed, defenders win.
   3. For each owned territory: owner guild gone, released; charge upkeep for each passed interval (up to 64); release on `MaxMissedUpkeep` misses unless a siege there is open ("a siege decides who holds the land; an unpaid bill waits until it is over").
   4. Forgets failed sieges past their redeclare cooldown.
4. **Capture.** For each active siege, `CountPresence` gathers online players, keeps those on a siege side (`GetSiegeSide`: in the attacking or defending guild and joined before `DeclaredAt`) who are alive, and counts them within each objective's radius. A missing objective actor counts as empty and is logged once per siege. Then `Map.StepSiege`.
5. **`HandleEvents`** logs each event and broadcasts `OnTerritoryEventNative`.
6. **`RefreshViews`** writes every guild component, territory volume and objective (each setter compares first, so it is cheap when nothing changed, and it catches players who just logged in).

### Coins: `DAGuildTreasury` and the guild bank

The treasury is an `int64` on `FDAGuild` (never negative). Player coin moves through `IDAGuildCoinBank`:

- **Deposit** (any member): checks amount, membership and treasury overflow first; the bank takes the player's coin; then the treasury is credited. If crediting fails, the coin goes back.
- **Withdraw** (`WithdrawRank`): checks amount, membership, rank and balance first; the treasury is debited; then the bank pays the player. If the payment fails (offline, or at the purse cap), the treasury gets the coin back and the result is `CoinTransferFailed`.

"A failure leaves both sides as they were and a player can never end up holding coins the treasury still has."

The server bank is `FDAWalletGuildBank`, installed by the guild subsystem at begin play when server saving is not disabled. Every call is refused unless persistence is in the `Running` state, because treasury coin only survives a restart when guilds are saved. Before either move the subsystem also checks (`CheckCoinMoveAllowed`):

- a coin bank is set (else `NoCoinBank`),
- with `bRequireSavedPlayerForCoin` on (default), the player's own save is loaded and kept (`UDAPersistenceSubsystem::IsPlayerSaved`), else `SaveNotReady`. That covers a failed load, a second login with the same ID, and a session-only ID.

Claims, upkeep and declarations move coin only between treasuries and the map (`FDAGuildRoster::TakeFromTreasury` / `AddToTreasury`), never through a wallet. Coin sinks: claim costs, upkeep, fought declarations, and a disbanded guild's treasury. Coin faucets: none, except the dev grant.

### Infamy hooks

With `bInstallInfamyHooks` on (default), at begin play the guild subsystem installs on `UDAInfamySubsystem`:

- `SetAssociationProvider`: `FDAGuildRoster::AreGuildmates(A, B)`. Guildmates earn no infamy for killing each other and cannot claim each other's bounties.
- `SetSanctionedKillProvider`: `IsSanctionedKillAt(Killer, Victim, Location)`, true when the location is inside a territory with a running siege and the two are eligible fighters on opposite sides (`FDATerritoryMap::IsSanctionedKill`). Such a kill gives no infamy; bounties can still be claimed.

Turn both off with `bInstallInfamyHooks=False` if another system installs them. See [Infamy and Bounties](Infamy-and-Bounties).

### Territory events

`EDATerritoryEventType`: `Claimed`, `Released`, `UpkeepPaid`, `UpkeepMissed`, `LostToUpkeep`, `WindowChanged`, `SiegeDeclared`, `SiegeStarted`, `ObjectiveTaken`, `ObjectiveRetaken`, `SiegeWonByAttackers`, `SiegeWonByDefenders`, `SiegeCancelled`. Each `FDATerritoryEvent` carries the territory, siege id, guild, other guild, coins moved and objective index. The [Living Chronicle](Living-Chronicle) recorder listens to `OnTerritoryEventNative` so townsfolk can retell sieges.

---

## Server authority and replication

### Requests (`UDAGuildComponent`, on the player state)

Every request is a reliable Server RPC, rate limited to one per `MinSecondsBetweenRequests` (0.25 s; refusals answer `RateLimited`). Strings (name, tag, member key) are capped at 128 characters (`MaxClientStringLength`). The acting player is always the connection's own player state. Targets are sent as player states or territory volumes, never as ids the client made up; member keys are checked against the roster. Results come back on an **unreliable** client RPC ("so a client spamming bad requests cannot fill its own reliable buffer from our side").

| Client call | Server RPC | Subsystem function | Answer event |
| --- | --- | --- | --- |
| `RequestCreateGuild(Name, Tag)` | `ServerCreateGuild` | `CreateGuild` | `OnGuildResult` |
| `RequestInvite(PlayerState)` | `ServerInvite` | `Invite` | `OnGuildResult` |
| `RequestRespondToInvite(GuildId, bAccept)` | `ServerRespondToInvite` | `RespondToInvite` | `OnGuildResult` |
| `RequestLeave()` | `ServerLeave` | `Leave` | `OnGuildResult` |
| `RequestKick(MemberKey)` | `ServerKick` | `Kick` | `OnGuildResult` |
| `RequestSetRank(MemberKey, Rank)` | `ServerSetRank` | `SetRank` | `OnGuildResult` |
| `RequestTransferLeadership(MemberKey)` | `ServerTransferLeadership` | `TransferLeadership` | `OnGuildResult` |
| `RequestDisband()` | `ServerDisband` | `Disband` | `OnGuildResult` |
| `RequestDeposit(Coins)` | `ServerDeposit` | `Deposit` | `OnGuildResult` |
| `RequestWithdraw(Coins)` | `ServerWithdraw` | `Withdraw` | `OnGuildResult` |
| `RequestClaimTerritory(Volume)` | `ServerClaimTerritory` | `ClaimTerritory` (body must be alive and inside the volume) | `OnTerritoryResult` |
| `RequestReleaseTerritory(Volume)` | `ServerReleaseTerritory` | `ReleaseTerritory` | `OnTerritoryResult` |
| `RequestDeclareSiege(Volume)` | `ServerDeclareSiege` | `DeclareSiege` | `OnTerritoryResult` |
| `RequestSetSiegeWindow(Volume, HourOfWeek)` | `ServerSetSiegeWindow` | `SetSiegeWindow` | `OnTerritoryResult` |

`EDAGuildAction` and `EDATerritoryAction` say which request a result answers.

### What replicates

| Actor / property | Who sees it |
| --- | --- |
| `UDAGuildComponent`: `GuildId`, `GuildName`, `GuildTag`, `Rank` | Everyone (nameplates) |
| `UDAGuildComponent`: `Members` (`FDAGuildMemberView`: key, last known name, rank, online), `Invites` (`FDAGuildInviteView`: guild id, name, tag, expiry), `Treasury` | Owner only (`COND_OwnerOnly`) |
| `ADATerritoryVolume`: owner guild id and tag, window hour, open-siege flag, attacker tag, siege start and end, siege phase | Everyone |
| `ADASiegeObjective`: active flag, `Progress` (rounded to 1 %), holder | Everyone, only while a siege runs |

Events: `UDAGuildComponent::OnGuildViewChanged` (every machine on public changes, owner on list changes), `ADATerritoryVolume::OnStatusChanged`, and an objective state event on `ADASiegeObjective`. Member names are the last name the server saw this session; offline members not seen since the server started show empty.

---

## Data assets, settings and content

### Config

`UDAGuildSubsystem` is `UCLASS(Config = Game)`, all optional:

```ini
[/Script/DAGameplay.DAGuildSubsystem]
GuildRulesAsset=/Game/DarkAge/Guilds/DA_GuildRules.DA_GuildRules
TerritoryRulesAsset=/Game/DarkAge/Guilds/DA_TerritoryRules.DA_TerritoryRules
```

| Key | Default | Meaning |
| --- | --- | --- |
| `GuildRulesAsset` | unset | `UDAGuildRulesAsset`; unset or invalid uses built-in rules |
| `TerritoryRulesAsset` | unset | `UDATerritoryRulesAsset`; unset or invalid uses built-in rules |
| `TickIntervalSeconds` | 1 | Clock pass (capture counts presence each pass) |
| `bInstallInfamyHooks` | true | Guildmates associated for infamy; siege kills sanctioned |
| `bRequireSavedPlayerForCoin` | true | Deposits and withdrawals need the player's own save loaded and kept. "Leave on" |

The repo's `Config/*.ini` does not set this section on master.

### Data assets

| Asset | Holds |
| --- | --- |
| `UDAGuildRulesAsset` | `FDAGuildRules` (validated in the editor and at load) |
| `UDATerritoryRulesAsset` | `FDATerritoryRules` (validated in the editor and at load) |
| `UDATerritoryDefinition` | `FDATerritoryDefinitionData` for one territory |

### Level setup

1. Make a `UDATerritoryDefinition` asset with a unique `TerritoryId` and costs.
2. Place an `ADATerritoryVolume` over the land, inside a Partial or Full zone volume (see [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)), and set its `Definition` (required).
3. Place `NumObjectives` `ADASiegeObjective` actors inside it. Set each one's `Territory` to the volume and give them `ObjectiveIndex` 0 to N-1 (max 7). Each has a `Radius` (default 800 cm, minimum 100 cm). A missing index counts as an empty objective, so the attackers cannot take it, and a warning is logged when the siege runs.
4. Optionally make rules assets and point to them in config.

No territories are placed on master: the generated world (`UDAWorldPopulatorSubsystem`) spawns zone volumes, settlements and encounter regions, but no `ADATerritoryVolume` or `ADASiegeObjective`.

---

## Saving

`DAGuildPersistence` saves the roster and the player-made territory state as the world section **`DAGuilds`** (`SectionVersion = 1`), registered by `UDAGuildSubsystem` with `UDAPersistenceSubsystem::RegisterWorldSection` (even if saving is off, so a server that turns it on later finds nothing missing). See [Server Persistence](Server-Persistence).

| Saved | Not saved |
| --- | --- |
| Guilds (id, name, tag, created, treasury, members with rank and join time) | Territory definitions (costs, zone tier, objective count): they come from the placed volumes on every start |
| Open invites, join cooldowns, `NextGuildId` | Last known member names |
| Who owns each territory, with protection, upkeep, missed count, window and window-changed time | |
| Open sieges (with escrow, objectives and hold clock), failed-siege cooldowns, `NextSiegeId` | |

- Deterministic: the same data gives the same bytes.
- **Checks on load:** ids, ranks, sizes (lists up to `MaxGuilds` = 100,000), one guild per player, a leader in every guild, no negative coin, and every owner and siege pointing at a real guild. A section that fails any check is refused whole and the live data is left alone; the persistence layer keeps the original bytes.
- Guild times are real UTC Unix seconds, so they need no rebasing after a restart (unlike infamy).
- Treasury coin and player wallets are written in the same world checkpoint, which is why deposits and withdrawals are refused unless saving is running and the player's save is loaded.

---

## Console and admin commands

Dev console commands in [`DAGuildSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Guilds/DAGuildSubsystem.cpp) (not in Shipping builds, run on the server):

| Command | Does |
| --- | --- |
| `DA.Guild.Dump` | Logs every guild, territory and siege |
| `DA.Guild.GrantTreasury <TAG> <Coins>` | Adds coins to a guild treasury out of nothing |
| `DA.Guild.AdvanceClock <Seconds>` | Moves the guild clock forward (up to 30 days at a time) to reach a siege window |

Admin suite commands (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)):

| Command | Aliases | Arguments | Does | Role |
| --- | --- | --- | --- | --- |
| `da guilds` | `da territories` | none | Read-only: guild clock and hour of week, every guild (tag, name, members, coins), every territory (owner, window, siege), every siege (sides, phase, start and end) | Moderator |
| `da guildclock` | | none | Shows the guild clock and every open siege with its ID | Moderator |
| `da guildcoins` | | `<guild tag> <coin>` | Adds coin to a treasury out of nothing, for playtests | Developer, developer builds only |
| `da siege` | | `<start \| end> <siege id \| territory id>` | Moves the guild clock to a siege's start or end so the territory rules run it | Developer, developer builds only |
| `da guildskip` | | `<length>` (30m, 6h, 2d; at most 30d) | Moves the guild clock forward | Developer, developer builds only |

---

## Tests

Filters `DA.Gameplay.Guild`, `DA.Gameplay.Territory` and `DA.Gameplay.Persistence.Guilds`; the whole suite runs with `DA.` (with the dot). See [Build and Test Guide](Build-and-Test-Guide).

| Test | File | Covers |
| --- | --- | --- |
| `DA.Gameplay.Guild.Create` | `DAGuildTests.cpp` | Founding, name and tag rules, uniqueness ignoring case, one guild per player |
| `DA.Gameplay.Guild.Invites` | same | Invite rank, expiry, cap, accept, decline |
| `DA.Gameplay.Guild.Ranks` | same | Nobody acts on a peer or superior; promotions below own rank |
| `DA.Gameplay.Guild.LeaveAndLeadership` | same | Leader must transfer; last member disbands; siege lock |
| `DA.Gameplay.Guild.Treasury` | same | Treasury add and take |
| `DA.Gameplay.Guild.TreasuryTransfer.Deposit` | `DAGuildTreasuryTests.cpp` | Deposit through a fake bank |
| `DA.Gameplay.Guild.TreasuryTransfer.DepositRefusals` | same | Refusals change nothing |
| `DA.Gameplay.Guild.TreasuryTransfer.Withdraw` | same | Withdraw with rank |
| `DA.Gameplay.Guild.TreasuryTransfer.WithdrawRefusals` | same | Failed payment refunds the treasury |
| `DA.Gameplay.Guild.TreasuryTransfer.NothingMadeOrLost` | same | Coin conservation |
| `DA.Gameplay.Territory.Claims` | `DATerritoryTests.cpp` | Safe zone, members, cap, cost |
| `DA.Gameplay.Territory.Upkeep` | same | Paying, missing, release, catch-up |
| `DA.Gameplay.Territory.WindowTime` | same | Hour of week, next window |
| `DA.Gameplay.Territory.Declare` | same | Every declare check |
| `DA.Gameplay.Territory.Eligibility` | same | Joined-before-declaration rule, sanctioned kills |
| `DA.Gameplay.Territory.Capture` | same | Progress, contested, recapture, step cap, hold-all |
| `DA.Gameplay.Territory.Outcomes` | same | Win, loss, protection, redeclare cooldown |
| `DA.Gameplay.Territory.Cancel` | same | Guilds gone, refunds |
| `DA.Gameplay.Persistence.Guilds.RoundTrip` | `DAGuildPersistenceTests.cpp` | Save and load |
| `DA.Gameplay.Persistence.Guilds.SameDataSameBytes` | same | Deterministic bytes |
| `DA.Gameplay.Persistence.Guilds.RefusesBadData` | same | Damaged sections refused whole |
| `DA.Gameplay.Persistence.Guilds.TreasuryAfterTransfers` | same | Treasury after deposits and withdrawals survives a save |

`DA.Gameplay.Infamy.SanctionedWar.SiegeKillsGiveNoInfamyButClaimBounties` and `DA.Gameplay.Infamy.Claim.AltsAndGuildmatesCannotClaim` test the infamy hooks.

---

## Known gaps and open work

- **No guild UI.** No panel in `DAUI` for guilds, territories or sieges; no banners or map markers. Blueprints can bind to the component, volume and objective events.
- **No territories placed** in the generated world.
- **No alliances.** Two guilds cannot ally; only guildmates count as associated.
- **No siege engines, gates or walls.** Objectives are standing points.
- **No territory benefits** beyond holding land: `MarketRegionId` (market tax share) is not read, and the respawn target `EDARespawnTarget::ClaimedKeep` / `GuildHall` exists in `FDARespawnResolver` but is only exercised by tests.
- **Defending a guildmate is not self-defence** for infamy (see [Infamy and Bounties](Infamy-and-Bounties)).
- **Numbers are placeholders** until playtests.

---

## Related pages

- [Infamy and Bounties](Infamy-and-Bounties)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Regional Markets and Coin](Regional-Markets-and-Coin) (wallets)
- [Parties and Chat](Parties-and-Chat) (guild chat channel)
- [Living Chronicle](Living-Chronicle) (siege deeds)
- [Server Persistence](Server-Persistence)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
