# 18 · Soul of the Maker

[TDD Overview](00-Overview.md) · [Maker's Marks](18-Makers-Marks.md) · [Crafting Screen](17-Crafting-Screen.md) · [Items and Inventory](06-Items-and-Inventory.md) · [Combat](15-Combat.md)

Crafted gear takes after the player who made it: how they fight, where their materials came from, what they chose at the
forge. Two smiths with the same recipe make two different swords, and a smith's work can be recognised.

The target is 10^24 possible items (a trillion times a trillion, 79.7 bits). **A plain two-material item has 84.5 bits,
2.7 × 10^25**, and one with catalysts and a quality tier 97.7 bits, 2.5 × 10^29. None of that is a random number: every
bit is something a player did or chose.

**State: design and data only.** The structs are on the item; nothing fills or reads them. All numbers are proposals.

## What an item keeps

`FDAItemSoul`, held in the maker's mark (`FDAItemProvenance::Soul`), so it already moves with the item.

| Part | Struct | What it says |
|---|---|---|
| Habits | `FDAHabitImprint` | How the maker played in the time before the craft |
| Lineage | `FDAMaterialLineage`, `FDACustodyLink` | Per material: node, region, season, weather, and every pair of hands |
| Ritual | `FDACraftRitual` | Forge heat, quench, timing, moon, whispered name |
| Catalysts | `FDASoulCatalyst` | Trophies and blighted matter worked in, each giving a trait |
| Affinities | `FDASoulAffinity` | Two or three hidden traits that wake as the maker uses the item |
| Life | `MakerUses`, `Kills` | What it has done since |

Quality stays apart (`FDAItemProvenance::Quality`). It multiplies the item's stats, whatever its soul.

### Habits

The server keeps a running average per habit on the player (`FDAHabitLedger`, to be written; its own player save section).
Older moves count for less (`HalfLifeSamples`), and a habit stays neutral until there is enough to judge by (`MinSamples`).
At the craft the averages are copied to the item and never change again.

| Habit | From | Measured where |
|---|---|---|
| Swing tempo | Wait between being able to swing and swinging | Melee ability, server side |
| Blow weight | Heavy against light attacks | `FDACombatHit::bHeavy` |
| Defence | Parries against dodges that avoided a hit | `FDACombatHits::ServerApply` outcome |
| Angle | Side of the target that hits land on, and how often that one | `FDACombatHit::Origin` against the target's facing |
| Damage type | Type dealt most, and how often that one | `FDACombatHit::DamageType` |
| Gather patience | How much of a node is taken before leaving it | `ADAGatherNode` |
| Material streak | Run of Fine or better crafts with this main material | `UDAInventoryComponent::FinishCraft` |

- Blow weight is an addition to the original list. It is already on every hit, and players feel it plainly.
- Attacks have no direction in the code (no left, right or overhead), so Angle is where the maker stands, not how they swing.
- Only hits on enemies and players that can fight back count, or a macro on a tied-up pig decides everyone's habits.

### Lineage

This is the hardest part, because **materials stack and a stack has no memory**. Splitting stacks by origin would fill every
bag. Proposal: a *batch ledger* beside the inventory. Per material it holds a short list of batches (origin, count), oldest
used first, and past a limit the two smallest merge. Bags look as they do now.

- Refining passes the origin on: the ingot takes the largest batch of ore and adds a `Worked` link.
- Trading, looting, banking and storing must move batches with the goods. Goods from an NPC start with an unknown origin.
- `ADAGatherNode` needs a stable ID that survives a map rebuild. It has none.
- Season, weather and moon live in `DASimulation`, which `DAGameplay` can't see. Use a delegate that `DASimulation` binds,
  and keep names, not enum numbers. The structs already do.

### Ritual

Heats and quenches are lists in the rules asset (2 and 6 to start). The timing game must be scored from times the server
checks, and must have an "assist" setting that gives a middling score, so that it is never a wall for anyone.

The whispered name is free text that other players read. **The project has no name filter**, so `bWhisperedNames` is off
until one exists. Names must also be reportable, and an admin must be able to clear one.

### Affinities

Picked at the craft from habits, ritual and catalysts, by weight, with the item's `InstanceId` as the seed. They wake at
250, 1,000 and 3,000 uses *by the maker*. In other hands the item keeps what has woken and wakes no more. Sleeping ones are
`NotReplicated`: anything sent to a client will be read by someone and put on a wiki.

## The sums

Possibilities multiply, so their bits add. One bit is a doubling; 10^24 is 79.7 bits.

| Axis | Counted | Bits |
|---|---|---|
| Swing tempo, blow weight, defence, gather patience, material streak | 16 steps each | 20.0 |
| Angle | 8 sides × 8 strengths | 6.0 |
| Damage type | 4 types × 8 strengths | 5.0 |
| **Habits** | | **31.0** |
| Heat, quench, timing, moon | 2 × 6 × 16 × 8 | **10.6** |
| One material | 75 regions × 8 nodes × 4 seasons × 6 weathers × 200 gatherers | 21.5 |
| **Two materials** | nearly every weapon and armour recipe has two or more | **42.9** |
| **Plain item** | | **84.5 → 2.7 × 10^25** |
| Catalysts | none to 3 different ones out of 24 | 11.2 |
| Quality | 4 tiers | 2.0 |
| **Item with everything** | | **97.7 → 2.5 × 10^29** |

**Two inputs are guesses:** 8 nodes per region and material, and 200 possible gatherers (one full guild). The 24 catalyst
traits are a target; four exist, which gives 90.4 bits instead of 97.7.

| Someone who gathers everything alone | Bits | Items |
|---|---|---|
| With catalysts and quality | 82.4 | 6.4 × 10^24 |
| Plain | 69.2 | 6.8 × 10^20 |

So a lone player reaches the target only with catalysts. Trading for materials makes work more varied, which suits the economy.

**Not counted**, so the figure stays honest:

- `InstanceId`: 122 random bits that would pass the target alone and mean nothing to a player.
- Affinities: they are worked out from the rest.
- Whispered names, hands after the first, and kills: real differences, but not ones to rely on.
- The full 0 to 255 range that habits are stored in. Only steps that look or feel different count.

**Possible is not the same as likely.** Players cluster: many dodge more than they parry, and snow falls in winter. If only
half the 84.5 bits were really in play, two identical items among a million would still be unlikely (about 1 in 10). Log the
real spread in the alpha before promising a number in public. The more likely problem is *near* twins: one smith making ten
swords in an evening from one batch gets ten close siblings. That is right for a maker's style, and timing and use set them apart.

## How it shows

**Seen.** Nobody can see 10^24 different swords, so the shape carries the family and the glyph carries the individual.

- Parts: hilt wrap, pommel, guard, rivets, each chosen by one habit (`FDASoulLookPart`). Six shapes on four parts is 1,296
  silhouettes from 24 small meshes.
- Tint: from the quench and the main material's region, kept slight.
- Glyph: a core of 11 strokes for the maker's habits, a rim of 23 notches for the rest, eight shapes each. That is 102 bits, so
  every different item can have a different glyph. The core of one maker's work stays much alike, and players learn to know it. Drawn by a
  material from `Glyph`, no texture per item.

Other players only get the *IDs* of worn gear today (`UDAEquipmentComponent::AppearanceItems`), so they need a small packed
look (parts, tint, glyph) sent beside it.

**Read.** An inspect window: name, maker, glyph, lineage as a sentence per material, habits in words, awake traits, kills.
For example: *"Ashwake, by Edda. Iron from the Saltpan End, dug by Bram in autumn rain. Quenched in brine under a full moon. It likes to come from
behind."* A sleeping affinity shows only as "Something in it is still asleep".

**Felt.** Each habit gives up to 1% on the moves it is about, to *whoever fights that way*. The maker nearly always does, so
their own work suits them best, and a buyer looks for a smith who fights as they do. That gives smiths a reputation beyond quality tiers.

- Habits, traits and affinities together never add more than 3% to one stat (`MaxTotalBonus`). A masterwork's 20% stays the
  reason to buy well, and nobody has to play badly to "train" a better sword.
- No habit is better than another. Neutral habits give nothing and lose nothing.

## Trading

- Player to player and on markets, the soul goes with the item.
- `SoldOnByTrader` drops it whole today. It should keep habits, catalysts, affinities, tint and parts (they *are* the item),
  and lose the name, lineage and every player's name.
- Copies from one craft share a soul. `ForCopy` should give each its own timing or glyph notch.

## What designers can change

A `UDASoulRulesAsset` asset (Miscellaneous > Data Asset, under `Content/DarkAge`), picked in **Project Settings > Game > DarkAge
Crafting > Soul Rules**. Every axis has a switch, a number of steps or a list, and a bonus. `bEnabled` starts off. Fewer steps or
options mean fewer possible items: redo the table above after a change. Never rename the ID of an option that has shipped.

## Cost

- **Memory:** most items have no soul, so it is a list of none or one: 16 bytes when empty.
- **Network:** habits, ritual, catalysts, glyph and awake affinities go to the owner. Lineage and counts don't; the inspect
  window must ask for them. Account keys and sleeping affinities are never sent.
- **Counting:** a changed count marks its slot as changed. Gather uses and kills on the server and write them to the item at
  most every 30 seconds and on unequip, death and save, not on every hit.

## Order to build it in

Each is one thread and one pull request. **Saving comes before anything fills a soul**, or players lose it at the next logout.

1. **Saves.** Write the soul in `DAItemProvenancePersistence` and raise the version of every section that uses it: `DAItemMarks`,
   `DAEquipment`, `DAMerchants`, `DANpcSim`, `DAMarketMarks`. Add limits to `Sanitize`, and the new `SoldOnByTrader` rule.
2. **Habit ledger** on the player, and the imprint at the craft. First version players can notice.
3. **Inspect window** and glyph.
4. **Ritual** on the crafting screen, with the timing game. Moon through the delegate.
5. **Felt** bonuses.
6. **Catalyst slots** and more traits.
7. **Looks:** parts and tint, and what other players see.
8. **Batch ledger** and lineage. Largest and riskiest; until it is in, a plain item has 41.6 bits (3.3 × 10^12), not 84.5.
9. **Affinities.**
10. **Whispered names,** once there is a filter.

## Tests

`DA.Gameplay.Items.MakersMark.CarriesTheSoul`: a soul moves with its item, counts when marks are compared, and is dropped by traders.
