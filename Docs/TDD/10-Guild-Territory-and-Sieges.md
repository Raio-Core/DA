# Guild Territory and Sieges

[← Infamy and Bounties](09-Infamy-and-Bounties.md) | [TDD Overview](00-Overview.md)

Players form **guilds** with ranks and a shared treasury. A guild that has built a **Keep** in a contested region can
**claim** that region, pays upkeep to hold it, and takes a share of its towns' purses. It picks the hour of a daily,
one-hour **siege window**. Another guild can **declare a siege**, which starts at the first window at least a day away.
During the window the attackers must break the Keep to win the region; otherwise the defenders keep it.
"Region" and "territory" are the same thing here.
Everything runs on the server. Clients send requests and see results; they never decide anything.

## Pieces

| Piece | Where | Job |
| --- | --- | --- |
| `FDAGuildId`, `EDAGuildRank`, `EDAGuildResult`, `FDAGuild`, `FDAGuildInvite` | `Guilds/DAGuildTypes.h` | Plain guild data and request results |
| `FDAGuildRules`, `UDAGuildRulesAsset` | `Guilds/DAGuildTypes.h` | Name and tag limits, member cap, invite life, join cooldown, the rank each action needs |
| `IDAGuildCoinBank` | `Guilds/DAGuildTypes.h` | Interface player coins move through for deposits and withdrawals |
| `FDAGuildRoster` | `Guilds/DAGuildRoster.h` | Pure rules and state: create, invite, join, leave, kick, ranks, leadership, disband, treasury |
| `FDATerritoryRules`, `UDATerritoryRulesAsset` | `Territory/DATerritoryTypes.h` | Every claim, upkeep, window and fighting number |
| `FDATerritoryDefinitionData`, `UDATerritoryDefinition` | `Territory/DATerritoryTypes.h` | One territory: id, name, claim, upkeep and declaration cost, objective count, default window, market region |
| `FDATerritoryMap` | `Territory/DATerritoryMap.h` | Pure rules and state: claims, upkeep, windows, declaring, capture, outcomes, sanctioned kills |
| `UDAGuildSubsystem` | `Guilds/DAGuildSubsystem.h` | World subsystem (server): owns the roster and map, runs the clock, counts who stands on objectives, updates views |
| `UDAGuildComponent` | `Guilds/DAGuildComponent.h` | On `ADAPlayerState`: request RPCs; guild name and tag to everyone, roster, invites and treasury to the owner |
| `ADATerritoryVolume` | `Territory/DATerritoryVolume.h` | Placed brush that marks the land; replicates owner tag, window and siege phase to everyone |
| `FDAKeepRules`, `FDAKeepTier` | `Territory/DAKeepTypes.h` | Keep tiers, damage, repair and deadlines |
| `UDAKeepSubsystem` | `DABuilding`, `DAKeepSubsystem.h` | Server: which structure is a region's Keep, who may build and repair it, siege hits, handing it over |
| `IDASiegeTarget` | `Combat/DASiegeTarget.h` | What swings and shots call on a wall |
| `FDATaxRules`, `FDATerritoryTax`, `IDATaxSource` | `Territory/DATerritoryTax.h` | Moves a share of the towns' purses to the owner's treasury |
| `FDATownTaxSource` | `DALivelihoods`, `Towns/DATownTaxSource.h` | Which towns a region has, and their purses |
| `UDAGuildSettings` | `Guilds/DAGuildSettings.h` | Project Settings > DarkAge Guilds |
| `ADASiegeObjective` | `Territory/DASiegeObjective.h` | Placed capture point; replicates progress and holder while a siege runs |

All the rules live in `FDAGuildRoster` and `FDATerritoryMap`, which touch no world, actor or coin, so they are
covered by automation tests that run in a second (`DA.Gameplay.Guild`, `DA.Gameplay.Territory`).

## Guilds

- **Ranks:** Leader, Officer, Member, Recruit. Each action has a minimum rank in `FDAGuildRules` (invite,
  kick, set rank, withdraw, claim, release, declare, move the window). Nobody can act on someone of equal or
  higher rank, and only the leader can make officers or hand over leadership.
- **Names and tags** are unique, ignoring case. Names are 3 to 24 characters of letters, digits, single spaces,
  apostrophes and hyphens; tags are 2 to 4 letters or digits.
- **Invites** last 10 minutes; a guild can have 20 open at once. Accepting fails if the guild is full (200).
- **Leaving or being kicked** starts a 24-hour join cooldown, so a player can't hop guilds to dodge a fight.
- **The leader can't just leave** while others remain: they hand leadership over first. If the last member
  leaves, the guild disbands.
- **Disband** is refused while the guild is in a scheduled or running siege. When a guild disbands, its
  territory is released and its sieges are cancelled on the next clock pass. Its treasury is lost (a coin sink).

## Treasury and coins

The treasury is an `int64` on the guild. It pays claim costs, daily upkeep and siege declarations.

Player coins move through `IDAGuildCoinBank` (`TakeFromPlayer`, `GiveToPlayer`). When server saving is on, the
guild subsystem installs `FDAWalletGuildBank` over the player wallets, and it only works while saving is running.
With no bank, deposits and withdrawals answer `NoCoinBank`. The coin move itself is `DAGuildTreasury::Deposit` and
`DAGuildTreasury::Withdraw` (actor-free, tested with a fake bank that can fail).

- **Checks first:** amount, membership, rank, balance and treasury overflow are all checked before any coin moves.
- **Saved players only:** the treasury is in the world checkpoint and the wallet in the player's record, written in
  the same checkpoint. A player whose own save failed to load, a second login with the same ID, or a player with a
  session-only ID gets `SaveNotReady`, because their wallet isn't written and coin would be duplicated or lost on
  restart (`UDAPersistenceSubsystem::IsPlayerSaved`, switch `bRequireSavedPlayerForCoin`).
- **Deposit:** any member. The bank takes the player's coins first, then the treasury is credited. If crediting
  fails, the coins go back.
- **Withdraw:** needs the withdraw rank (Leader by default, never Recruit). The treasury is debited first, then the
  bank pays the player. If the payment fails (offline, or at the coin cap), the treasury gets the coins back.

So coins are never created or lost by a failed step. Dev builds have `DA.Guild.GrantTreasury` for testing.

## Territory

A territory is an `ADATerritoryVolume` placed in a level with a `UDATerritoryDefinition` asset. Its zone tier
comes from the zone risk volumes it sits in (PR 14), never from the asset, so a territory can't end up in the
heartland by mistake.

| Rule | Default |
| --- | --- |
| Claims in the Safe tier | Not allowed (`bAllowSafeZoneClaims`) |
| Members needed to claim | 3 |
| Territories per guild | 3 |
| Protection after a fresh claim | 24 hours |
| Upkeep | Every 24 hours from the treasury, cost per territory |
| Missed upkeep before the land is released | 3 in a row |

To **claim**, a player with the claim rank must stand alive inside the volume (checked on the server from their
pawn) and the guild pays the claim cost. **Release** needs the release rank and is refused while a siege is
scheduled or running.

The guild also needs a Keep of the lowest tier standing there, or the claim answers `NoKeep`.

## Keeps

A Keep is a building made piece by piece in build mode (see [Building](15-Building.md)), on a 48 x 48 m plot that belongs to
the guild. One stands in a region, and a guild may have three.

| Rule | Default |
| --- | --- |
| Who stakes it | The rank that may claim land, inside a region that is free or their own |
| Who builds and repairs | Members and up build; anyone in the guild repairs |
| Holdfast | From 40 pieces, 60,000 health. The least that can claim |
| Keep | From 200 pieces, 150,000 health |
| Great keep | From 600 pieces, 300,000 health |
| Unclaimed land | The Keep falls in after 48 hours unless its guild claims the region (also when upkeep loses it) |
| Ruin | Blocks its ground for 24 hours |
| Smaller than a holdfast | Refused while the guild holds the region |

**Damage.** Walls take damage only while a siege of that region is running, only from fighters of the attacking guild, and
only while at least 5 living attackers are in the region. They take a share of the weapon's damage: slash 10%, pierce 5%,
blunt 30%, arcane 20%, and heavy attacks 1.5 times that. Swings count when they hit nobody, arrows where they land.

**Repair.** In build mode beside the Keep, P puts back 200 health for 1 stone and 1 plank, once every 5 seconds a
player. During the siege only a tenth of that. Nothing is placed or taken down meanwhile.

**Capture.** The last blow wins the siege. The Keep goes to the attackers with at least a quarter of its health. If they
already hold as much land as they may, the region becomes free and the Keep has the usual 48 hours.

Health is stored as a share (the structure's integrity), so a Keep that gains a tier keeps the same share. The deadline uses
the structure's upkeep date. Neither the guild save nor the building save changed.

## Taxes

Once an hour each owned region moves 1% of every town's purse to the guild treasury. A region's towns are the
`TaxedTowns` of its definition, or if that is empty every settlement standing inside its volume. Town purses fill from
market fees and sales tax, so coin is moved and never made. Nothing is paid during a siege. No town pays twice. A restart
never collects at once, and hours the server was off are not made up.

## Siege windows

Each region has a one-hour window every day (length: "Window Duration Seconds"). It is given as an **hour of the week in UTC** (Monday 00:00 is 0, Sunday
23:00 is 167), of which a daily window uses only the hour of the day. New claims start with the definition's default (122,
so 02:00 UTC, evening in North America). The owner can move it once a week; a move never changes a siege already
scheduled. "Window Cycle" makes the windows weekly instead. An open window alone starts nothing: a siege must be declared.

## Declaring a siege

| Rule | Default |
| --- | --- |
| Members needed to declare | 5 |
| Open sieges per attacking guild | 1 |
| Notice | The first window that opens at least 24 hours after the declaration |
| Cost | The territory's declaration cost, taken from the attacker's treasury and held |
| Redeclare after a failed siege | Same attacker, same territory: 7 days |

A territory can't be sieged while it is protected or already has a siege. The declaration cost is held as
escrow. If the siege is called off before it is fought (the defenders disband or lose the land to upkeep), the
attackers get it back. Once a siege is fought, it is spent.

**Who fights:** members of the two guilds who joined **before the declaration**. Recruits who join afterwards
can stand there but don't count and aren't protected from infamy, so a guild can't hire fighters mid-week.

## Capture points

These decide a siege when the region has no Keep standing, when Keeps are switched off, or beside the Keep when "Capture
Points Also Win" is on. Otherwise holding them wins nothing.

The defender's territory has `NumObjectives` siege objectives (3 by default), placed as `ADASiegeObjective`
actors with index 0, 1, 2. Once a second the server counts the living fighters of each side within each
objective's radius (8 m by default).

- Attackers alone on an objective push its progress to 1 over 120 seconds; it then flips to the attackers.
- Defenders alone push it back at the same speed (`DefenderRecaptureMultiplier`); it flips back only at 0.
- Both sides present, or nobody: progress holds.
- One step never covers more than 5 seconds, so a server hitch can't hand out a capture.
- **Winning:** the attackers win when they hold every objective at once for 60 seconds without a break. A
  single defender standing on any objective stops that clock and resets it.
- **Losing:** if the window ends first, the defenders win.

| Outcome | Result |
| --- | --- |
| Attackers win | Territory changes hands, upkeep starts fresh, 72 hours of protection |
| Defenders win | Territory stays, 48 hours of protection, the attacker's 7-day redeclare cooldown starts |
| Called off before the fight | Declaration cost refunded |

## Sanctioned war (infamy)

A kill during a running siege, inside that territory, between fighters of the two sides is **sanctioned war**:
it gives the killer no infamy. Any bounty on the victim can still be claimed. The guild subsystem installs a
query on the infamy subsystem (`SetSanctionedKillProvider`), which sets `bSanctionedWar` on the kill report.
It also installs the guildmate check (`SetAssociationProvider`), so guildmates can't farm each other's bounties.
Turn both off with `bInstallInfamyHooks=False` if another system installs them.

## Networking

- Every request goes through a reliable server RPC on `UDAGuildComponent`, rate limited to one every 0.25
  seconds, with strings capped at 128 characters. Results come back on an unreliable client RPC
  (`OnGuildResult`, `OnTerritoryResult`) for UI.
- Targets are sent as player states or territory volumes, never as ids the client made up.
- The guild view (id, name, tag, rank) replicates to everyone for nameplates; members, invites and treasury
  replicate to the owner only.
- Territory volumes replicate owner tag, window and siege phase and times to everyone. Objectives replicate
  progress (rounded to 1%) and holder only while a siege runs.

## Not done yet

- **Saved with the world checkpoint** (section `DAGuilds`, `DAGuildPersistence`): guilds, members, treasuries, invites,
  join cooldowns, territory owners and timers, open sieges and the failed-siege cooldown. Territory definitions come from
  the placed volumes, not the save. A damaged section is refused whole and the live data is left alone.
  Guild coin deposits and withdrawals use `FDAWalletGuildBank` and work only while saving is running.
- No guild or siege screen, banners or map markers; Blueprints can bind to the component and volume events. Until there is
  one, `DA.Guild.Ask` below sends the same requests. Build mode shows a Keep's health and deadline to its own guild only.
- No region is placed on the Sundered Reach yet, so nothing can be claimed there until someone does the level setup below.
- No siege engines or gates. A broken Keep loses no pieces, and damage does not show on single walls.
- Regions do not cross servers.

## Level setup

1. Make a `UDATerritoryDefinition` asset with a unique territory id and costs.
2. Place an `ADATerritoryVolume` over the land, inside a Partial or Full zone volume, and set its Definition.
3. Place `NumObjectives` `ADASiegeObjective` actors inside it, set Territory to the volume, and give them
   indices 0 to N-1. A missing index counts as empty and logs a warning when a siege starts.
4. Set the numbers in Project Settings > DarkAge Guilds. To keep several sets instead, make rules assets and point to them in `Config/DefaultGame.ini`:

```ini
[/Script/DAGameplay.DAGuildSubsystem]
GuildRulesAsset=/Game/DarkAge/Guilds/DA_GuildRules.DA_GuildRules
TerritoryRulesAsset=/Game/DarkAge/Guilds/DA_TerritoryRules.DA_TerritoryRules
```

A rules asset replaces that part of the settings. Invalid rules log an error and fall back to the defaults above. Damage
types, tiers and repair costs apply at once; guild, territory and tax rules when the world starts.

## Testing

```
UnrealEditor-Cmd.exe "<path>\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Guild;Automation RunTests DA.Gameplay.Territory;Automation RunTests DA.Gameplay.Infamy;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

Dev console commands (not in shipping builds, run on the server):

| Command | Does |
| --- | --- |
| `DA.Guild.Dump` | Logs every guild, territory and siege |
| `DA.Guild.GrantTreasury <TAG> <Coins>` | Adds coins to a guild treasury |
| `DA.Guild.AdvanceClock <Seconds>` | Moves the guild clock forward (up to 30 days at a time) to reach a window |
| `DA.Guild.Ask create <Name> <TAG>` | As the local player: found a guild |
| `DA.Guild.Ask claim`, `release`, `siege`, `info` | As the local player, for the territory they stand in |

### Trying a siege

On a throwaway save, listen server and one client, on a map with one `ADATerritoryVolume` in a contested zone:

1. Settings: Min Members To Claim, Min Members To Declare and Min Attackers to 1; both protection times to 0; lowest tier to
   3 pieces and 500 health. "Only Saved Players" off (DarkAge Building). `DA.Building.IgnoreLand 1` in both consoles.
2. Each player: `DA.Guild.Ask create Red RED` (and `Blue BLU`). Server: `DA.Guild.GrantTreasury` for both.
3. Player one, inside the volume: `DA.Guild.Ask claim` answers `NoKeep`. Press G, wheel to "Keep for your guild", stake,
   build three pieces, and claim again.
4. Player two cannot stake there, and hitting the walls does nothing (`DA.Guild.Ask info` shows the health).
5. Player two: `DA.Guild.Ask siege`. Server: `DA.Guild.Dump` for its start, then `DA.Guild.AdvanceClock` up to it.
6. Player two hits the walls: health falls. Player one repairs with P in build mode: it rises slowly.
7. The last blow: the region and the Keep are player two's, and only they can build on it.
8. Restart the server: owner, Keep and health are still there.
9. With coin in a town inside the volume, set the tax interval to 60 seconds and watch the treasury in `DA.Guild.Dump`.
