# 23 · Long-Tail Progression and Persistence

[TDD Overview](00-Overview.md) · [Skills](14-Skills.md) · [Server Persistence](09-Server-Persistence.md) · [Zone Risk](08-Zone-Risk-and-Death-Loot.md) · [Building](15-Building.md) · Permadeath, TDD 20 ([#191]) · Forever Game, TDD 21 ([#193]) · Player Authority, TDD 22 ([#192])

Two influences, adapted to a medieval world: EVE Online's skills that train in real time for years, and Star Citizen's world where a
thing stays where you put it.

**State: design only, no code.** Every number is a proposal and belongs in project settings or a data asset. "Today" means on master,
read from the code on 23 December 2026; nothing was played. A PR number means written but not merged.

## In short

1. **Two tracks.** *Practice* is what we have: use a sword, get better with swords. *Study* is new: one subject at a time, in real
   time, offline too. Practice makes you **good**. Study opens **what you can do**.
2. **Study never adds a percentage.** It opens recipes, gear tiers and roles, so years of it make a player broader, not unbeatable.
3. **The heir should keep the branches and lose the levels.** This changes a decision already made, so it needs Raioix (section 3).
4. **Things stay.** Each kind of thing has a stated life, and the player can see it.
5. **Study time is never sold**, in any form.
6. **First, a fault to fix: the town bank is not saved today.** Coin and goods put in it are gone after logging out or a restart.

## What we take, and what we leave

| From | Take | Leave |
|---|---|---|
| EVE | Real-time training that [runs while logged off](https://wiki.eveuniversity.org/Skills_and_Learning); a queue; each level costing far more than the last (about 5.7 times there); more to learn than anyone will finish (over 20 years there) | Percent bonuses per level; trading skill points; slower training for people who don't subscribe |
| EVE, on death | Its own lesson: it once took skill points on death and [removed that in December 2014](https://www.eveonline.com/news/view/a-new-era-of-clones), partly because the points stand for time and money people had spent | |
| Star Citizen | Dropped things, wrecks and camps that remain | Keeping *everything*. When it launched this in 2023, load on its backend was [over 20 times what testing showed, against 10 expected](https://api.star-citizen.wiki/comm-links/19471); some shards hit entity limits nobody knew of, and one stuck database server could stall the whole cluster |

So persistence here has a budget and a limit for each kind of thing from the first day, and play never waits on the database.

---

## 1. Two tracks

| | Practice (skills) | Study (branches) |
|---|---|---|
| State | Built, uncapped, not merged ([#123], [#124]) | New |
| Grows by | Doing it | Real time, online or not |
| Gives | Damage, yield, speed, craft quality | Recipes, gear tiers, techniques, roles |
| Limit | None; ever slower above 100 | Five ranks a branch, and only so many years |
| Fades | Above 100, when unused | Never |
| At final death | Lost | Kept by the heir (proposed) |

**They meet at the door.** Master work asks for both: the pale sword needs Smithing 80 ([#124]) *and* the swordsmith branch at
rank III. The study alone makes nobody good at it; the practice alone doesn't teach the secret.

### Ranks

| Rank | Time at ×1 | In total | At ×2 | At ×3 | What it opens |
|---|---|---|---|---|---|
| I | 4 hours | 4 h | 8 h | 12 h | The branch's basic tool or technique |
| II | 1 day | 1.2 days | 2.3 days | 3.5 days | Seasoned recipes or gear |
| III | 4 days | 5.2 days | 10.3 days | 15.5 days | Master recipes or gear |
| IV | 14 days | 19.2 days | 38.3 days | 57.5 days | A signature: one of two, changeable for a fee |
| V | 45 days | 64.2 days | 128.3 days | 192.5 days | The role: teach, lead, or make what nobody else can |

Rank III is the useful one and comes within a week or two. Rank V takes 70% of the time and is for people who want to be *known* for
something. That is what keeps a newcomer close behind a veteran in any one trade.

### Branches

Twenty-seven to start, as data assets like skills are. The weight is the training rate: ×2 takes twice as long.

| Field | ×1 | ×2 | ×3 | What rank V is |
|---|---|---|---|---|
| Arms | Sword, axe, spear, knife, bow, staff, wrestling, shield-wall | Heavy harness | | A named school others can learn from |
| Making | Cook | Swordsmith, armourer, bowyer, harness-maker, apothecary, house-builder | | Their own pattern, recognisable on sight |
| Land | Deep miner, forester, herbalist, hunter, drover | | | Finds what others walk past |
| Roles | Pathfinder | Captain, steward, merchant | Siege engineer, ward-maker | Leads more people, or works what others can't |

| Everyone who studies | Takes |
|---|---|
| One ×1 branch to rank V | 64 days |
| Rank III in all 27 | 212 days |
| Rank IV in all 27 | 2.2 years |
| **Rank V in all 27** | **7.2 years** |

New lands bring new branches (one land an era, TDD 21), so the list should keep growing faster than anyone finishes it. New branches must sit beside the
old, never above them.

### How the choice stays hard

- **One study at a time per character.** Swordsmith to V is 128 days in which you did not become an armourer.
- **Nothing is ever locked out.** The cost is time, not a wrong turn. No respec, because nothing needs undoing.
- **Changing your mind is free.** Progress stays in the branch you left.

### What a missing rank means for gear

Anyone may wear anything. Without the rank, master gear works like the plain tier of its kind, and the item says so. So the market stays open, a gift is
never useless, and nobody buys a sword and finds a locked door.

### Time offline

- The server stores *when* study started, not a ticking counter. Progress is worked out at login, on opening the screen, and when a rank is due.
  It costs nothing while the player is away.
- **Server downtime counts for the player.** Study runs on the calendar.
- **The queue holds up to 10 ranks and starts nothing more than 90 days ahead.** The last rank may run past that.
- **An empty queue isn't wasted.** Up to 14 days of unused time are kept and go into the next thing chosen. No one should set an
  alarm for a game.
- **Playing helps, a little.** An hour in which the matching skill really learned something counts double, up to 4 hours a day. At the very most
  that is 17% faster, so a busy life costs little. The existing anti-farming rules decide what counts as learning.
- Beyond that nothing speeds up study: no items, no potions, no coin, no events.
- **Same speed for everyone**, whether or not they subscribe. If a subscription lapses, study goes on.

### Starting out

The homeland chosen at creation gives rank I in one matching branch, and the first-hour guide ends by asking what to study. Hours later
a new player logs in to something that happened because of them: the "day 2" moment TDD 21 lists as missing.

---

## 2. What stays, and for how long

All times are real time. A world day is 6 hours, so 24 hours is four world days.

### For as long as someone cares

| Thing | Rule | Today |
|---|---|---|
| Maker's marks, wear, quality | As long as the item exists | [#157], [#158], [#173] |
| Homes | As long as upkeep is paid; boarded up at 2 weeks, ruin at 4, cleared at 6 | [#141] |
| Keeps, and the damage on them | Until taken or destroyed. Damage never heals by itself or at a restart | [#180]; saved as the building's integrity |
| Where a home or Keep stood | A named trace, for ever: "ruins of" (TDD 21) | Missing |
| Town purses, stall listings, takings | Always | [#160] |
| Bank | Always | **Not saved** |
| Rootrot | Where it stands, region by region | Doesn't exist yet |
| The Record (section 3) | Always | Missing |

### Until it decays

| Thing | Lasts | Why | Today |
|---|---|---|---|
| Common goods put down | 3 days; 1 hour in a town street | Long enough to come back for, short enough to stay tidy | Players **can't drop anything** |
| Marked gear put down | 14 days | Someone made it | Same |
| Trophies, catalysts, deathwards | 30 days | Among the rarest things there are | Same |
| Remains of a player | 24 hours, then a grave marker for 30 days if the death was final | Friends in another time zone can reach them | 10 minutes, gone at a restart |
| Campfire | 6 hours; its ash ring 24 | One world day: you find where people slept | No campfires |
| Cart left standing | 7 days, then held by the nearest town for 30 | Trade gear shouldn't rot in a day | No carts |

- Remains keep today's rule on who may loot first. Only the total time grows. Seasonal rules may still scale it.
- Goods left to decay are **gone**. That is one of the drains the economy needs.
- **Downtime doesn't age things.** Decay stops while the region's server is off, as building upkeep does. It carries on when a
  region is merely empty and asleep.
- Nothing warns the owner of dropped goods. They put it there.

### What resets

- **Enemies, animals, enemy loot, doors, weather effects on the ground:** at a restart, or when a region empties.
- **Trees, ore and herbs** grow back in world hours. The regrowth clock should be saved; today a restart refills every node.
- **Market orders.** The brief said orders clear on the market tick. There is no tick: orders match as they arrive and stay until cancelled.
  Wiping them would break "the economy persists", so instead an order **expires after 14 days** and what it held goes to the owner's claims.
- **Ladders and season rules**, as in TDD 21. Scores, never belongings.

### Rules that stop litter, cheating and fights over scraps

- **Heaps.** Things dropped within 2 m join one heap. A heap is one record, however much is in it.
- **A limit for each place:** 24 heaps in any 64 × 64 m square. Beyond that the cheapest oldest heap goes first. Marked gear, trophies, catalysts and
  wards are never pushed out; if only those are left, the drop is refused.
- **One owner of the truth.** A thing leaves a bag and reaches the ground in the same save, and the first to pick it up wins. Anything else
  is a way to copy items.
- **Dropping is only for players on foot, out of combat, at most once a second.**
- **Full zones.** When a zone runs a second layer, land, buildings and the dead exist once (TDD 21). Heaps, remains and
  fires stay in the layer they fell in, and move to the first layer when the extra one closes.

### Long sessions

- **No limit on how long anyone plays, and no logout to fix something.** A quiet "the inn is open", as TDD 21 has it.
- Target: a zone runs **14 days** without a restart. Nobody has measured this. It needs a soak test with bots that watches memory and
  save times.
- When a restart is needed: a warning at 60, 15 and 5 minutes, and everyone comes back **where they stood**. Today position isn't saved, so every login
  starts at a player start.
- Logging out in the open leaves the body for 60 seconds, or until combat ends, as TDD 20 asks.

---

## 3. The Record, and what an heir keeps

### The Record

The Order of the Ashen Bell keeps a page for every soul: name, line, what they studied, what they made, how they ended. There are no clone bays
and nobody comes back. When someone dies for good the page closes, the bell is rung, and a new page opens beneath it for the heir.

- In the game it is the study screen while you live, and the memorial when you don't.
- **It is one store, not a third.** TDD 20's roll of the dead and TDD 21's Hall of the Fallen are the closed pages of the Record.

### The question for Raioix

Decided on 23 December 2026: the heir keeps the name, house, plots, bank, stalls and guild place; **skills, renown and everything worn or
carried are gone**. That was decided before study existed. Should "skills" include branches?

| | Heir keeps | For | Against |
|---|---|---|---|
| A | No branches | Simplest; death is total | Wipes up to years that no amount of play can win back |
| **B (suggested)** | **All finished ranks. Practice levels gone** | Respects time; death still costs a lot | Death weighs less on the richest in time |
| C | All, less the top rank in each branch | A middle way | Falls hardest on rank V: 45 days or more *for each* master branch |
| D | Three branches the player picks | A dramatic choice | Punishes broad characters; a hard choice at the worst moment |

**Why B.** *Time played can be played again. Time waited can't.* A dead master smith's level 100 is about 24,500 crafts, and a sword-hand's
about 41,000 landed hits, which is 34 hours at one hit every 3 seconds. That hurts, and it can be done again by playing. A
rank V is 45 to 135 days on the calendar, and nothing the player does brings those days back sooner. EVE dropped the same penalty.

**What death still takes under B:** every practice level, renown, all worn and carried gear, and any ward. The heir knows how a pale sword is made and
can't yet make a good one. Also:

- The unfinished rank keeps its progress, but study stands still for **7 days of mourning**.
- Seven days and gear is not much for a player who mostly trades from the heartland. That is fine: they can't die there for good.
- It is told as a story: the heir grew up in that workshop, and the Order hands them the page.

**What we don't know.** We know of no game that pairs permadeath with this kind of training, so B is a reasoned guess. TDD 21's "death to churn" signal will test it. Moving
from B to a harsher rule later takes something away from players; moving from A to B gives. If in doubt, a playtest may
start at C. The rule should be one setting (`HeirBranchRule`).

---

## 4. Wards

A deathward ([#191]) that saves its wearer **stops their study for 24 hours**. The bell that rang for them has to fall quiet before they can hear anything else.

- It is one more entry in the ward's side effects, for both traditions, on top of the scar and the rest.
- Pauses add up, to 72 hours at most. The queue moves back; nothing in it is lost. Paused time isn't kept as unused time.
- It is a small, certain cost beside a large random one. If the total feels heavy in play, drop this one first, since it hurts without teaching.
- Ward-maker is a ×3 branch. If wards need rank IV, nobody can make one for the first **57 days** of a new world. Either accept that as
  the story of the first two months, or ask for rank III (15 days). Suggested: rank III.

---

## 5. Database budget

**Per region, on one zone server.** Assumed: 200 players at the busiest hour, 80 on average over the day, 2,000 a week. These are guesses, like the use rates below; measure
and replace them.

| Rows | How the need was guessed | Expected | Limit | Bytes each | At the limit |
|---|---|---|---|---|---|
| Heaps | 2 left per player-hour, half never picked up, 15% marked | 9,000 | 20,000 | 450 | 9.0 MB |
| Remains | 1 death per 4 player-hours | 480 | 2,000 | 1,500 | 3.0 MB |
| Campfires | 1 per 4 player-hours | 120 | 500 | 120 | 0.1 MB |
| Carts | | 100 | 300 | 1,500 | 0.5 MB |
| Buildings | Pieces packed inside, 9 bytes each | 500 | 2,000 | 1,000 | 2.0 MB |
| Traces of old buildings | | 100 | 2,000 | 200 | 0.4 MB |
| Stall listings and market orders | | 2,500 | 7,000 | 400 | 2.8 MB |
| Emptied trees and ore | | 500 | 2,000 | 120 | 0.2 MB |
| Town purses, Rootrot, laws | | 20 | 100 | 4,000 | 0.4 MB |
| **Total** | | **about 13,300** | **35,900** | | **about 18 MB** |

- Bytes include indexes and PostgreSQL's own [27 bytes a row](https://www.postgresql.org/docs/current/storage-page-layout.html) (a 23-byte header and a 4-byte pointer).
- **All 13 lands, each as its own region: 470,000 rows and 240 MB at most.** Players add about 20 KB each, 40 MB for 2,000. NPCs are separate and larger: the
  architecture plan expects 85 MB for 100,000 of them.
- **Growing for ever:** closed pages of the Record (keep, about 2 KB each) and the item history the architecture plan asks for. Item history is the real
  growth: move lines older than 90 days to cheap storage.

**Rows are not the danger.** 18 MB is nothing to PostgreSQL, and all this comes to a write every 9 seconds. The dangers are:

| Danger | Answer |
|---|---|
| Every heap an actor in the world | Heaps are data. Actors exist only within 60 m of a player, 500 at most per server; a heap across the valley is just a row |
| Everyone saved every minute: 3.3 writes a second at 200 players | Save only what changed, spread over the minute |
| Being wrong by 20 times, as Star Citizen was | Test at 20 times the expected rate before opening. The limits above hold whatever happens |
| The database stalls | Play goes on from memory. New drops, trades and pick-ups wait and say so; nothing is guessed |
| One region's trouble reaching others | Each region has its own connection limit and its own partition |

**Today there is no database.** One server writes one file with the whole world in it, on the game thread, every 5 minutes. Heaps could
add up to 9 MB to each write. Until the database exists, limit heaps to **2,000** for the whole server.

---

## 6. Screens

### The Record: study

```
 THE RECORD                                   Edda of Lower Brant, third of the name
 ------------------------------------------------------------------------------------
 NOW      Swordsmith III      [#########-----]   done Friday 18:40    opens: pale sword
 NEXT     Swordsmith IV       28 days            done 22 January
          Merchant I          8 hours            done 23 January
          + add                                  queue ends in 30 days (90 at most)

 KEPT TIME   0 days          TODAY   1 h 20 of 4 h double from practice
 ------------------------------------------------------------------------------------
 ARMS          MAKING            LAND            ROLES
 Sword    II   Swordsmith  II    Forester   I    Merchant    -
 Shield   I    Armourer    -     Hunter     -    Captain     -

 The pale sword needs Smithing 80. You have 78.   <- can study it, can't use it yet
```

- Every branch says what each rank **opens**, by name and picture, before you start it. Dates, not percentages.
- Reaching a rank rings a small bell and shows the thing you can now do, with the way to the nearest place to do it.
- **Others can see it.** Anyone who inspects you sees finished ranks and the study you are on now. Guild and party see the whole queue, so a guild can plan its
  siege engineer. Being seen is what makes it a commitment. One switch hides the queue, never the finished ranks.

### What will last

Hold a key (free to choose; most letters are taken) and things nearby say how long they stay:

```
 Heap of pine logs       fading, a few hours           (someone else's)
 Your oak-tanned coat    11 days 4 hours
 Cold campfire           burnt out this morning
 Edda's workshop         stands while its upkeep is paid; paid until 9 January
 Harrow Keep, gatehouse  damaged; stays so until repaired
```

- **Exact for your own things, rough for others'**: fresh, fading, nearly gone. No owner's name on dropped goods, or it becomes a way to track people.
- Dropping something says its life **before** you let go: "This stays 14 days."
- For staff, the same view as a list by region, with counts against the limits, in the admin tools ([#45]).

---

## 7. Money

By Raioix's rule (23 December 2026) the game earns from its price and a subscription, and nothing is pay-to-win. For study that means:

- **Study time is never sold.** No skill points for sale, no boosters, no faster study for subscribers, no instant ranks in a special edition, no gifts of time
  for buying or returning.
- **It can't be traded inside the game either.** EVE lets players extract skill points and sell them, and once points can be sold for game money,
  whoever has real money finds a way. No item may hold study time.
- **Persistence isn't sold.** Nobody pays to make a heap, a fire or a home last longer than another player's.
- **What still leaks:** a second copy of the game is a second study queue. The price of a copy is the only brake. A second
  character on one account must share the account's single queue, or the leak becomes free.

## Settings designers get

| Where | What |
|---|---|
| One data asset a branch | Name, field, weight, hours a rank if different, what each rank opens, matching skills, the two signatures, art |
| Project Settings > DarkAge Study | On or off, hours for ranks I to V, queue length and days, kept time, practice bonus and its daily limit, mourning days, `HeirBranchRule`, who sees what |
| Project Settings > DarkAge Lasting Things | For each kind: on or off, how long, limit for each square and region, whether downtime counts, heap radius, actor distance and limit |
| Permadeath settings ([#191]) | Study pause after a save, and its maximum |

---

## Gaps, in order

**P0**: before anyone outside plays. **P1**: the two features. **P2**: later.

| # | Missing | Why there | Rests on | Size |
|---|---|---|---|---|
| **P0-1** | **Save the bank.** `UDABankComponent` has no save section, so its goods and coin disappear at logout. The heir is promised the bank too | Players lose property today | Persistence (today); marks need [#173] | Small |
| **P0-2** | **Save remains,** and lengthen them to 24 h. A restart now deletes a dead player's gear | Same | P0-3's store | Small |
| **P0-3** | **A store of things on the ground:** heaps with owner, place and expiry, saved with the world, actors only near players. Then the drop command itself | Everything in section 2 uses it | [#157], [#173] for wear and marks | Large |
| P0-4 | Save where a player stood | No forced return to the start; needed for restarts | Persistence | Small |
| P1-1 | **Study:** branch assets, queue, save section, rank gates on recipes and gear | The first feature | [#123], [#124], then [#156] | Large |
| P1-2 | The Record: one store for living and closed pages, and the heir | Heir rule below; shared with [#191] and TDD 21's P0-1 | [#191] step 3 | Medium |
| P1-3 | Study screen | Nobody can use P1-1 without it | P1-1 | Medium |
| P1-4 | "What will last" view, and the staff list | Makes persistence trustworthy | P0-3 | Medium |
| P1-5 | Order expiry; saved regrowth of trees and ore | Stale orders pile up; a restart refills the land | Markets, gathering (today) | Small |
| P1-6 | The database. **Becomes P0 before a public test** (TDD 21, P2-1) | One file a world won't hold this | Architecture plan | Very large |
| P1-7 | Soak test: 14 days, and 20 times the expected drops | We have no numbers at all | P0-3 | Medium |
| P2-1 | Campfires | Cheap and full of character | P0-3 | Small |
| P2-2 | Carts | Trade you can see and rob | P0-3, horses | Large |
| P2-3 | Rank V roles: schools, patterns, teaching | Long after launch by nature | P1-1 | Large |

**Risks to watch**

- **Dying to wipe a bad name.** Renown is gone at death, and under B dying costs less, so an outlaw could die on purpose for a clean start. A share of
  infamy should pass to the house.
- **Training instead of playing.** Some will log in once a week only to fill the queue. Ranks do little without practice, which is the
  main guard. If most ranks finish on characters nobody plays, the balance is wrong.
- **Waiting is not fun.** If a new player's first evening ends at "come back tomorrow", study has failed. Nothing in the first two hours may need more than rank I.
- **Clutter by malice.** Someone will spell words in turnips. The limit for each square contains it.

## Decisions for Raioix

1. **Does the heir keep the branches?** Suggested: yes, all finished ranks; practice levels, renown and gear are still lost (B).
2. **About seven years to learn everything at launch:** right, or longer?

## Tests

None: this page adds no behaviour.

[#45]: https://github.com/Raio-Core/DA/pull/45
[#123]: https://github.com/Raio-Core/DA/pull/123
[#124]: https://github.com/Raio-Core/DA/pull/124
[#141]: https://github.com/Raio-Core/DA/pull/141
[#156]: https://github.com/Raio-Core/DA/pull/156
[#157]: https://github.com/Raio-Core/DA/pull/157
[#158]: https://github.com/Raio-Core/DA/pull/158
[#160]: https://github.com/Raio-Core/DA/pull/160
[#173]: https://github.com/Raio-Core/DA/pull/173
[#180]: https://github.com/Raio-Core/DA/pull/180
[#191]: https://github.com/Raio-Core/DA/pull/191
[#192]: https://github.com/Raio-Core/DA/pull/192
[#193]: https://github.com/Raio-Core/DA/pull/193
