# Anti-Cheat

Status: design plus unbuilt stubs. No check runs yet. Every number is a proposal, and every cost is an estimate until it is
measured.

The client is assumed hostile. It draws the world and sends what the player wants to do; the server decides what happened. Most
cheats are stopped by that rule alone, which costs nothing extra. The checks below catch what gets past it.

## Where the game stands today

Read from the code on master, not tested in play.

| Area | State |
| :--- | :--- |
| Position | The engine re-runs each move on the server with the server's own speed. The client can't pick its position or speed. |
| Hits | The server does the sweeps and shots itself. No client message says who was hit. |
| Damage, crits, dice | Rolled on the server. |
| Bags, crafting, market, bank, shops | The client sends slots, IDs and counts. The server looks up the rest. A craft swaps inputs for outputs in one step. |
| **Gap: speed hacks** | A client can claim that more time has passed than really has. The engine has a guard, but it is **off by default** and this project doesn't turn it on. |
| **Gap: request floods** | Market, guild, party, infamy, loot, quest, hire and shop requests have limits. Bag moves, equipment, merchant trades and the bank have none. |
| **Gap: duplicated goods** | Nothing looks for them. |
| **Gap: vaults** | Only the player's own machine knows about a vault; the server is never told. Any strict movement check would accuse honest players. |

## What the server owns

| System | The client may send | The server decides |
| :--- | :--- | :--- |
| Movement | Input, jump, sprint, claimed time | Position, speed, stamina, whether the claimed time is possible |
| Combat | "I attack", where it looks | Who is hit, damage, crits, parries, posture |
| Loot | Which container, which slot | What is in it, reach, who may take it |
| Crafting | Recipe ID | Station, materials, time, the quality roll |
| Economy | Item ID, count, price offered | Whether they own it, room, coins, fees, region |
| Skills | Which skills to lock | All XP |

Rules for new code:

1. A request carries what the player wants, never a result.
2. Dice (`UDADiceSubsystem`) that decide anything are rolled on the server, after the cost is paid, and only the result is sent.
3. Check, take, then give, in one step. Never give first.
4. Every new `Server` RPC gets a rate limit.

## Movement

Called at most once per player per server tick, however many moves arrived.

| Check | How | Cost |
| :--- | :--- | :--- |
| Time | The engine's own guard: `bMovementTimeDiscrepancyDetection` and `bMovementTimeDiscrepancyResolution`. Extra time claimed is paid back. | Almost none |
| Speed | Distance saved up at top speed times slack, spent by moving. Lag spikes draw on what was saved. | A few sums |
| Teleport | A jump the server did not make itself. Needs one "the server moved this player" call from respawn, dungeon doors and admin. | One comparison |
| Fell through the world | One ground trace per player every 2 s, and only when they aren't standing on something. | Spread out |
| Off the nav mesh | One lookup every 2 s. Evidence only. Nav mesh exists around players, but player-built walls and roofs leave gaps. | Spread out |

A failed check puts the player back at the last good position. It never disconnects them.

`UDACharacterMovementComponent::GetMaxSpeed` copies the character's tags on every call. The check must reuse the value the move
already worked out, not call it again.

**Budget: under 5 µs per player per tick, expected about 2 µs.**

## Combat

`ValidateHit` guards the server against its own mistakes until lag compensation exists, because the client claims nothing.

| Check | How |
| :--- | :--- |
| Reach and angle | Against where both bodies were when the attacker swung, once rewinding exists. Against where they are now until then. |
| Swing rate | Time since the last swing against the weapon's swing time. |
| Damage ceiling | Weapon base damage times a factor, with an optional fixed ceiling per kind of weapon. Weapons have no tiers today; when they do, the ceiling belongs on the tier. |
| Impossible crit | A crit from an attacker with no chance of one. Crits are rolled later, in `UDAExecCalc_Damage`, so this check goes there. With d20 rolls on, a natural 20 always crits, so it is skipped. |

**Lag compensation** is not built. When it is: keep about 200 ms of capsule positions per player, rewind only the few bodies near
the swing, and never further back than `MaxRewindSeconds`.

## Economy

| Check | How |
| :--- | :--- |
| Duplicated gear | PR #173 gives each crafted item that doesn't stack its own `InstanceId`. When one enters a bag, the server's index of `InstanceId` to holder must not already have it elsewhere. On load, all IDs are checked once. |
| Duplicated coins and stackable goods | They have no ID, so totals are compared: made, minus used up, must equal what exists. `UDAEconomySubsystem` already counts coins. |
| Orders | A price far from the region's usual price is reported, not refused. Players may make bad deals. |
| Craft burn | Materials leave the bag before the item is made. True today; the check keeps it true. |

Gear that was not crafted has no `InstanceId`. That is mostly fine, since usable gear is meant to be crafter-made, but starter kits
and old items slip past until they are marked too.

PR #188 has traders strip the maker's name but keep the `InstanceId`. That has to stay so, or the item drops out of the index.

## Requests

| Threat | Answer |
| :--- | :--- |
| Flooding | One allowance per player per RPC, refilled over time. Over it, the request is dropped. The hand-written limits in each component move onto this. |
| The same request twice | Requests that move goods or coins carry a rising number. The server ignores any number it has already seen. |
| Someone on the network altering or replaying traffic | Encrypted connections. A number alone doesn't stop this. |

A rising number does not stop a hostile client, which can simply send the next one. It stops accidental repeats and copied packets.
What stops the hostile client is the server checking each request on its own merits.

Movement doesn't need this: the engine already numbers moves by time and refuses old ones.

## Statistics

A rolling score for each player and metric: how far results are above what the server expected, in standard deviations.

```
score = (sum of observed - sum of expected) / sqrt(sum of variance)
```

The sums fade over time, so the whole score is three numbers and a count, updated in constant time. No history is stored.

| Metric | Expected value comes from |
| :--- | :--- |
| PvP win rate | Both sides' power rating |
| Ranged hit rate | All archers in the same skill band. The game has no hit zones, so there is no headshot rate. |
| Parry rate | All players in the same skill band |
| Gather rate | Node timers and skill |
| Craft quality luck | The exact odds of the roll |
| Skill gain | The skill curve |

Quality rolls happen on the server, so a client can't cheat them. A high score there means a bug or a leak, which is worth
knowing too.

**A score never bans or blocks anyone.** It writes a report for a person to read. Good players look unusual by definition.

## Third-party anti-cheat

A server can't see an aimbot, a map hack or a bot that plays by the rules. That needs software on the player's PC.

`IDAAntiCheatProvider` is the slot. A plugin registers itself, brings its own client part and message channel, and reports through
`SubmitReport`. Game code does not change. With no plugin installed, nothing runs.

[Easy Anti-Cheat is free through Epic Online Services](https://onlineservices.epicgames.com/en-US/news/epic-online-services-launches-anti-cheat-support-for-linux-mac-and-steam-deck)
on Windows, Mac and Linux, which makes it the likely first choice. The game needs Epic Online Services login first.

## CPU budget

**Target: under 2% of the server tick. Client: nothing; client builds don't create the subsystem.**

At 30 ticks a second (the engine's default; the project sets none) a tick is 33.3 ms, so 2% is **667 µs**. For 100 players:

| Part | Assumed load per tick | Expected | At its ceiling |
| :--- | :--- | ---: | ---: |
| Movement | 100 players at 2 µs, ceiling 5 µs | 200 µs | 500 µs |
| Requests | 100 at 0.5 µs | 50 µs | 50 µs |
| Economy | 3 at 5 µs | 15 µs | 15 µs |
| Hits | 5 at 2 µs | 10 µs | 10 µs |
| Statistics | 20 at 0.3 µs | 6 µs | 6 µs |
| **Total** | | **281 µs (0.8%)** | **581 µs (1.7%)** |

At 200 players the expected cost is 1.7%, but movement at its 5 µs ceiling would be 3% by itself. Past about 115 players the
2% target needs movement nearer its expected 2 µs.

How it stays cheap: one call per tick, not per packet; fixed memory; no memory allocated while checking; probes spread across ticks
and put off first when over budget; text built only when something is reported.

Each hook gets its own `stat` counter when it is filled in, and the numbers above are replaced by measured ones.

## What is in the code

| Piece | Where |
| :--- | :--- |
| `UDAAntiCheatSubsystem` | Server only. `ValidateMovement`, `ValidateHit`, `ValidateTransaction` always allow; `ScoreAnomaly` returns 0. |
| `FDACheatReport`, `FDACheatReportRing` | One finding, and the newest 1024 of them. Works, with a test. |
| `IDAAntiCheatProvider` | The third-party slot. Works, with nothing plugged in. |
| `UDAAntiCheatSettings` | Project Settings > Game > DarkAge Anti-Cheat. Only Report Capacity is read so far. |

The hooks are marked `TODO(AntiCheat)`. Two of the planned places have other names in this code:

| Planned | Marked at |
| :--- | :--- |
| `ADAPlayerCharacter::ServerMove` | `UDACharacterMovementComponent`. The engine's entry point is [`ServerMove_PerformMovement`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UCharacterMovementComponent/ServerMove_PerformMovement). |
| `FDACombatHits::ServerApply` | The same |
| `UDAInventoryComponent::ServerTransfer` | `CommitServerInventory`, where loot, bank and trades finish |
| `UDAMarketSubsystem` order entry | `PlaceOrder` |
| `UDASkillComponent` XP grant | `ServerRecordUse` |

## Keeping the limits private

This repository is public, and `DefaultGame.ini` ships with the game. Anyone can read numbers put there and stay just under them.
Live values belong in the server machine's own `Game.ini`, never in git.

## Order of work

One pull request each.

1. Turn on the engine's movement time guard, and tell the server about vaults.
2. One rate limiter for all requests, starting with bags, equipment, merchants and the bank.
3. `ValidateMovement`, in Observe.
4. Duplicate check on `InstanceId`, after PR #173 merges.
5. Statistics, and an admin command to read reports (`DAAdmin`).
6. Lag compensation, with `ValidateHit`.
7. Encrypted connections and Easy Anti-Cheat, once login exists.

A check runs in Observe until honest play stops setting it off. Only then does it go to Enforce.
