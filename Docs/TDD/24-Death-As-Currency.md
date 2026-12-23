# 24 · Death as Currency

[TDD Overview](00-Overview.md) · [Zone Risk](08-Zone-Risk-and-Death-Loot.md) · [Combat](15-Combat.md) · Permadeath, TDD 20 ([#191]) · Forever Game, TDD 21 ([#193]) · Player Authority, TDD 22 ([#192]) · Long-Tail Progression, TDD 23 ([#195])

Death should hurt, teach, and be worth something to the world. It must never be worth something to the person who dies often.

**State: design only, no code.** Three choices are settled (see the end). Every number is a proposal and belongs in a data asset designers can edit. "Today" means on master, read
from the code on 23 December 2026; nothing was played. A PR number means written but not merged.

## In short

1. **A death costs you, and pays the world.** You lose gear, a life and, at the end, the character. What is left behind, *Shade*, can only
   buy story and remembrance.
2. **One life, one Shade.** Its size comes from how the life was lived. A hundred careless deaths are worth nothing.
3. **Deaths you come back from leave a Scar:** a mark, and a small trait that gives as much as it takes.
4. **Being new is not a fault.** The first 30 hours in each dangerous tier are cheaper. After that, being unready costs full price.
5. **Every death explains itself.** Ten seconds of replay show what killed you, with the numbers.

The test for any later idea: **would a player ever be glad to die again?** If yes, it doesn't go in.

---

## 1. What a death costs

Two rules are settled and only repeated here:

- **Gear carried and worn is lost,** by the zone's drop rules, and all of it at a final death.
- **The heir** loses the practice levels and keeps the study branches, less the top rank in each. (Option C in TDD 23. The family name, house, plots, bank, stalls
  and guild place stay, as decided for [#191].)

| Where | Gear | Life | Scar | If it is final |
|---|---|---|---|---|
| **Heartland** | Nothing drops | None | None | Never final |
| **Borderland** | Half the bag, a quarter of what is worn | One of three | One | On the last life |
| **Wilds** | Everything | The character, unless a deathward holds | One, if the ward holds | Every time |
| **First 30 hours in the tier** | As above | See section 4 | None | Heir keeps the top ranks too |

Zones and lives are TDD 08 and [#191]. Both [#191] and [#193] suggest "last life" in the wilds for the first playtest. Everything below works with either rule.

**Is it painful enough?** Yes, and mostly through things that already exist: gear someone had to make, a life that takes a week to return, and at the end every
level. Shade and Scars add no pain on top. They decide what the pain is *for*.

### Unready, outmatched or new

| The death | How the server knows | What changes |
|---|---|---|
| **New here** | Hours in this tier below the shield | Section 4 |
| **Unready or outplayed** | The normal case, including walking into something far too strong | Full price |
| **Outmatched by a player** | The killer's power is far above the victim's: `PowerGap` in `FDAPlayerDeathEvent` | No Scar; the killer earns more infamy. Gear and life are still lost |

Picking a fight with an enemy above you is a choice, and it is charged as one. Being hunted by a player twice your strength teaches nothing, so it leaves no mark.
The power gap may be unset (`bHasPowerGap`); then the normal case applies.

---

## 2. Shade

When a character dies for good, the Order closes their page in the Record (TDD 23). What the life left behind is written at the foot: its **Shade**.

### How much

One lump, once, at the final death. It measures the life and ignores the number and manner of deaths.

| Part | Up to | Full when |
|---|---|---|
| Years lived | 40 | 360 real days since the character was made |
| Works | 30 | 30 marked pieces are in use by 30 different players |
| People | 30 | 30 different players were helped: raised when downed, escorted, supplied, mentored |
| **Total** | **100** | |

- **Below 20 there is no Shade.** The page, the name on the roll and the maker's marks remain for everyone, whatever the length of life. A short life isn't mocked; it just has nothing to spend.
- "Different players" means different accounts, outside the dead player's own.
- *How* someone died adds nothing. If a heroic end paid more, people would stage them.

### What it buys

Each can be bought once for each life. The four cost 120 and no life has more than 100, so **something always goes unsaid**. That choice is the point.

| Use | Cost | Who asks | What it does |
|---|---|---|---|
| **A stone** | 40 | The heir | A memorial in one town, for ever: name, years, one line. It adds to that town's name (below) |
| **A name in the bell** | 40 | A ward-maker, with the heir's consent | Written into one bell-ward for one named person. See the box below |
| **A page in the Chronicle** | 20 | A chronicler NPC | A full entry anyone in the world can read, under the family's name, beside those of earlier generations |
| **A seal** | 20 | The heir | One chosen work of the dead reads "sealed by Edda's fall", with one line, for ever |

- **The heir directs it but doesn't own it.** Shade sits on the dead character's page. It can't be moved, saved up, added to another life's, given or sold.
- **It doesn't run out.** Nobody has to decide on the day of a loss.
- **The seal is only for one piece.** Every work of a dead maker already says so for free (TDD 21: "by Edda, who fell at Saint's Rest"). The seal marks the one they would have chosen.
  It changes no stats and stays when a trader strips the mark ([#188]).
- **The Chronicle shows the family, not the account.** The server uses the account to link the lines. Players see only a family name, so a second character someone keeps private stays private.

> **A name in the bell: the one exception.** Everywhere else Shade touches no odds. Here it adds **5 points** to a ward's save chance, so these limits come with it:
>
> - The wearer is named when it is made and nobody else can use it. The wearer can't be of the dead player's account or house.
> - The ward still costs everything it cost before: fee, trophy, catalysts, song, the maker's one place in the queue. Shade replaces none of it.
> - One name in a ward, one ward for a life. The ceiling stays at 95%.
> - The same dead can't also be the ward's named pyre, which [#191] already counts for up to 25 points.
>
> So **your own death can never protect you.** It can only protect somebody else. A switch (`bInscriptionAddsChance`) turns the 5 points off and leaves the name.

### What a stone does for a town

A town gets a new number, its **name**: how far it is spoken of. It draws settlers and travelling traders. It doesn't change prices, taxes, guards or any player's renown.

- **Only the town's five greatest stones count.** A sixth adds something only if that life was greater than one of the five. A town of a hundred graves is no more famous
  than a town of five good ones, so nobody gains from more funerals.
- The gain comes once, when the stone is raised. The stone stays for ever, even if the town falls.
- **Left out on purpose:** a stone that lets a town or an heir *buy* renown. Renown moves prices, guards and who may hold office ([#181], [#192]), so that would be power bought with a death.

---

## 3. Scars

A Scar comes from a death you returned from: one that cost a life in the borderland, or one a deathward turned aside. The way you died offers two; you pick one.

| Scar | Offered after | Takes | Gives |
|---|---|---|---|
| **Trembling hand** | Death by blade or blow | Critical chance ×0.95 | Parry window ×1.10 (0.20 s to 0.22 s) |
| **Ash in the lungs** | Fire, smoke or Rootrot | Stamina returns 5% slower | 15% less fire damage ([#178]) |
| **Weighted dreams** | Bleeding out alone | Food and salves heal 10% less ([#135]) | 3 s longer before you bleed out (20 s to 23 s) |
| **Set shoulder** | A broken guard | Heavy attacks 5% slower | Blocking costs 8% less stamina |
| **Arrow-shy** | Arrows | Bow draw 5% slower | 8% less damage from arrows |
| **Bad landing** | A fall | Sprinting costs 5% more | 25% less damage from falls |

- **Sideways, never up.** A duellist wants the trembling hand and an archer doesn't. Before a Scar ships, a simulated fight between equals with and without it must stay
  within 1 point of even.
- **No Scar touches skill gain, coin, loot or crafting.** The brief gave *Weighted dreams* 10% more XP from hard fights. That is permanent growth bought with a death, so it was swapped.
- **Everyone can see them.** On the body, and by name when inspected: "Ash in the lungs, from the burning of Reedhollow." The mark on the body can be switched off by its owner; the name stays.

### Three at most

A fourth means letting one go. The player chooses which, and swears a vow at a house of the Order to forget it. **The vow takes 5% of the best practice skill's level.** That can be
earned back by playing. Study ranks are never taken, because waiting can't be earned back.

So the first three deaths give a character its face. Every one after that costs levels. **That is what keeps dying often from ever paying.**

### Nobody dies to collect one

- It costs a life and half a bag each time, and lives come back one a week.
- One new Scar in 7 real days at most. Deaths in between cost everything else and leave no mark.
- The cause limits the choice, so a wanted Scar can't simply be ordered.
- Death at the hands of the same player twice in 30 days, or of a party or guild member, leaves none.

---

## 4. The novice shield

**The first 30 hours played in each dangerous tier** (range 20 to 40). Borderland and wilds have a clock each, which runs only while the player is there and active.

| | Under the shield | After |
|---|---|---|
| Gear | Lost by the zone's rules | Same |
| Scar | None | One |
| Borderland death | **Takes no life** | Takes a life |
| Wilds death | **Takes a life**; final only on the last | Final |
| Heir | Keeps the top ranks | Loses the top rank in each branch |

- **Gear still drops.** A death with no cost teaches nothing, and gear is what a newcomer can replace.
- **Why lives are covered too** (decided for the borderland, proposed for the wilds). Skipping the Scar and the branch loss alone would still let a newcomer lose the character while learning, which is what this is meant to prevent.
- **It belongs to the player, not the character.** Inexperience is the person's. A veteran's heir doesn't get 30 new hours, nor does a second character. TDD 21 has the same rule for its protection.
- **Nobody else can see it,** and the killer's loot is the same, so there is nothing to hunt or avoid. The player sees a small line on the map: "Learning the borderland: 12 h left."
- **Attacking another player first suspends it** for an hour, so it can't be used as armour for raiding.
- It is separate from TDD 21's 10 hours of not being attacked at all.

---

## 5. The Lesson Replay

On waking, the player is offered the last ten seconds before they went down.

```
 THE LESSON                                    slowed to half speed   [skip] [again]
 -----------------------------------------------------------------------------------
  -6.2 s   Heavy swing, blocked       guard cost 31 stamina        stamina 38 -> 7
  -4.0 s   You dodged                 no stamina left              dodge refused
  -3.1 s   Heavy swing, landed        64 dmg x1.5 posture broken   health 121 -> 25
  -1.4 s   Light swing, landed        29                           health 25 -> 0
 -----------------------------------------------------------------------------------
  Blocking the first blow left you too tired to dodge the second. Dodging it costs less.
```

- **One sentence, always about something you could do.** Picked from a fixed list by rules (out of stamina, no guard raised, hit from behind, wrong resistance, far weaker than the foe, outnumbered).
  If no rule fits, it says nothing rather than guess.
- **It is shown from real records, not video.** The server sends positions and hits; the player's own machine acts them out with ghosts.
- **It starts when you went down, not when you died.** Downed players bleed for 20 seconds, so the last ten seconds before death would show someone lying still.
- **Skippable at once,** and kept in the Record so it can be watched later. After a final death it isn't pushed on anyone: it waits on the dead character's page.

| Setting | Default |
|---|---|
| Against enemies and the world | On |
| Against players | **Off.** Each player can turn it on for themselves |
| Length, speed, bodies shown | 10 s, half speed, 8 nearest |

**In fights with players it must not become a spy.** It shows only bodies the victim's machine had already been sent, and only what each hit did to *you*. The opponent's stamina, gear bonuses and skill are left out,
and an unseen archer stays unseen. That also makes it safe for staff to use when a death is disputed.

### What records it

**The brief expected [#190] to be recording this already. It isn't.** [#190] has a ring of cheat *reports*, and a plan (step 6, not built) to keep about 200 ms of positions for each player.
So the replay needs a recorder, and [#190] should use the same one:

- **One body history on the server:** 10 s of position, facing and pose at 10 samples a second, about 16 bytes each. Each body is recorded once, however many people are near. Lag compensation needs finer samples, but only for its last 200 ms.
- **One hit log:** the outcome of `FDACombatHits::ServerApply` with its numbers. [#175] already reports each hit from there. The multipliers (crit, armour, posture) are worked out in
  `UDAExecCalc_Damage` and have to be passed along.
- **Size:** 400 bodies × 100 samples × 16 bytes = 640 KB on the server. One replay is about 18 KB, sent once. Processor time is unmeasured; the target is to fit inside [#190]'s 2% budget.

---

## 6. The loop of loops

```mermaid
flowchart TD
    Hit["Hit · 0.5 s"] --> Fight["Fight · 30 s"]
    Fight -->|won| Spoils["Trophy, hides, wear on the blade"]
    Fight -->|lost| Death(("DEATH"))
    Death --> Lesson["The Lesson · 10 s"]
    Lesson --> Back["Scar chosen, wake in town"]
    Back -->|revenge, or another road| Fight
    Back --> Craft["Craft or mend · 5 min"]
    Spoils --> Craft
    Craft --> Trade["Trade · stalls"]
    Trade --> Run["Dungeon run · 1 h"]
    Run --> Fight
    Trade --> Siege["Keep siege · daily window"]
    Siege --> Fight

    Death -->|for good| Record["The Record closes"]
    Record --> Heir["The heir takes the house"]
    Heir --> Craft
    Record --> Shade["Shade · one life, once"]
    Shade --> Stone["Stone"]
    Shade --> Page["Chronicle page"]
    Shade --> Seal["Sealed work"]
    Shade --> Bell["Name in a bell"]

    Stone --> Town["The town's name grows"]
    Town --> People["Settlers and traders come"]
    People --> Tax["Trade and tax"]
    Trade --> Tax
    Tax --> Council["Council seats and laws"]
    Council --> Economy["Prices, works, guards"]
    Economy --> Trade
    Economy --> Wards["Coin and goods for deathwards"]
    Bell --> Wards
    Wards -->|someone lives who would have died| Fight
    Seal --> Trade
    Page --> Heir
```

There are two circles. The **small** one turns in minutes: fight, fall, learn, mend, go again. The **great** one turns in months: a life ends, a town grows, laws change, wards are made,
and a stranger walks away from a fight that would have killed them. **Death is the only door between them.** That is why it can't be made cheap, and why it can't be made pointless.

### Every layer, and what it hands up

| Span | Loop | What it hands to the next | State |
|---|---|---|---|
| 0.5 s | A hit | Something felt, and a number to learn from | [#175] |
| 30 s | A fight | Spoils, or a death | Today |
| 10 min | Death, lesson, Scar, return | A reason to go back, and gear to replace | Missing |
| 5 min | Craft and mend | A piece with a name on it | [#156], [#157], [#173], [#179] |
| 1 h | A session: market and a dungeon run | Trophies only a crafter can use | [#160], [#167] |
| 1 day | Four dawns and a siege window | Ground won, tax, a promise for tomorrow | [#165], [#180] |
| 1 week | A world season: prices shift, a life returns, the Rootrot moves | A region in need | Prices in part; Rootrot missing |
| 1 month | A world year: guild ladder, season rules | A title, a line in the Chronicle | Ladder missing |
| 91 days | A crown council term | A law everyone lives under | [#192], design |
| 1 year | A new land | A place with no names on it yet | [#193], design |
| 4 to 5 years | An era | What the Chronicle says happened decides how it opens | [#193], design |
| 10 years | The Hall of the Fallen | Families whose names are older than most players' accounts | Missing |

**Where this differs from the brief**

- A market *tick* doesn't exist: orders match as they arrive (TDD 23). The weekly beat is the season.
- An era lasts 4 to 5 years and a new land comes yearly (TDD 21), so the decade sits above the era.
- Renown doesn't choose the town council. Three of its five seats come from trade and votes and two from gifts, and renown opens the offices above it ([#192]). So a stone works through trade: it draws people, people trade, and trade fills the purse and the seats.

### Could the great circle run away?

*More deaths, more fame, more wards* would be the wrong machine. It is cut in four places: Shade ignores the number of deaths, only five stones count, wards stay capped for each server ([#191]), and
a name in a bell can't help its own house. More deaths make a town poorer, since the dead were its smiths and buyers.

---

## 7. Why someone must play this: three hooks

**1. "I know exactly why, and I can fix it."** *The Lesson Replay.* Most games answer a death with a menu, and the player fills the silence with "lag" or "unfair". Here the answer is on screen before the
anger has settled, and it is about something in their hands. Losing then turns into a plan, and a plan is the best reason to press on instead of logging out. It is the strongest of the three because **everyone meets it, on
the first evening, alone, with no other player needed.**

**2. "I was here, and it shows."** *The stone, the page and the seal.* In other games a dead character is a deleted file. Here strangers buy a blade sealed by someone's fall, stop at a stone, and
hear a townsman speak a name. Having to leave one of the four things undone makes the farewell a real decision, and the heir begins with an errand that matters. It holds the people most at risk of leaving: those who have just lost a year's work.

**3. "Someone who is dead wanted me to live."** *The name in the bell.* The blow lands, the bell rings, and the screen gives a name you may never have met. It turns a dice roll into a debt to a person. It
is the story players will tell outside the game, and the reverse is as strong: a dead player's friends learn that the name held.

Two honest limits on the third:

- **It is rare.** At most about 209 wards a year are made on a server, and only some carry a name. It draws people by being told, not by happening to them. The first two hooks have to carry the ordinary week.
- **The game must not overclaim.** With a 58% ward raised to 63%, the name decides 5 rolls in 100, about 1 save in 13. The server knows which. Then it says "Edda's name held the door." Otherwise it says "The bell rang, with Edda's name in it."
  [#191] never tells the maker whose life was saved or where, and the friends of the dead get no more than that.

**The feeling under all three is the border.** "Die here enough and you are gone", said aloud before you cross, gives the other three their weight. No replay or stone would matter in a game where nothing could be lost.

None of these rest on streaks, chores or fear of missing a day. TDD 21's list of what we won't do applies here in full.

---

## 8. Guardrails

| Risk | Rule |
|---|---|
| **Farming final deaths** with throwaway characters | No Shade under 20 points; a month-old character with no works and no friends has about 3. At most one Shade for an account in 90 days. (The brief asked for a cooldown on each character, but a character dies for good only once, so it has to sit on the account.) |
| **Farming ordinary deaths** | They give no Shade. Scars: one a week, sideways, and past three they cost levels |
| **Heirs getting rich on ancestors** | Shade stays on the dead character's page. It never becomes the heir's, and two lives can't be combined |
| **Shade as money** | It can't be traded, listed, priced or turned into coin. It never pays for a ward, a life, gear, stats, skill or renown |
| **Selling consent for the bell** | Players can still pay each other quietly for a name, and no rule fully stops that. It is worth 5 points on something with a full price already, once a life. If a trade in names appears, turn the points off |
| **Real money** | The game earns from its price and a subscription only. No Shade, stones, Scars, vows, shield hours or replays for sale, not even as looks |
| **Dying to clear a bad name** | As TDD 23 warns: a share of infamy passes to the house |
| **Deaths that were our fault** | Deaths near a stall or disconnect aren't final ([#191]) and leave no Scar. An admin restore takes back the Shade and everything bought with it |
| **Cruel or abusive epitaphs** | Lines are built from set phrases at first. Free text needs a filter and a report button |
| **Grief** | No countdown, no prompt to spend, no message that a page is "waiting" |

**How we find out it is wrong.** Watch *death to churn* from TDD 21, split by shield, Scar and final. Also watch deaths for each player-hour over a player's first 100 hours: it should fall. If it *rises* for anyone, something here pays for dying.

---

## 9. What this changes elsewhere

These need a change to match:

| Where | Change |
|---|---|
| TDD 20 ([#191]) | **Decided, and must ship with the Scars.** Its Scar takes 1% off every attribute, up to 5. These replace it: set `ScarStatLoss` to 0 and retire `MaxCostlyScars` in `UDAPermadeathSettings`. Until Scars are built a saved life leaves a mark with no stat loss, so the flat loss is never live. Losses that add up fall hardest on people who are still learning. The rust bite, the Order's mark and the 24-hour study pause stay as the price of a saved life |
| TDD 20 ([#191]) | The shield in both tiers, and "skills are gone" becomes the heir rule above |
| TDD 23 ([#195]) | `HeirBranchRule` is C, and the shield skips it |
| TDD 19 ([#190]) | Step 6 shares the body history |

---

## 10. What has to land first

Ranked by how much rests on each.

| # | Piece | Why here | Rests on | Size |
|---|---|---|---|---|
| **1** | **Lives and wards that work and are saved** ([#191] steps 1 and 2) | Without them there is no death to return from and none that is final | [#123] to [#188], as [#191] is stacked on them | Large |
| **2** | **The Record:** one permanent store, the heir, and an admin restore ([#191] step 3) | Shade, stones, seals and old replays all live on a page. It is also the Hall of the Fallen: build one | 1 | Large |
| **3** | **Body history, hit log and the Lesson Replay** | The strongest hook, and it **needs none of the others**, so it can start now beside 1 | Combat (today), numbers from [#175] | Medium |
| **4** | **Death signals:** the event log of TDD 21 | Without it nobody can tell whether any of this keeps people or loses them | Nothing | Small |
| 5 | Hours for each tier, and the shield | Must be on before the first final death | 1 | Small |
| 6 | Scars, and the vow, **with #191's flat stat loss removed in the same change** | Needs lives to count and somewhere to save | 1; [#178] and [#135] for two of them | Medium |
| 7 | **A way to write to the Chronicle for ever** | Today it keeps 256 entries, drops the oldest and has no kind for a death | 2 | Small |
| 8 | Shade, with the page, the seal and the stone | The first three uses | 2, 7, [#173] | Medium |
| 9 | The name in the bell | Needs real wards to write in | 8, [#191] step 4 | Small |
| 10 | A town's name that draws people | Closes the great circle. Settlers can't move yet | 8, living towns' births and moving, [#160], [#192] | Large |

**Don't switch on permanent death before 1 to 5.** Each of the rest can follow on its own.

## Decided by Raioix, 23 December 2026

1. **A dead player's name adds to a stranger's ward.** The 5 points and the limits in section 2 are still numbers to tune.
2. **Under the shield, a borderland death takes no life.**
3. **These Scars replace the flat 1% attribute loss** of [#191]. The two must ship together (section 9).

Still a proposal: that a shielded death in the *wilds* takes a life instead of the character.

## Tests

None: this page adds no behaviour. The first ones to write, with their pieces: the same life gives the same Shade however many times it died; no path moves Shade into coin, gear, skill or renown;
a fourth Scar always costs levels; a replay never contains a body the victim wasn't sent.

[#123]: https://github.com/Raio-Core/DA/pull/123
[#135]: https://github.com/Raio-Core/DA/pull/135
[#156]: https://github.com/Raio-Core/DA/pull/156
[#157]: https://github.com/Raio-Core/DA/pull/157
[#160]: https://github.com/Raio-Core/DA/pull/160
[#165]: https://github.com/Raio-Core/DA/pull/165
[#167]: https://github.com/Raio-Core/DA/pull/167
[#173]: https://github.com/Raio-Core/DA/pull/173
[#175]: https://github.com/Raio-Core/DA/pull/175
[#178]: https://github.com/Raio-Core/DA/pull/178
[#179]: https://github.com/Raio-Core/DA/pull/179
[#180]: https://github.com/Raio-Core/DA/pull/180
[#181]: https://github.com/Raio-Core/DA/pull/181
[#188]: https://github.com/Raio-Core/DA/pull/188
[#190]: https://github.com/Raio-Core/DA/pull/190
[#191]: https://github.com/Raio-Core/DA/pull/191
[#192]: https://github.com/Raio-Core/DA/pull/192
[#193]: https://github.com/Raio-Core/DA/pull/193
[#195]: https://github.com/Raio-Core/DA/pull/195
