# 21 · The Forever Game

[TDD Overview](00-Overview.md) · [First Playable Loop](14-First-Playable-Loop.md) · [Living Towns](15-Living-Towns.md) · [Regional Markets](08-Regional-Markets.md) · [Seasonal PvP Rules](14-Seasonal-PvP-Rules.md)

DarkAge is meant to run for decades: easy to join, hard to leave for good, and alive with 20 players or 2,000. This page says
how the systems we have, and the ones in open pull requests, add up to that, and lists what is missing.

**State: design only.** Every number is a proposal. Every number and switch named here belongs in project settings or a data
asset, not in code. "Today" means on master; a PR number means written but not merged.

## The idea in five lines

1. **Every loop ends by handing you the start of a longer one.** Nobody should finish something and wonder what is next.
2. **Characters end. Names, houses, guilds and works do not.** Loss gives play its weight, and what survives brings people back.
3. **The world makes the content.** Hunger, war, trade and the Rootrot create the jobs; no one has to write next week's.
4. **The world fits itself to who is there.** Fewer players means fewer, closer events, never an empty map.
5. **People stay for each other and for what they built,** not because we punish them for a day off (see "What we won't do").

---

## 1. Loops stacked by time

A world day is 6 real hours, a world season 6 real days and a world year 24 real days (96 days at 4:1). So a real week is about one
season and a real month is about one year. The calendar already gives us the weekly and monthly beats.

| Loop | What the player does | What it leaves in their hands, which starts the next loop | State |
|---|---|---|---|
| **30 seconds** | Swing, block, dodge; see and hear it land | Hides, ore, a trophy, wear on the blade: a reason to craft | Hits today; feedback [#175], sounds [#177] |
| **5 minutes** | Gather, craft, sell | A tool or weapon good enough for somewhere harder, and a buyer's name | Today; stations and quality [#156], stalls [#160] |
| **1 hour** | A barrow, a hideout, an escort, a hunt | A catalyst or trophy only a good crafter can use, standing with one power, news from the road | Barrows today; [#150], [#155], [#167], escorts [#172] |
| **1 day** | Four dawns: shifts, tavern, the bell, the siege window | A promise to someone: an order to fill, a watch to stand, a siege declared for tomorrow | Routines [#165], bell [#176], Keeps [#180] |
| **1 week** (a season) | Harvest or shortage moves prices; sieges are settled; the Rootrot moves | Ground won or lost, a region that now needs grain, salt or soldiers | Weather and farms today; Rootrot **missing** |
| **1 month** (a world year) | PvP rule changes, guild ladder closes, two solstices pass | A line in the Chronicle, a title, a new rule that changes who is strong | Season rules today, no calendar set; ladder **missing** |
| **1 year** | The map itself changes: a new land, a new power, a front broken | A new place where nobody's name is known yet | Data-driven regions today; the rest **missing** |

**The hand-off rule.** A loop is not finished until it gives the player an *object, a place or a person* that belongs to the next
one. "You earned 40 coin" does not hand anything off. "This heartwood is no use to you, but Edda at Lower Brant works it" does.
Every new feature's design should name its hand-off.

**Two rules on time**

- Any loop up to an hour can be started within 5 minutes of logging in, alone. Longer loops may need other people; short ones may not.
- **Resets clear scores, never belongings.** The ladder goes to zero; the Keep, the coin and the goods stay. "Market reset" means
  demand moves with the season, not that stock vanishes.

A story chapter still ships each quarter, as in the design document. It sits on top of these beats and none of them wait for it.

---

## 2. Permadeath and deathwards: the engine of meaning

The rules are in **TDD 20** ([#191]), including Raioix's decision on what survives. In short: never in the heartland, on the last of
three lives in the borderland, always in the wilds. A dead character's **heir** keeps the family name, house, bank, stalls and guild
place, and study branches less the top rank in each (TDD 23). Practice levels, renown and everything worn or carried are gone. This page adds how that keeps people playing.

**Why it can hold people.** A blade by a dead smith, a Keep named for someone who fell on its wall, a ward that rang
once: none of these mean anything if nobody can be lost. **Why it can lose them.** It is also the strongest reason to quit we
could possibly build. We have no evidence that it keeps an average player: on World of Warcraft's Hardcore realms, for one, people pick it by picking the realm.
So the design has to earn it in the ten minutes after the death.

### The ten minutes after

| Minute | What happens |
|---|---|
| 0 | No menu. The world goes quiet, the bell tolls, and nearby friends see it |
| 1 | The page: who they were, what they made, who they saved, what killed them, and where |
| 3 | The heir, already named, already holding the house key. Not "create character" |
| 5 | The heir wakes at home. The first errand is the parent's: carry the name to the roll, settle a debt, finish the order on the bench |
| 10 | Someone living has a use for them: guild, neighbour, or an NPC who knew the dead |

### The Hall of the Fallen

One record per dead character. It is the same thing as the Order's "roll of the dead" in TDD 20: **build one, not two**.

- **Anyone** can read name, dates, place and cause at a house of the Order.
- **Guildmates and the heir** see the full page: deeds, best works, companions, last fight, wards spent, the roll of the dice.
- **It can't be the Chronicle.** `FDAChronicleLog` keeps 256 entries, drops the oldest and stores names without a player key. The Hall
  never drops anyone, so it needs its own store. The Chronicle should *tell* the deaths worth telling (a new `EDAChronicleKind`).
- The server already has the hooks: `UDAZoneRiskSubsystem::OnPlayerDiedNative` (victim, killer, place, tier, loot, seed), and
  `TryConsumeWard`'s outcome once it is built.
- NPCs who knew the dead should say so. They already keep memories, and a stranger mentioning your last character by name is
  worth more than any screen.

### Rules that keep it fair

- **Never lost to us.** Deaths near a server stall or disconnect are not for good (TDD 20), and an admin can bring a character
  back with the logged seed as proof. World of Warcraft's Hardcore realms started with no appeals at all, and Blizzard
  [had to change that](https://games.slashdot.org/story/25/03/25/2019209/after-ddos-attacks-blizzard-rolls-back-hardcore-wow-deaths-for-the-first-time)
  when attacks on its servers killed characters. Have the tool before the first permanent death.
- **Start gentler in the wilds.** With about 4 wards a week, nearly every death there is final. If 200 characters die in the
  wilds in a week, wards could turn aside 2% of them at best. TDD 20 suggests "last life" there for the first playtest; this page agrees.
- **Wards must scale too.** Four a week is right for about 2,000 weekly players and far too many for 20. Let the allowance build
  up at *weekly players ÷ 500*, never slower than one every 4 weeks. Above about 2,100 weekly players the five makers can't keep up
  (about 4.2 a week between them), so a bigger realm needs more singers, which is a story event and not a setting.
- **Never for real money.** Decided by Raioix, Dec 23 2026: the game earns from its **purchase price and a subscription**, with nothing
  pay-to-win. The tradeable membership in the design document (Patron Writ) is dropped, because it turned money into coin and coin
  pays for wards. Membership can't be traded in the game, and coin is never
  sold for real money.

---

## 3. The way in: new players

| When | What carries them | State |
|---|---|---|
| First hour | The guide: set out, shopkeeper, gather, craft, take a job; one-line hints, townspeople who point the way | Guide today; hints [#184] |
| Hours 2 to 10 | A named person in town with work each session, a first barrow, a first sale to another *player* | **Missing** |
| First step out | One guided trip over the border with no loss, and the rule said aloud: "Die here enough and you are gone" | **Missing** |
| Day 2 | Something of theirs changed while they slept: a stall sold, a crop grew, a neighbour asked after them | Stalls [#160]; the message is **missing** |
| Week 1 | A guild, a mentor or a neighbour who knows their name | Guilds today, no screen for them |

- **The heartland never kills for good** and drops nothing. A player can live a full life there: craft, farm, trade, build.
- **Newcomer protection** (design document: 10 hours without being attacked in the borderland, and without attacking or looting) is
  not built. Permadeath must not be switched on without it.
- **Catching up is possible by design.** Mastery effects never pass 1.2 times their value at 100 ([#123]), and the design document
  puts the best gear about 35 to 40% ahead of the first. A veteran is richer and better known, not untouchable.
- An heir is not a newcomer. They skip the guide and the protection.

### Mentoring

Veterans earn standing for bringing people in, paid **only when the newcomer gets somewhere**, not for time spent.

| The newcomer | The mentor gets |
|---|---|
| Finishes the first-hour steps with the mentor in the party | A little renown with the town's power |
| Makes something another player buys | The mentor is named in the newcomer's maker's history |
| Still plays after 14 days | A mentor title step, and a Chronicle line at 5, 20 and 50 people |

- Hooks: the guide's server events (`EDAGuideEvent` through `UDAGuideComponent::ServerNoteEvent`, [#184]) and `UDARenownSubsystem`
  ([#181]), with a new `EDARenownDeed` value. Party membership comes from `UDAPartySubsystem`.
- **Cheating it with second accounts:** pay once per newcomer account, at most 3 open at a time, nothing for accounts that share
  payment or machine, and most of the reward behind the 14 days. No coin or items, ever.
- The rules in [#89] (sparring bonus, written treatises) are worth reusing later, but that branch doesn't touch real skills yet.

---

## 4. No ceiling: old players

| What a veteran runs out of | What replaces it | State |
|---|---|---|
| Levels | Uncapped mastery, ever slower | [#123], built |
| Better gear to find | Gear that takes after its maker; a name buyers look for | Marks [#173], souls [#189] |
| Places to own | Keeps, homesteads, town plots | [#180], [#141] |
| Being known | Titles, the Chronicle, the Hall, NPCs who remember | Chronicle today; titles [#181], not visible overhead |
| People to matter to | Office and law-making in towns, guilds and powers; mentoring | Offices [#192], design; mentoring **missing** |

### Names that outlast their owners

This is the devotion engine: a player's work stays in the world and other people keep meeting it.

- **Works.** A maker's mark already outlives its maker as data. When the maker dies for good, the mark should say so ("by Edda, who
  fell at Saint's Rest"), and such pieces will become collectable by themselves.
- **Keeps.** A Keep has a tier name today but no name of its own. Add one, plus a **roll of holders** on the gate stone that
  each new owner is added to and nobody is removed from. Taking a Keep then means joining its history.
- **Settlements.** Players can build one homestead each and guilds a Keep; **no player town exists yet**. When it does, a founder's
  name is permanent. If upkeep stops, the buildings fall as they do now and the *ground is freed*, but the name stays on the map as
  "ruins of", and whoever resettles it is offered the old name.
- **Families.** The heir rule makes a line. Show it: third of the name, two in the Hall.

### Ceilings still in the design

- **Renown stops at 100 with each power.** A veteran fills it and the number dies. Keep the scale, because prices and guards read
  it, and count *deeds* separately without a limit. Titles above the last gate should come from deeds.
- **Rust punishes a break.** Levels above 100 halve every 30 days after a week away, so someone back after half a year has
  lost nearly all of them. Remember the highest level reached and let lost levels return much faster (try 3 times) until there.
- **Homes vanish in six weeks.** In [#141] upkeep is only taken while the owner is online, and an unpaid home is boarded up after 2 weeks, a
  ruin after 4 and cleared after 6. That frees land, which is right, but a player back from two months away finds nothing. Let people pay
  ahead, and when a home is cleared keep its plan and its goods safe with the town, ready to raise again on a free plot.
- **Coming home.** Someone away 30 days or more should be met, not billed: what happened to their town, who died, who asked for
  them, and one job sized for tonight.

---

## 5. A world that scales itself

### Two numbers drive everything

- **C**, players online at the busiest hour, averaged over 7 days. Sets how much happens at once.
- **W**, different players in the last 7 days. Sets anything rationed by the week, such as wards.

Averages, so one streamer's visit or one bad evening doesn't swing the world. Computed once an hour by one server system, the
**activity director**, which every other system asks. It starts things and sets sizes. It never moves coin, goods or land.

### What changes with size

| | Rule | 20 online | 200 | 2,000 |
|---|---|---|---|---|
| Rootrot fronts moving at once | C ÷ 50, from 1 to 12 | 1 | 4 | 12 |
| Blight surges a day | C ÷ 50, from 1 to 12 | 1, at the busy hour | 4 | 12 |
| Local events running at once | C ÷ 25, from 1 to 25 | 1 | 8 | 25 |
| Attackers needed for a siege to count | 5% of C, from 3 to 10 (fixed at 5 in [#180]) | 3 | 10 | 10 |
| Deathwards a week | W ÷ 500, at least one every 4 weeks | see section 2 | | |

- **NPCs fill the silence.** Each region has a target for how much trouble it should see in a week. Player sieges, raids and bounties
  count first; NPC powers scheme, raid and migrate only to make up the shortfall. A small server lives on NPC wars, a big one on its own.
- **Bring events to people.** With few players online, pick regions where someone is or was in the last hour. One event ten minutes
  away beats eight on an empty coast.
- **Events are sized by who turns up,** counted at the site, up to a limit. Add enemies and objectives, not health.

### Enemies near players

[#170] fills an enemy region when a player comes within 250 m and empties it after they leave. It decides *whether*; this adds *how many*:
the region's planned number times **0.75 + 0.25 × √players**, from 1 to 2.5.

| Players in the region | 1 | 4 | 16 | 49 or more |
|---|---|---|---|---|
| Enemies | × 1 | × 1.25 | × 1.75 | × 2.5 |

- Loot per player falls slightly in a crowd, so spreading out stays worthwhile. That is on purpose.
- Extra enemies come in at the edge, never beside someone, and leave only when nobody is near.
- [#170] plans its enemies at the start so quests know what lives where. Extras must not be quest targets or bosses.

### The Rootrot fights back when players leave

The design document gives each holding a pressure from 0 to 100, held down by people, beacons and rites. **None of this exists on
master.** [#98] has the best starting point: spread along boundaries, roads, drains and wells, stopped by salt, as the lore says.

- **Speed.** Compare a region's share of all play this week with its own four-week average. If players left, the Rootrot there speeds up,
  to at most **twice** its normal rate. Using the *share* matters: when the whole server is quiet, nothing speeds up, there are
  simply fewer fronts.
- **It invites, it doesn't punish.** The faster it came, the richer the cleansed ground (the design document's season of better yield).
  News travels to towns nearby: "Three farms gone past Reedhollow, and nobody left to salt the drains."

**The danger is a spiral:** players leave, land rots, there is less to do, more leave. So:

| Guard | Rule |
|---|---|
| Safe ground | Never enters the heartland or a town newcomers start in |
| Speed limit | Twice normal, whatever the numbers say |
| Unwatched ceiling | A region nobody visits stops at 75, so it is hard to win back but never lost behind closed doors |
| Clearable by who's there | The work to push a front back is set by C when it starts. Five friends can win one on a quiet server |
| Homes | Homesteads in its path are sealed, not destroyed, and reopen when the ground is clean |
| Off switch | Rate and each guard are settings, and an admin can freeze a region |

It costs almost nothing to run: one pass over a coarse list of regions each world day, nothing per tree.

### Servers: one world, many machines

The [architecture plan](https://claude.ai/artifact/L3DjeEsTR76Nchae7vFG3W) already answers this and this page follows it.

- **One realm, not separate copies.** Every zone is its own dedicated server of 100 to 250 players; market, guilds, chat, mail and
  land ownership live behind all of them. To a player it is a single world. 2,000 online is 8 to 20 zone servers.
- **What does which job.** Nakama covers accounts, chat, friends and guild messaging. It does not make the world shardless: that comes from
  the zone servers and one shared database. **None of it is in the repository yet**; today is one server with save files.
- **Between zones:** gated crossings at launch, under 5 seconds. Seamless borders between a few neighbours come later, if ever.
- **When a zone is full** the plan starts a second copy, a *layer*. This clashes with a world people build in. Rule: **land, buildings, Keeps,
  Rootrot and the dead exist once**, in the database, and every layer shows the same ones. Only people, animals and enemies differ.
- **Layers and permadeath:** no changing layer or zone within 10 minutes of a fight, or it becomes the cheapest ward in the game.
  Sieges run on one server for everyone.
- **When it's quiet,** one machine runs several zones and empty ones sleep. NPCs catch up in one sum when someone arrives, as designed.

---

## 6. Content without anyone at the keyboard

The world already knows what is wrong with it. Turn that into work for players:

**state → need → job → result → the state changes.** The last arrow matters most. If a delivery doesn't feed the town, it is a fetch quest.

| What the server knows | The need | Jobs it makes | What finishing changes |
|---|---|---|---|
| Town ledger: days of food, starving, mood (today) | Hunger | Deliver grain, hunt meat, guard a cart | Food in the store, mood, prices |
| Town store and works ([#149], [#74]) | Timber, stone, a broken bridge | Haul, mend, escort the carpenter | The building stands |
| Market trades by region (today, no market region placed) | A price far above the next region's | Carry it there, guard whoever does | The price falls |
| Territory events ([#180]) | A Keep under threat, a weak owner | Scout, supply, sell your sword | Who owns the ground |
| Rootrot pressure (missing) | A front near a village | Salt, burn, evacuate, cut the root | The front moves back |
| Bounties and hidden crimes (today, [#68], [#181]) | A killer at large | Track, bring down, or warn them | The road is safe, and somebody's kin remembers |
| Animals hunted out (missing) | Wolves turn to flocks | Cull, or guard the pens | The herd comes back |

**Chains, not single jobs.** Finishing one looks at the state again and offers what follows naturally: the hunger job shows the road is
unsafe, the escort finds the camp, the camp's leader has a paymaster. Three to five steps, each using the kinds of job that
exist (deliver, hunt, escort), always with a way to stop after any step.

**Rumours advertise it.** World names, rumour lines and quest premises are on master (from #24). The system that spreads news between towns
at road speed, sometimes wrong, is half written on `feature/rumours-and-news`, has no pull request and has never been built.

**NPC schemes.** One a week per power, at most: covet a neighbour's mill, hire a company, bribe a guard, marry for a claim. Each leaves
clues a player can find, and can be stopped, helped or sold on. NPC lives are permanent and families carry grudges, so schemes have heirs too.

**Keeping it from feeling generated**

- No player sees the same premise twice in a world year; no town offers the same need twice in a row unless it is truly still hungry.
- Name real people and places. "Bram's brother hasn't come back from the ford" beats "Escort: 1 of 1".
- Rewards come from the asker's own purse, as escorts do now. No coin is made from nothing.
- Text is filled from templates and state, never written live by an AI, as already decided.

Living Towns is the base under all of this. Stages 1 and 4 are on master. **Stage 3, where towns own goods and pay for projects, is the one
that lets a job change something**, so it comes before any chain generator.

---

## 7. Signals to watch

The economy ledger logs coin every hour, but nothing records what players do. Until the first five below exist, every claim on
this page about keeping players is a guess.

| Signal | Definition | Read from | First alarm (proposal) |
|---|---|---|---|
| **Session length** | Login to logout, minus time idle over 10 min. Report median and spread | `GameModePostLoginEvent`, `GameModeLogoutEvent` (used by `UDAPersistenceSubsystem`) | Median under 30 min, or falling 3 weeks running |
| **7-day return** | Of accounts first seen on a day, the share that plays at least once 7 to 13 days later | Login, first-seen date (to add to the save) | Falls by a fifth from the last test |
| **Days to first kill** | First login to first enemy killed, plus the share who never do | `ADAEnemyCharacter`'s `FDAEnemyKilledNative`, participants included | Over 20% never do in their first 3 sessions |
| **Days to first craft** | Same, for the first finished craft | `OnCraftFinished` on the inventory component; `Crafted` hint event ([#184]) | Over 20% never do in their first 3 sessions |
| **Death to churn** | Share not seen for 14 days after a death, **minus** the same share for similar players who didn't die that day. Split by zone, killer, and final or not | `OnPlayerDiedNative`, plus login | Final deaths over 10 points worse than ordinary ones |
| **Ward save to return** | Of deaths that asked a ward: share still playing after 30 days when it held, against when it failed | `TryConsumeWard`'s outcome ([#191]) | None; it answers a question |

- **Why the ward signal is special.** Whether a ward holds is a dice roll, so it is close to a fair experiment on what losing a character does to
  someone. Compare wards of similar chance. It will be slow: with 100 saves and 100 failures the answer is still only good to about
  14 points either way.
- **Also worth having:** first sale to another player, first guild and days until it, heirs still playing after 14 days, share of
  sessions that end within 5 minutes of a death, how many finish a chain.
- **Social ties count for more over time.** [A study of 51,104 players](https://arxiv.org/abs/1702.08005v1) of one online game found achievement
  predicted who stayed early on, and social features predicted it best at the top level. Read "first guild" next to every number above.
- **The first week is where games bleed.** In one year about 600,000 people tried EVE Online and
  [around 10% played longer than seven days](https://pcgamer.com/eve-online-to-implement-grief-counselling-when-new-players-lose-their-first-ship).

**How to log it.** One server system writes one line per event (time, event, a made-up player ID, region, a few values) to a file that
rolls daily, and a script makes the weekly table. No names, chat or addresses. Say so in the privacy policy, keep raw lines
90 days, and delete a player's on request. It moves to the planned telemetry service later without changing the events.

---

## 8. Bringing people in

- **Moments worth showing.** The server makes a small picture with true facts on it, and the player chooses to share it:

| Moment | On the card |
|---|---|
| A ward holds | The scar, the place, the chance it had, and the maker by name |
| A Keep falls | Map, timeline, both guilds, hours held, the roll of holders |
| A character enters the Hall | Their page: years lived, best work, how it ended |
| A first of its kind | First to clear a place, first masterwork ward, a front broken |

- **Consent.** TDD 20 tells the maker only *that* a ward was spent, not whose or where. Keep that. A name goes on a card only if that person has
  said yes, once, in settings. Nobody is shown dying by someone else's choice.
- **Keep-fall replays** start as that map and timeline, drawn from territory events we already fire. Real replays you can fly
  around in are a large job and wait until sieges are worth watching.
- **Visitors.** A free guest pass, by invitation from a player: walk the heartland, dress up, join a friend's hearth, watch a market or a
  siege from the hill. No trade, coin, fighting other players or market, so it is little use to bots. What they wore and who they met
  carry over if they buy. Every visitor uses a server place, so cap them and give buyers the place first.
- **A public page per realm:** the Chronicle, the state of the front, who holds what, the Hall's public lines. It is free advertising
  that writes itself, and it gives people who left a reason to look back.
- **Bring them back with news, not discounts.** "Your guild lost Harrow Keep last night" is a better reason to log in than a sale.

---

## 9. Twenty years

Eras and rough years come from the [design document](https://claude.ai/artifact/BGtEEfwWfpqitSMuc9bYVN), and cadence from the architecture plan:
weekly events, monthly patches, quarterly chapters, a yearly expansion. An **era** turns every 4 to 5 years. Each one brings
*one* land, *one* mechanic and *one* change in the Rootrot. Everything else in those years builds on them.

| Era | Years | New land | The one mechanic | How the Rootrot changes | What an old character still is |
|---|---|---|---|---|---|
| **I. Embers** | 1 to 4 | The Reach as it stands | Keeps, wards and the heir | It walks: roads, drains, wells | The first names on everything |
| **II. Iron and Crowns** | 5 to 9 | The coasts of the Netwardens | Ships and thrones | It learns water, and travels in hulls | Holders and founders others must bargain with |
| **III. The Hollow Tide** | 10 to 14 | The country under the Reach | The Hollow Art: a new tier of magic with a price | It answers those who feed it | Masters whose wards the war runs on |
| **IV. Stone and Scripture** | 15 to 19 | The south of the Wellkeepers, and Whitewall | Cities and written learning: treatises, universities | It sleeps, and people build on it | Teachers, whose books bear their names |
| **V. The Long Reckoning** | 20 on | A new shore across the sea | Legacy: a line's whole history counts | It is ended in one place and wakes in another | Ancestors with living heirs |

**Rules that keep twenty years of characters worth having**

1. **Sideways, not up.** A new land adds choices, looks and places. It may not make last year's masterwork useless; the design document's
   35 to 40% between the first and best tier is the budget for the *whole* twenty years.
2. **Old land stays needed.** Each new recipe tier uses at least one material from the oldest regions, so a new player's first ore always sells.
3. **IDs are for ever.** Items, regions, skills and names are hidden, never deleted.
4. **Players decide the turn.** What the Chronicle says happened (who held most, whether fronts were broken) picks between two or three written openings
   for the next era.
5. **No wipe.** The design document ends Era V with "a fresh map". For a game that never ends, that should be a new shore *beside* the
   Reach. The old land shrinks back to what people still live in, as towns already do.

---

## 10. Money that keeps its worth

A world that never wipes never gets a second chance at its economy. Coin has to leave about as fast as it arrives, **per player**.

| Drain | Takes out | Coin or goods | State |
|---|---|---|---|
| Wear and repair | Half a recipe for a full mend, and gear in the end | Goods | [#157]; only blocked hits wear anything so far |
| Death drops | Whatever crumbles with the remains | Goods | Today |
| Deathwards | 24,000d a ward to the house, up to 96,000d a week at 4 a week; trophies and catalysts; charges burnt on each death | Both | [#191], design |
| Declaring a siege | The declaration cost, once fought | Coin | [#180] |
| Keep upkeep and repair | Daily coin, stone and planks | Both | [#180] |
| Amnesty | The fine | Coin | [#181] |
| Regional market fees (1% to list, 2% on a sale) | Removed | Coin | Today, but no market region is placed |
| Stall fees and sales tax | **Moved** to the town's purse, not removed | Coin | [#160]; nothing spends that purse yet |

- **We can't see the income side yet.** `UDAEconomySubsystem::RecordFaucet` exists but no system calls it, so the ledger can't say how much
  coin is made. Fix that first (P0-3).
- **Region taxes don't drain anything** either. They move coin from towns to guilds.
- **Most drains take goods, not coin.** That is good for crafters, but coin itself has few exits beyond wards, sieges, upkeep and fines. Watch it.
- **Flipping.** Traders already buy below what they sell for. Removing the maker's mark when a trader sells on ([#188]) closes a
  different gap: nobody can wash a famous name through a shop. It doesn't limit flipping between players, and shouldn't: that is trade.
- **Target.** The design document wants drains to remove 90 to 100% of what comes in. Track **coin per weekly player**. If it rises more than 5% a month
  for two months, turn one lever, in this order: NPC bounty payouts, upkeep, fees. One at a time, announced.
- **Family wealth.** Heirs keep the bank, so fortunes only grow. If the top 1% come to hold too much, add a burial due: a share of the bank
  above a high floor, off by default.
- **Quiet servers.** Fixed costs hurt small populations. Upkeep and declaration costs should follow the same coin-per-player figure.

---

## What we won't do

Asked for: enjoyment, enticement and devotion. These would buy a few weeks of numbers and cost the years:

- No login streaks, daily chores or rewards that expire because someone had a life. The world moves on; the player isn't fined.
- No pay-to-win. Income is the purchase price and the subscription (decided). Lives, wards, coin, goods, skill and protection are never
  sold, directly or through anything tradeable. No loot boxes.
- No messages built on guilt or fear of losing something. News only, and off with one switch.
- No hiding the risk. The HUD says when a death can be final, before the border, every time.
- A long session gets a quiet "the inn is open", not another reward.

---

## What's missing, in order

**P0**: do before permadeath is switched on or anyone outside plays. **P1**: makes the world last beyond the first months. **P2**: later.

| # | Missing piece | Pillar | Builds on | Size |
|---|---|---|---|---|
| **P0-1** | **Life after death:** saves for lives and wards, the heir, the Hall, admin restore | 2, 4 | [#191] steps 1 to 3, with the soul saves of [#189]; thread "Design permadeath and ward charms" | Large |
| **P0-2** | **The world's pulse:** Rootrot pressure per region, and the activity director (C, W, event budget) | 1, 5, 6 | Rules from [#98] rebuilt with saving; spawns from [#170]; town census (today) | Large |
| **P0-3** | **Signals:** the event log, the weekly table, and coin income recorded in the economy ledger | 7, 10 | Hooks named in section 7; [#184] events. Nobody has it | Small |
| P0-4 | Newcomer protection, the guided first crossing, the HUD's risk warning | 3 | Zone risk (today), [#184], [#191] | Medium |
| P0-5 | Market regions, danger zones and one claimable region placed on the real map | 1, 6 | Code today and [#180]; needs the editor | Small |
| P1-1 | Living Towns stage 3: towns own goods and pay for projects | 6, 10 | Town store [#149], town purse [#160]; then [#74] | Large |
| P1-2 | Rumours and news finished, with a pull request | 6 | `feature/rumours-and-news`, paused | Medium |
| P1-3 | Job chains made from world state | 6 | P0-2, P1-1, escorts [#72] and [#172] | Large |
| P1-4 | Guild, siege and ladder screens | 1, 4 | [#180]; the ladder has no code | Medium |
| P1-5 | Mentoring with pay on milestones | 3 | [#184], [#181], ideas from [#89] | Medium |
| P1-6 | Keep names and the roll of holders | 4 | [#180] | Small |
| P1-7 | Deeds without a limit, titles overhead, dead makers on marks | 4 | [#181], [#187], [#173] | Small |
| P1-8 | Coming home: quick relearning of rusted levels, the "while you were away" page | 4, 7 | [#123], Chronicle (today) | Medium |
| P1-9 | More wear than blocked hits, and town purses that spend | 10 | [#157], P1-1 | Small |
| P2-1 | Accounts, database and zone servers | 5 | Architecture plan; dedicated server (today). **Becomes P0 before a public test** | Very large |
| P1-10 | Offices and laws: the first town's sales tax, then the rest | 4, 6 | [#192], after [#160] | Large |
| P2-2 | Player towns that keep their founder's name | 4 | [#141], [#149], Living Towns stage 8 | Large |
| P2-3 | NPC schemes | 5, 6 | P0-2, P1-2, NPC factions (today) | Large |
| P2-4 | Share cards and the public realm page | 8 | P0-1, [#180] events | Medium |
| P2-5 | Guest passes | 8 | P2-1 | Medium |
| P2-6 | Era II: ships and the coast | 9 | Everything above | Very large |

**Merge first, because the most rests on them:** [#123] to [#156], then [#147], [#157], [#158] and [#173], then [#179], [#188], [#191]; and separately
[#141], [#117] and [#160] before [#180]; [#68] before [#181]; [#72] before [#172].

## Decisions for Raioix

Settled: the heir keeps the estate ([#191]); purchase price and subscription only, no tradeable membership. Still open:

1. **Wilds rule for the first playtest:** last life (suggested) or every death final?
2. **Era V:** a new shore beside the Reach (suggested), or the design document's fresh map?

## Tests

None: this page adds no behaviour. Each piece above brings its own.

[#68]: https://github.com/Raio-Core/DA/pull/68
[#72]: https://github.com/Raio-Core/DA/pull/72
[#74]: https://github.com/Raio-Core/DA/pull/74
[#89]: https://github.com/Raio-Core/DA/pull/89
[#98]: https://github.com/Raio-Core/DA/pull/98
[#117]: https://github.com/Raio-Core/DA/pull/117
[#123]: https://github.com/Raio-Core/DA/pull/123
[#141]: https://github.com/Raio-Core/DA/pull/141
[#147]: https://github.com/Raio-Core/DA/pull/147
[#149]: https://github.com/Raio-Core/DA/pull/149
[#150]: https://github.com/Raio-Core/DA/pull/150
[#155]: https://github.com/Raio-Core/DA/pull/155
[#156]: https://github.com/Raio-Core/DA/pull/156
[#157]: https://github.com/Raio-Core/DA/pull/157
[#158]: https://github.com/Raio-Core/DA/pull/158
[#160]: https://github.com/Raio-Core/DA/pull/160
[#165]: https://github.com/Raio-Core/DA/pull/165
[#167]: https://github.com/Raio-Core/DA/pull/167
[#170]: https://github.com/Raio-Core/DA/pull/170
[#172]: https://github.com/Raio-Core/DA/pull/172
[#173]: https://github.com/Raio-Core/DA/pull/173
[#175]: https://github.com/Raio-Core/DA/pull/175
[#176]: https://github.com/Raio-Core/DA/pull/176
[#177]: https://github.com/Raio-Core/DA/pull/177
[#179]: https://github.com/Raio-Core/DA/pull/179
[#180]: https://github.com/Raio-Core/DA/pull/180
[#181]: https://github.com/Raio-Core/DA/pull/181
[#184]: https://github.com/Raio-Core/DA/pull/184
[#187]: https://github.com/Raio-Core/DA/pull/187
[#188]: https://github.com/Raio-Core/DA/pull/188
[#189]: https://github.com/Raio-Core/DA/pull/189
[#192]: https://github.com/Raio-Core/DA/pull/192
[#191]: https://github.com/Raio-Core/DA/pull/191
