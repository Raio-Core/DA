# Renown and Morality

[TDD Overview](00-Overview.md) | [Infamy and Bounties](09-Infamy-and-Bounties.md) | [Livelihoods](12-Livelihoods.md)

Status: written, not compiled or played. Every number is a starting proposal.

## What it is

- **Renown** is what one power thinks of one player, good above 0 and bad below, with no limit either way. It is the faction standing `UDABattleSubsystem` already
  kept (`FDAFactionLedger`, saved as `DAFactions`), so battles, outlaw kills and deeds all move one number, and the
  admin command `da standing` edits it.
- **Morality** is the player's own, kind above 0 and cruel below, also without a limit. It moves the moment they act, seen or not. Nothing reads
  it yet except the J screen.
- **Infamy** (09) is separate: the law's record of preying on weaker players. Amnesty clears both.

`UDARenownSubsystem` (server) turns events into deeds. `UDARenownComponent` on the player state shows the owner their
numbers and everyone the title.

## No ceiling

Points count in full until a score is 100 from 0. Past that each point counts for less: half at 200, a third at 300, a
quarter at 400, never nothing. Points back towards 0 always count in full, so a great name is slow to build and quick to
lose. `RenownCurve` and `MoralityCurve` in the settings asset hold both numbers (`FullGainUpTo`, `HalfGainAfter`). They
are read when the world starts. `da standing` sets the exact number typed.

Title gates and cutoffs can be set past 100 too. The merchant discount stops at `BestDiscountPercent`, reached at
`BestDiscountAt` (100), because goods never sell below their worth.

## Tuning

Every value is on one data asset, `/Game/DarkAge/Renown/DA_RenownSettings` (`UDARenownSettings`): deeds, cutoffs per
power, merchants, witnesses, guards, titles and amnesty. `scripts/editor/build_renown_settings.py` creates it from the
C++ defaults, which also apply while it is missing. **Project Settings > DarkAge Renown** names the asset in use, so a
copy can be tried by pointing at it. Saving checks for cutoffs that cross and titles nobody can earn. Most changes
apply at once in a running PIE session; the on/off switches and the timer intervals apply at the next start.

## Deeds

| Deed | Renown | Morality | Comes from | With whom |
|---|---|---|---|---|
| HelpedTownsfolk | +4 | +3 | delivery quest turned in | the giver's power |
| HuntedForTown | +4 | +1 | hunt quest turned in | the giver's power |
| FinishedEscort | +8 | +4 | any other quest kind (escorts, once they are merged) | the giver's power |
| BroughtDownOutlaw | +5 | +2 | the law's own bounty claimed | whoever holds the land |
| KilledInnocent | -15 | -15 | a townsperson's body killed | the victim's power |
| KilledGuard | -20 | -10 | a guard with weapon drawn killed | the victim's power |
| KilledPlayer | -12 | -8 | a player kill that earned infamy | whoever holds the land |
| PaidAmnesty | +10, never past 0 | +1 | the fine | the power paid |

## Witnesses

- **Player kills** follow the witness law in 09: renown drops when the crime becomes known, scaled by the same share
  (victim's word 50%, remains found 75%).
- **Townspeople and guards** are checked against NPC memory. Nobody saw it: it is never known. Fewer than
  `BelieversNeeded` (2) know: it waits as an `FDAHiddenCrime` until gossip reaches enough people or `HiddenCrimeSeconds`
  (2 hours) pass. The player is not told that a crime is waiting.

## Reactions

`DefaultReaction`, or a power's own entry in `FactionReactions`: friendly from 25, hostile from -50.

- **Merchants** of a friendly power take 5% off, up to 15% at 100 renown. Below 0 they charge more, up to 25% at the hostile
  cutoff, and a hostile power's merchants refuse to trade. It adds to a haggled bargain. A discount never goes past
  what the goods are worth.
- **Guards** (`UDATownGuardSubsystem`): living Soldier NPCs of the town who can see a wanted player swap their body for
  an `ADATownGuard` that fights only wanted players. They go home `StandDownSeconds` after losing them. Killing one
  kills the NPC for good, so a town can run out of guards. Wanted means hostile renown, a killing in that town in
  the last 5 minutes, or infamy at Notorious or worse. Hirelings and soldiers in a battle stay out of it.
- **Titles**: the strongest gate reached with any power, a power's own title before a general one.

## Amnesty

J screen, "Pay the fine", anywhere on a power's land. Cost is 50, plus 4 for each point of renown below 0 and 1 for each
point of infamy. It lifts renown by 10 and at least 10 clear of hostile, forgives infamy, and calls off that town's
hunt. The coin leaves the game. Bounties other players paid for stay.

## Not done

- Nothing shows titles over players' heads yet; `UDARenownComponent::GetTitle` is replicated for it.
- NPC dialogue does not mention renown.
- NPCs who are not soldiers do not flee from or shun a criminal.
- Renown does not fade with time.
- `FDAFableReputation` and `UDAFableRenownSubsystem` in `DAGameplay` are an older, unused take on the same idea. Left
  alone here; they can be deleted.

## Tests

`Automation RunTests DA.Livelihoods.Renown` (cutoffs, prices, titles, amnesty, hidden crimes, saving), plus
`DA.Livelihoods.Shop.BadNameCostsMore` and `DA.Gameplay.Infamy.Law.PardonForgivesButKeepsPlayerBounties`. Guards have no
test: they need a world with NPC bodies.
