# 20 · Permadeath and Wards

[TDD Overview](00-Overview.md) · [Zone Risk](08-Zone-Risk-and-Death-Loot.md) · [Combat](15-Combat.md) · [Maker's Marks](18-Makers-Marks.md) · [Lore: Wards Against Death](../Lore/06-Wards-Against-Death.md)

A character can die for good, and how easily depends on where they are. Deathwards, made by players with the help of five
named NPCs, can turn such a death aside. They are meant to be the rarest and dearest things in the game.

**State: design and data only.** Nothing calls or reads the new code, and permanent death is off by default. Every number is a
proposal, and every number is in `UDAPermadeathSettings` unless a row says otherwise.

## Where death is for good

| Tier | Rule | Setting |
|---|---|---|
| Heartland (`Safe`) | Never | `HeartlandRule` |
| Borderland (`Partial`) | A death costs a life. The one that takes the last life is for good | `BorderlandRule` |
| Wilds (`Full`) | Every death is for good, however many lives are left | `WildsRule` |

- A character has 3 lives (`MaxLives`) and gets one back every 7 real days (`DaysPerLife`), online or not. Only borderland
  deaths cost lives.
- **Being downed is not a death.** The 20 seconds in which others can help come first, as today.
- No death is for good within 120 s of a server stall or a dropped connection (`TroubleGraceSeconds`). Such a death still
  drops loot. Pulling the plug must not become a ward, so a character whose player leaves while in combat stays in the world.
- The tier shown on the HUD must say it plainly on entering: "Die here and this character is gone."

## A death, step by step

`UDADeathWardSubsystem::TryConsumeWard`, called from `ADACharacterBase::Die` before anything drops:

1. Look up the tier's rule. In the borderland take a life. If the death isn't for good, stop: `NotNeeded`.
2. Find the ward worn at the neck. Only one is ever asked; one in the bag does nothing. None: `NoWard`.
3. Chance = the ward's `SaveChance`, less 15 points if it carries a debt, times 0.9 in the wilds.
4. Take one charge and roll on the server. Log the seed, as death drops do, so a disputed death can be replayed.
5. **It holds** (`Saved`): an ordinary death with the usual drops and respawn. The ward stays on the wearer even in the wilds, or
   the killer would walk off with it. In the borderland the character is left with one life. The side effects land. A ward
   with no charges left becomes a keepsake.
6. **It fails** (`Failed`): the character is gone. The ward drops with the rest and, if it has charges left, carries the dead
   wearer's name as a debt.

Why `Die` and not `FDACombatHits::ServerApply`: hits only *down* a player, except an execution. Bleeding out and falls end in `Die`
without passing through the hit path, so a check there would miss most deaths. `ServerApply` has a note at the execution.

A ward must not be `bTetherEligible`. In a Tether slot it would never drop, and there would be no wards from the dead.

## The two wards

| | Bell-ward (Ashen Bell) | Heartroot (Rootwise) |
|---|---|---|
| Good for | One bad day | A long season in the wilds |
| Save chance | 30 to 95% | 30 to 80% |
| Charges by quality: Crude, Sound, Fine, Masterwork | 1, 1, 2, 3 | 1, 2, 3, 5 |
| Maker needs | Smithing 100 | Woodworking 100 |
| Boss trophy | Cracked Pyre-Bell (Pyre-Warden) | Graft-Knot Heartwood (the Knot) |
| Catalysts | Ash from a named pyre, a willing bone, the song | White tree's root cut on a solstice, blood, a vow |
| Helpers | 3 ward-singers: Bellhouse Prime, the Muffled Tower, Last Bell | 2 heart-cutters: Stiltmere, Reedhollow |
| Each helper | 1 ward every 7 real days | 1 ward each solstice (every 12 real days) |
| A save costs | Scar, rust bite | Scar, the Order's mark |

### Save chance

It is fixed when the ward is made.

| Part | Bell-ward | Heartroot | From |
|---|---|---|---|
| Base | 30 | 30 | |
| Maker's skill | 0 to 25 | 0 to 20 | Effective level, 100 to 115 (115 is level 250) |
| Catalysts | 0 to 25 | 0 to 20 | How great the name on the pyre was; how old the tree was |
| Quality: Crude, Sound, Fine, Masterwork | 0, 3, 8, 15 | 0, 2, 5, 10 | The craft's d20, as for all gear |
| **Most possible** | **95** | **80** | |

A middling maker with middling catalysts and a Sound result gets a 58% bell-ward with 1 charge, or a 52% heartroot with 2.

Quality is rolled and kept by the existing pipeline ([Maker's Marks](18-Makers-Marks.md)) against difficulty 22. The ward's
rows replace the usual multipliers.

## How rare

| Tier | At mastery (100) | At level 250 | Per year at the cap |
|---|---|---|---|
| Crude | 55% | 50% | 104 to 115 |
| Sound | 25% | 25% | 52 |
| Fine | 15% | 20% | 31 to 42 |
| Masterwork | 5% | 5% | about 10 |

- **At most 4 wards per server per real week** (`MaxWardsPerWeek`), about 209 a year. The helpers alone allow 3 bell-wards and 1.2
  heartroots a week, so the cap is a backstop, not the usual limit.
- With 2,000 weekly players that is one ward for every 500 of them each week. **The 2,000 is a guess**; set the cap from the real
  count, and per server.
- A bell-ward at the full 95% needs a masterwork, a maker at level 250 and the greatest of pyres. Expect a handful a year at most.
- A dead helper's successor starts work after 28 real days (`SuccessorDays`), so killing a singer costs the server up to 4 wards.

## What it costs

- **Fee to the house: 24,000d (£100) a ward** (`HouseFee`), and the coin leaves the game. For scale, a hired hand costs 10d a day
  and a hunting quest pays 25d a kill. Scarcity will set the real price, far above that.
- **Catalysts can't be piled up.** They don't stack, can't be listed on regional markets or stalls, and pass only by hand, one at
  a time. A pyre gives one handful, a person one bone, once.
- **Song and vow belong to the wearer**, not the maker. They are quests, once per character for the song and once per ward for the
  vow, so a ward can't be ordered without taking part. A finished ward can be sold.
- **One workshop per house, one ward at a time.** Places in the queue can't be sold. A rich guild waits like anyone else.
- NPC traders neither buy nor sell wards.

**To watch:** alternative characters made only to give a bone or a named pyre. A giver should need real standing with the
wearer's kin or the Order, and a pyre should count by renown earned.

## What a save takes

| Effect | What happens | Settings |
|---|---|---|
| Scar | Visible for good. No attribute loss | |
| Rust bite | 5% of the best skill's level is lost at once, below mastery too. It can be trained back | `RustBiteShare` |
| The Order's mark | 7 real days: guards watch and follow, the Order's houses serve but don't trust. Uses the guards of PR 181 | `OrderMarkDays` |
| The maker feels it | Told at once, or at next login, that a ward was spent; not whose or where. The wearer dreams of the maker's mark | |

What a Scar does is designed in `Docs/TDD/24-Death-As-Currency.md` ([PR 199](https://github.com/Raio-Core/DA/pull/199)).

Which effects belong to which ward is set per tradition (`SideEffects`) and copied to the ward when it is made.

## After the last death

Decided by Raioix, Dec 23 2026: the player makes an **heir**, who keeps the family name, the
house and plots, the bank and stalls, and guild membership. Gone are practice
levels, renown, and all that was worn or carried. Study branches pass on, less the top rank in each ([TDD 23](23-Long-Tail-Progression-And-Persistence.md)).

Proposed on top of that: the heir bears the faint scar from the lore, and the dead character stays on the roll of the dead, readable at any house of the Order.

## Data

| Type | Where | |
|---|---|---|
| `UDAPermadeathSettings` | `Permadeath/DAPermadeathSettings.h` | Every number. Make a data asset under `Content/DarkAge`, then pick it in **Project Settings > DarkAge Combat > Permadeath** |
| `FDADeathWard` | `Permadeath/DADeathWard.h` | Tradition, chance, charges, side effects, debt. In `FDAItemProvenance::DeathWard`; the maker is the mark's own |
| `FDALifeLedger`, `FDAIncomingDeath`, `EDAWardOutcome` | `Permadeath/DAPermadeathTypes.h` | |
| `UDADeathWardSubsystem` | `Permadeath/DADeathWardSubsystem.h` | Server only. Always answers `NotNeeded` for now |

The ward sits in the maker's mark because a mark already follows its item through bags, equipping, death, looting and markets.

**Saves, neither written yet:**

- Lives: a new player section `DALives`, version 1, holding `FDALifeLedger`. Register it by `OnWorldBeginPlay`.
- Wards: the mark's own saved form, which is inside `DAItemMarks`, `DAEquipment`, `DAMerchants`, `DANpcSim` and `DAMarketMarks`. All
  need their versions raised. The soul of PR 189 needs the same, so do both at once.

## Order to build

1. Save the ledger and the ward. Nothing may hand out a ward before this.
2. Tiers and lives in `TryConsumeWard`, the call in `Die`, the HUD warning. Still off by default.
3. The last death: heir screen, roll of the dead.
4. Ward items, catalysts and the houses' workshops. A ward recipe must make exactly one item
   (`FDAItemProvenanceRules::ForCopy` copies the ward with the mark), and `SoldOnByTrader` drops it, so traders must refuse wards.
5. Side effects, debts and the two ways to settle them.
6. The quests and hooks in the lore document.

## Risks

- **The wilds may empty.** About 200 wards a year can't cover every death there, so most who die in the wilds without help lose
  the character. For the first playtest consider `WildsRule` = On the last life, then tighten it.
- **A lost character is a reason to quit**, above all after lag or a bug. Steps 1 to 3 need an admin command that brings a
  character back, with the logged seed as evidence.
- **Ganking.** A killing in the wilds now ends a character. Infamy and renown should weigh it far more than a normal kill.

## Tests

None yet: there is no behaviour to test.
