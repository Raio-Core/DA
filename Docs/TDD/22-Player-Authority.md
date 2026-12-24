# 22 · Player Authority

[TDD Overview](00-Overview.md) · [Markets](08-Regional-Markets.md) · [Infamy](09-Infamy-and-Bounties.md) · [Guild Territory](10-Guild-Territory-and-Sieges.md) · [Living Towns](15-Living-Towns.md) · [Livelihoods](12-Livelihoods.md)

Players run the economy, make the rules and change the world. What they decide reaches other players, the NPCs, the map, the
Rootrot and the ten powers, and nobody quietly corrects it afterwards.

**State: design only. There is no code for this.** The offices, the laws and every number below are proposals. "Today" columns were
read from the code of master and of the open pull requests named, on 23 December 2026; nothing was played.

## The promise

1. **Every rule has a named owner.** A player looking at a tax, a curfew or a war can see who set it, when, and when it ends.
2. **Designers set the range, players set the value.** The range is public in the game, as the Old Law. A value a player set is
   never changed for them.
3. **A change to the range waits for the next term.** It never cuts a sitting office short.
4. **Staff step in only for cheating, exploits and abuse**, and each time a public line goes into the Chronicle.
5. **Nothing important resets by itself.** A dead town, a dead smith or a lost Keep stays so until players change it.

The living-world design has three hidden valves for balance (how fast powers make coin, how much NPCs consume, how well they
produce). They clash with point 2. Proposal: each valve becomes a law with a public range, or stays fixed.

## 1. The economy is made by players

### Where coin and gear come from today

The aim is that NPCs bring only raw catalysts and pay wages, and all usable gear comes from players. The code isn't there yet.

| Aim | Today | What it takes |
|---|---|---|
| Players make all usable gear | **Not so.** NPC smiths know the sword, spear, axe and dagger recipes and sell their surplus. PR #173 marks who made a thing; it doesn't limit who may make it | Decision 1 below |
| NPC coin comes from wages | Wages, quest rewards and work orders only move coin that exists. That is the right rule, so keep it | Nothing |
| No other coin appears | Coin is made in four places: starting purses of players (20d), of NPCs, of travelling merchants (300d) with their income (20d a world hour while under 400d), and automatic bounties (50, 150 or 400) | Fund bounties from town purses. Bring merchant income down to 0 as player trade grows |
| The dashboard shows what is made | **It can't.** No game code calls `RecordFaucet` | Call it at those four places first |

### Where coin goes

| Path | Leaves the game? | From |
|---|---|---|
| Claiming, holding and besieging a region | Yes, but it isn't reported to the dashboard | Guild system, Keeps in PR #180 |
| Homestead claim and weekly upkeep | Yes | PR #141 |
| Fee to the house for a deathward, 24,000d | Yes | PR #191. The warding is there, not in #189 |
| Amnesty fine | Yes | PR #181 |
| Stall listing fee, 1% | **No.** By default it goes to the town's purse. `Listing Fees To Treasury` off makes it leave | PR #160 |
| Stall sales tax, 5% | No, to the town's purse | PR #160 |
| Region tax | No, from the town's purse to the guild's | PR #180 |
| Wear | Uses up goods, not coin: repairs take materials | PR #157 |

Wear matters most for crafters, since it is what keeps people buying. Coin sinks matter most for prices. Both are needed, and the
dashboard should show them apart.

### A town's purse has to be worth governing

- **Region tax can empty it.** PR #180 takes 1% of the *whole purse* every hour: 21% in a day, 82% in a week with nothing coming
  in. A council would have little left to spend. Proposal: tax what came in since the last collection, not what is saved.
- **Nothing spends it.** Give it four uses: town works, guards' wages, relief food, and bounties on outlaws.
- **It never pays a player directly.** Coin leaves only for goods delivered, work done or a bounty claimed. This is the main
  protection against a council robbing its own town.

## 2. Who governs

Four levels. Each owns different rules, so two offices never set the same number.

| Office | Seats | How it is won | Term | Rules it owns |
|---|---|---|---|---|
| Town council | 5 | 2 by trade, 2 by gifts, 1 by vote | 14 days | Sales tax, listing fee, stall places, curfew, guard orders, spending |
| Guild chapter | The guild holding the region | By Keep and siege | While it holds | Region tax, siege window, building rights, region outlaws |
| Steward | 1 for each power | Vote of the power's sworn followers | 28 days | Renown bonus, pardons |
| Crown council | 10, one for each power | Vote across the server | 91 days | One law a term |

All times are real days, so nobody has to follow the world clock to keep an office.

### Town council

- **Trade seats:** the two sellers whose sales paid the town the most tax in the last 28 days. The brief asked for "most upgraded
  stalls", but stalls have no owner and no upgrades; if they get them, use those. Selling to yourself to win a seat costs the
  tax each time, and that coin ends up in the town.
- **Gift seats:** the two who gave the most to the purse in 28 days. Giving coin or goods to a town doesn't exist yet.
- **Voted seat:** anyone of good name, elected by people with a homestead or a stall listing there. It keeps coin from owning
  every seat.
- At most 2 seats for one guild, and one council for each player.
- 3 of 5 must agree. A change starts at the next world day, so nobody is taxed by surprise in the middle of a sale.

| Rule | Default | Range |
|---|---|---|
| Sales tax | 5% | 0 to 15% |
| Listing fee | 1% | 0 to 5% |
| Stall places kept for a trade | none | up to half the town's places |
| Curfew | none | up to 8 world hours a night, not in the starting town |
| Guards act from | Notorious | Wanted, Notorious or Infamous |
| Spending a week | none | up to 25% of the purse |

Guards fight only those who have earned it by the infamy and renown rules. **A council can make the guards stricter or more
lenient, but can't point them at a person by name.** A curfew earns a warning and an escort to the gate, never an attack.

### Guild chapter

| Rule | Today | With this design |
|---|---|---|
| Region tax | One number for the whole game (`TaxPercent`) | The chapter's own rate, 0 to 5% of a town's new income by default |
| Siege window | Done: the leader moves it, once a week | No change |
| Who may build | Homesteads aren't allowed on land guilds can claim | The chapter may open its land: nobody, guild, sworn followers or anyone. What stands stays when the rule or the owner changes |
| Outlaws of the region | Nothing | A list of up to 10 names |

Region outlaws are the easiest rule to abuse, so:

- A name needs a crime or a hostile act against the guild in that region that the server has on record.
- The person is told and has 24 hours before it takes effect. It ends after 14 days.
- It bars them from stalls and building there. In the borderland and wilds, killing them earns the guild no infamy.
- It never applies in the heartland, and never to anyone in their first 7 days.

### Stewards of the ten powers

The Hearthcrown, Barrow Clans, Order of the Ashen Bell, Saltgrass Hosts, Coinsworn Companies, Netwardens, Ironhold Clans, Rootwise,
Last Ward and Wellkeepers each have one.

- **Followers have to swear to a power.** Renown is kept with all ten at once and nothing says which one a player belongs to. A new
  oath, one at a time and changed at most every 28 days, answers that. A guild swears too.
- **To stand:** renown 75 with that power. **To vote:** renown 25, sworn before the election opened.
- **Two edicts at a time:**
  - *Favour:* up to 25% more renown from one kind of deed, for followers.
  - *Pardon:* the power's own towns overlook one named follower's infamy for 7 days, at most 3 a term. Killing townspeople or
    guards can't be pardoned, and bounties paid by players stay.

### Crown council

In the lore the lords agreed on one thing: that none of them should sit on the empty throne. The council meets around it. A good name
in the game would be **the High Hall**.

- One seat for each power, held by a player with renown 75 or more there. Renown stops at 100, so ties go to who earned the most
  with that power during the last term. That needs a tally which isn't kept today.
- Stewards may stand, but nobody holds two offices of the realm at once.
- Everyone who may vote for a steward may vote here, for their own power's seat.
- **One law a term:** 6 of 10 votes, at least 7 present. It is published 72 hours before it starts.

| Law | What it does | Needs |
|---|---|---|
| Tax ceiling | Lowers the top of every town's and region's tax range | Law book |
| Blight levy | A share of region tax, up to 20%, goes to salt, burning crews and trenches | Rootrot spreading; public works (#74) |
| War or peace | Starts or ends one war between two powers until the term ends | Wars are fixed in `DefaultGame.ini` today; they must become saved state |
| Amnesty | Forgives infamy up to Notorious, once, for a fine | #181 |

The Coinsworn stay neutral in every war, as they are today.

## 3. How a law takes effect

One new server subsystem, `UDAGovernanceSubsystem`, keeps the **law book**: a list of edicts with kind, place, value, issuer, start
and end. Its rules are plain data with no world (`FDALawBook`), as with guilds and stalls, so tests can run them directly.

**A law never reaches into a system. Each system asks the book for its number** and uses its own setting if there is no law:

```
value = law for this place, if one is in force, else the designer's default
value = held inside the Old Law's range, then under any crown ceiling
```

It belongs in `DAGameplay`, below towns, renown and building, because all of them have to ask it.

| Edict | Asked by | Today |
|---|---|---|
| Sales tax, listing fee, stall places | `UDAStallSubsystem` through `FDAStallRules` | Tax and stall count can already differ for each town (#160). The fee is one rate for all, and places kept for a trade are new |
| Town spending | `UDATownSubsystem` (`GetMutableTreasury().Withdraw`) | The purse exists (#160); no spender |
| Region tax | `UDAGuildSubsystem::CollectTaxes` | One rate for all (#180) |
| Building rights | `UDAPlayerBuildSubsystem` | #141 |
| Curfew | `UDASettlementLawSubsystem` (#68), `UDATownGuardSubsystem` (#181) and NPC routines (#165) | New |
| Guard orders, pardons, favour, amnesty | `UDARenownSubsystem`, `UDATownGuardSubsystem` | #181 |
| Region outlaws | `UDARenownSubsystem::IsWantedBy`, plus the sanctioned kill check on `UDAInfamySubsystem` | #181 is about powers, not regions |
| War and peace | `UDABattleSubsystem::AreAtWar` rules | Config only |

Two places differ from the brief, because the code does something else:

- **Curfew isn't for `UDASpawnRegionSubsystem` (#170).** That one puts enemies in the world when a player comes near. It could read a
  crown law about outlaw camps or the Rootrot, not a town's curfew.
- **`UDAEconomySubsystem` can't hold caps.** It only counts and logs. Limits belong where the trade happens, in the stall and
  market rules; the counter then shows whether a law works.

### Settings

`UDAGovernanceSettings`, in **Project Settings > DarkAge Governance**, names a data asset with every number here, the way #187 does for
renown. Each rule is one row:

| Field | Meaning |
|---|---|
| `Default` | Used while no player has set it |
| `Min`, `Max` | The Old Law's range |
| `bPlayersMaySet` | **On by default.** Off fixes the rule at `Default`, and the game shows it as fixed |
| `Office`, `VotesNeeded` | Who owns it and how many must agree |
| `NoticeHours`, `CooldownDays` | Warning before it starts, and time before it may change again |

Terms, seats, renown needed and the voter minimum are settings too. A master switch turns governance off, and every system then runs
on its own settings as it does now.

### Saving, network, screens

- World section `DAGovernance`: law book, offices, open votes, oaths, gifts and tax paid. A damaged section is kept and refused, as
  elsewhere.
- `UDAGovernanceComponent` on the player state sends requests only: stand, vote, propose, agree. The server decides, with a rate
  limit.
- Laws are public. Votes are secret; only totals are shown.
- Laws are read at a town's notice board, and the ones in force where you stand show on the map.

## 4. What players do stays done

| What happens | Today | What changes in the world | What is missing |
|---|---|---|---|
| **A named NPC is killed** | Death is already for good, and the NPC is never replaced | The name goes on the roll of the dead and is never given to another NPC. Their shop closes and family remembers | The roll, and a check in the name generator |
| **A village is burned** | Buildings can't burn. Houses placed on the map are fixed art and never fall. NPCs can't move away | Survivors move to the nearest town of their power. Traders go round. Abandoned ground opens to the Rootrot | Fire, NPCs moving, trade routes, spreading Rootrot |
| **A Keep falls** | The region and its taxes change hands (#180) | The region leans toward the power the winning guild is sworn to | Guild oaths. Influence for each region exists already in `DAFactions` |
| **A deathward saves someone** | `TryConsumeWard` is designed, not built (#191) | The maker is written into the Hall of Deeds | See below |
| **A masterwork is made** | The Chronicle has the kind, and nothing records it | Same hall | One call from crafting |

**Hall of Deeds.** The Chronicle (`UDAChronicleSubsystem`) is saved and retold by townspeople, but holds 256 entries and then forgets.
The Hall is a second, permanent list for the few things worth keeping, shown in a building in each capital. PR #191 tells the maker
only that a ward was spent, not whose or where. The Hall must keep to that: "a ward by Aldric held", without the wearer.

**Village burning needs limits.** Only in the borderland and wilds, only in a declared war or siege, and never players' homesteads;
raids on homes are still an open question in the building design.

### The world answers to averages

Each region keeps rolling 7-day averages, like those the town ledger has for food and deaths.

| Much of this | Leads to | Limit |
|---|---|---|
| Killing of players and townspeople | More guards on duty and longer pursuit; Rootrot grows faster | Up to double, fades in 7 days |
| Trade | Shops open longer and stock more; new traders settle | Bounded by the town's food and houses |
| Hunting | Prey thins out and wolves come closer to farms | Prey comes back when left alone |
| Clearing Rootrot | Slower spread, safer roads | Never below a small remainder |
| Neglect | Roads worsen, traders stay away, ground is lost | Stops at the edge of the heartland |

Guards are living soldiers, so "more guards" has to mean more of a town's people in that trade, paid by its purse. A town that lost
its people can't defend itself. That is the point, and also the risk in section 6.

## 5. NPCs know who you are

| Reaction | Built on | Today |
|---|---|---|
| Greets you by name once you have met | NPC memory of players (`GetPlayerPerson`) and `FDADialogueContext::PlayerName`. The hints of the first-hour guide (#184) join the same greeting | Remembered; greetings don't use it. An NPC keeps 8 memories, so passers-by are forgotten, which suits it |
| Outlaws are refused | #181: a hostile power's merchants refuse, guards attack | Extend to stalls, job boards, hirelings and beds, for the accusing power's towns only |
| A master is offered new recipes | Uncapped skills (#123), harder recipes (#124) | Nobody has to learn a recipe: skill alone decides. Needs a saved list of known recipes, then offers at 100, 150 and 200 |
| People gossip about you | Rumour lines came with PR #24, as data | Nothing plays them. The branch `feature/rumours-and-news` carries them between towns; it has no pull request |
| Your laws are talked about | The same news network, as a new kind of news | New |

NPCs act on what they have heard, not on what is true. A law passed far away takes time to be known, and a false rumour can cost
someone a sale.

## 6. Keeping it fair

| Threat | Answer |
|---|---|
| One person, many accounts | One vote for each account, never each character. To vote: 14 days old, 10 hours played, and the renown or property the office asks for. **This rests on a real login, which the game doesn't have yet** |
| A guild takes every office | 2 seats in a council, one office of the realm each, and four offices won in four different ways |
| A rich player buys a town | Two of five seats, and coin can't come back out as coin |
| Rules used to hurt someone | Nothing names a person except region outlaws and pardons, both limited above |
| Taxes used to ruin a rival town | Ranges, notice, and the crown's ceiling. Sellers can walk to the next town |
| Empty offices | Away for 7 days: the next in line takes the seat. Nobody to stand: it stays empty and defaults apply |
| A bad law | It ends with its term. The next office may repeal it on its first day |
| A bad crown law | 4 seats against stop it during the 72 hours. After that, a petition by 10% of the voters forces a vote |
| Small servers | Under 20 possible voters there is no election for that office. Town councils then have trade and gift seats only |
| Killing off every town | See below |

**Towns can die out, and nothing brings them back.** There are no births and no newcomers yet, and a town whose people are dead
stays empty. A few determined killers could empty the map. Until births and moving exist (living towns, stages 5 and 6), keep
village burning off, and let town-killing be the crime the guards answer hardest.

**The strong get stronger.** Tax buys the Keep that brings in the tax. The brakes are 3 regions a guild, upkeep, and votes that
coin doesn't decide. The dashboard should also show the share of coin held by
the richest 1%, which it doesn't today.

**Death ends an office.** With permanent death (#191) an heir keeps the player's vote and property, but not the seat.

### Corruption

The server reports these to the anti-cheat ring (`SubmitReport`, #190). A score never blocks or removes anyone; a person reads it, as
that design requires.

- Votes that come in bursts from new accounts, or from accounts trading only with one another.
- A council that spends most of the purse on its own members' goods or work.
- A seat won by selling back and forth between the same two people.
- Pardons that always go to the steward's own guild.

Taking bribes, breaking promises and favouring friends are play, not cheating. The answer to those is the next election.

## 7. What this rests on

In the order it is needed. All were open on 23 December 2026.

| Order | Pull request | What it adds here |
|---|---|---|
| 1 | #160 stalls, then #163 | Player trade, town purse, tax for each town. Nothing in the council works without it |
| 2 | #68 witness law, then #181 and #187 | Whose land, who saw, renown, guards, pardons |
| 3 | #117, #141, then #180 | Guilds of 200, building, Keeps, region tax |
| 4 | #123, #124, #156, #147, #157, #158, then #173, #179, #188 | Crafted gear that is worth buying, wears out and names its maker |
| 5 | #161 | The host's save loads; offices and oaths would be lost without it |
| 6 | #165 routines | Hours for curfews and shops |
| 7 | #149 NPC building | The town's store of wood and stone for works to use |
| 8 | #190 anti-cheat | Limits on requests, reports of corruption |
| 9 | #191 permadeath | Wards for the Hall, heirs and offices |
| 10 | #184 hints | A place to tell new players that they may vote |
| 11 | #189 soul of the maker | Gear people seek out by its maker |
| 12 | #170 spawning | Where Rootrot and outlaw numbers would be read |
| 13 | #74 public works, #98 Rootrot graph | Groundwork only. #74 has contributions and honours; #98 has the network rule but no callers |

Not to be used: #91 caravans (they make 15% of their coin from nothing) and #87 rumours, which the news branch covers.

## 8. Missing pieces

Each is one pull request, most important first.

1. **The law book and offices.** `UDAGovernanceSubsystem`, settings, saving, and one real law to prove it: a town's sales tax. After
   #160.
2. **A town purse people can fill and spend.** Gifts of coin and goods, spending on works, wages, food and bounties, and region tax
   on income instead of savings. After #160 and #180.
3. **Births, newcomers and NPCs moving.** Without them each loss is for good and the world only shrinks. Village burning, new traders
   and towns that recover all wait for this.
4. **Oaths** of players and guilds to a power. Stewards, the crown council and a region's leaning need them.
5. **Coin made is counted** (`RecordFaucet`), and bounties paid from town purses. Small, and can be done now.
6. **NPC smiths leave usable gear to players**, once decision 1 is made.
7. **A login that proves who someone is.** Votes can't be trusted before it.
8. **The town council screen** and laws on the notice board.
9. **The news network** finished and opened as a pull request, with laws as news.
10. **Wars as saved state** instead of config, so the council can start and end them.
11. **Spreading Rootrot** along its network, rebuilt from #98.
12. **Greeting by name, wider refusal of outlaws, and the roll of the dead.** Three small ones.
13. **Hall of Deeds**, then masterworks and wards written into it.
14. **Recipes that have to be learned**, offered to masters.
15. **Trade routes and village burning**, last, because they need 2, 3 and 11.

## Decisions for Raioix

1. **May NPC smiths make weapons at all?** Suggested: they make tools, nails and Crude gear only, so a new player can always buy
   something and anything better comes from players.
2. **How far may taxes go?** Suggested: 15% in towns and 5% of income for regions.
3. **Is wealth a fair way to a council seat?** Suggested: yes, for 4 of 5 seats, since towns live on trade.
4. **May a guild clear its outlaws without infamy?** Suggested: yes, outside the heartland and with the limits above.
