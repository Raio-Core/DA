# Justice: Crimes, Jail and Prison

[← Infamy and Bounties](09-Infamy-and-Bounties.md) | [TDD Overview](00-Overview.md)

The law in DarkAge should feel like part of the world, not a timer. A thief and a killer are different people to a
town, so the world remembers **what kind of crime** someone committed, locks them up in **jail** for lesser crimes or
**prison** for serious ones, gives prisoners **plenty to do**, and lets prison open the door to the **underworld**.

Raioix's rules for it (Dec 24):

- A sentence is served **online only**. Logging out never serves time.
- The world reacts to the **kind** of crime: being jailed for theft leads to different reactions, quests and character
  arcs than being imprisoned for murder.
- **Jail** is for lesser crimes, with short sentences and a little to do. **Prison** is for serious crimes, with longer
  sentences and far more to do.
- Prisoners should never be bored, and prison ties into the underworld.

This page covers the whole design and marks what the first slice builds (**Built**) and what comes later (**Later**).
Open questions are collected at the end.

## Crime kinds

| Kind | Severity | Infamy for one ordinary crime | Locked up in | Sentence x | Examples |
| --- | --- | --- | --- | --- | --- |
| Trespass | 1 | 5 | Jail | 0.75 | Through a shut gate, into a private house or field |
| Theft | 3 | 15 | Jail | 1.0 | A stall, a house, a pocket, a player's pack |
| Assault | 5 | 25 | Prison | 1.25 | Hurting someone who lived |
| Murder | 8 | (kill rules) | Prison | 1.5 | Every player kill that earns infamy |
| Unknown | 3 | 10 | Jail | 1.0 | Crimes from saves made before kinds were kept |

**Built.** `EDACrimeKind` and `FDAJusticeRules::Crimes` (in `FDAInfamyRules::Justice`, so the same rules asset tunes all
of the law). Kills keep the existing weaker-victim and zone infamy and are recorded as Murder. Other crimes use the
kind's `BaseInfamy` times a magnitude (a fortune stolen counts as at most `MaxMagnitude` ordinary thefts), scaled by town
(x1.5), market day (x2) and the season, exactly like kills.

**Where crimes come from.** Systems that see a crime call `UDAInfamySubsystem::RecordCrime(Offender, Victim, Kind,
Magnitude, Location, Witnessing)` on the server. Nothing a client sends becomes a crime. A crime in a town is always
seen. Elsewhere the caller says whether anyone saw it; unseen crimes wait as pending crimes and need a report, exactly
like unseen kills. The victim can be empty (an NPC or a shop).

**Later.** Hook the sources: theft from player remains in safe zones (`DALootContainer`), from NPC stalls and homes, and
from guild stores; trespass at gates that `IsLockedOutOf` shuts; assault from hostile hits that don't end in a kill. Add
kinds as they come up (arson, poaching, smuggling, desertion), each new kind at the end of the enum.

## What the law remembers

Three records, all saved in the `DAInfamy` world section (version 4; versions 1 to 3 still load):

1. **Per land, the worst crime still owed** (`FDAInfamyRecord::WorstCrimeByLand`). It sits beside the per-land infamy
   shares from PR 68 and is forgotten when that land's share is paid off. It decides jail or prison and what the
   sentence is for.
2. **Pending crimes keep their kind**, so a theft reported later is still a theft. Old pending crimes load as murder,
   because before this only kills were crimes.
3. **The criminal history** (`FDACriminalHistory`, `FDAInfamyLedger::Histories`): crimes of each kind the law learned
   of, sentences served by kind, jail and prison terms, time served and **underworld standing**. Unlike infamy it is
   **never forgotten** when infamy reaches zero. A town remembers the thief it locked up.
   `GetKnownFor` says what someone is known as: each kind weighs its severity, and a served sentence counts twice a known
   crime, so one murder outweighs a couple of thefts but ten thefts still make you a thief.

## Jail or prison

Asking to be locked up gets whichever the crimes call for (`FDAInfamyLedger::ChooseConfinement`):

- **Prison** when the worst crime owed in that land is at least `PrisonMinSeverity` (5, assault) or the infamy is at
  least `PrisonMinInfamy` (300, many small crimes add up).
- **Jail** otherwise.

| | Jail | Prison |
| --- | --- | --- |
| Rate | 6 s a point (`JailSecondsPerInfamy`) | 18 s a point (`PrisonSecondsPerInfamy`) |
| Crime multiplier | Yes | Yes |
| Shortest | none | 30 min (`MinPrisonSeconds`) |
| Longest | 4 h (`MaxSentenceSeconds`) | 12 h (`MaxPrisonSeconds`) |
| Example: 60 infamy of theft | 6 min | (theft isn't prison) |
| Example: 120 infamy of murder | (murder isn't jail) | 54 min |
| Hindered instead | Allowed | Refused (`bAllowHinderedForPrisonCrimes` off) |

Time counts only **online** and **in place**: the server serves sentences only for players who are connected, and only
while they stand inside a town of the sentence's land. Logging out stops the clock. This was already true in PR 68 and is
kept for prison.

**Built.** `EDASentenceKind::Prison`, `ChooseConfinement`, the rates, floor and cap, `TooSeriousForHindered`, and the
redemption quote now says where they would be locked up and for how long. `bEnablePrison` off goes back to jail only.

**Later.** Prisons as places. Until prison sites are placed in the editor, prison counts in the same place as jail (a
town of that land). Then: a prison site per faction (Hearthcrown fortress gaol, Barrow pit, Ashen Bell penitent cells),
the prisoner moved there when the sentence starts, kept inside its walls, and their gear held by the keepers. Jail cells
in each town with a lockup.

## Things to do inside

Activities are data (`FDASentenceActivity` in `FDAJusticeRules::Activities`), so designers add more without code. The
client only asks to start or stop one (`UDAInfamyComponent::RequestSentenceActivity`). The server measures every second
spent at it, online and in place, inside `ServeSentence`. Each activity can:

- take **extra time off** per second (`ExtraSecondsPerSecond`); across the whole sentence activities can cut at most
  `MaxActivityReductionShare` (half), so part of every sentence is always served in full;
- earn **underworld standing** per hour (`UnderworldPerHour`), kept on the criminal history after release.

| Activity | Jail | Prison | Time off | Underworld | Notes |
| --- | --- | --- | --- | --- | --- |
| Scrub the cells (`Jail_Chores`) | Yes | | +0.25 s/s | | Honest work, a little faster |
| Dice with the drunks (`Jail_Dice`) | Yes | | | 0.5/h | A first taste |
| Break stone in the quarry (`Prison_Quarry`) | | Yes | +0.5 s/s | | Hard labour, the fastest way out |
| Work the prison workshop (`Prison_Workshop`) | | Yes | +0.25 s/s | 0.5/h | Later: real crafting with prison-only recipes |
| Play cards for scrip (`Prison_Cards`) | | Yes | | 2/h | Later: a scrip economy and wagers |
| Fight in the yard (`Prison_YardFights`) | | Yes | | 3/h | Later: real fights, standing, wagers |
| Run goods past the guards (`Prison_Smuggling`) | | Yes | | 5/h | Later: risk of being caught (time added) |
| Keep company with the right people (`Prison_Contacts`) | | Yes | | 4/h | Later: named contacts who give underworld quests |

**Built.** The framework: activities as data, start and stop requests, server timing, the time-off cap, underworld
standing, and the jail and prison lists above with placeholder numbers.

**Later.**

- **Crafting.** Prison-only recipes at a prison workbench (each with a station and a skill, as every recipe must have).
  Items made inside stay inside unless smuggled out.
- **Gambling.** Prison scrip as a currency that exists only inside; dice and cards against NPC prisoners and other
  players. Scrip never turns into coin except through the underworld.
- **Fights.** Unarmed yard fights against NPC prisoners and other players, ranked; winning raises standing, losing costs
  scrip. No infamy for yard fights.
- **Smuggling.** Moving goods for gangs; a guard check each run that can add time or put you in solitary.
- **Gangs.** Two or three prison gangs per prison with their own standing. Joining one opens its jobs and closes the
  rival's.
- **Escape.** Long, risky multi-step jobs (a tool, a guard bribed, a night). Success sets the prisoner free with the rest
  of the sentence still owed, a raised bounty and an escaped-prisoner tag; failure adds time.
- **Visitors and letters.** Friends and guildmates can visit and pass small things in, at a risk.
- **Solitary.** A punishment cell with nothing to do, for being caught smuggling or fighting a guard.

## The world reacts

Three server events carry the kind of crime to every system that cares:

| Event | When | Carries |
| --- | --- | --- |
| `OnCrimeKnownNative` | A crime of any kind reaches the law (seen, reported or found out) | Offender, victim, kind, land, infamy, how the law heard |
| `OnSentenceStartedNative` | A sentence starts | Jail, prison or hindered, and what for |
| `OnSentenceEndedNative` | A sentence is served | The sentence and the history including it |

Plus `UDAInfamySubsystem::GetKnownFor(Player)` and `GetCriminalHistory(Player)` for anything that asks later.

**Built.** The events, `GetKnownFor` and the history. No listeners yet.

**Later**, by system:

- **NPC memory and rumour** (`FDANpcSocialSystem`): `OnSentenceStarted` puts a fact into the region's memory ("jailed
  for theft", "sent to prison for murder"), so gossip spreads it and degrades it like any rumour: a thief jailed twice
  may be retold as a killer. Needs an `Imprisoned` fact kind with the crime kind on it. `EDAFactKind` already has
  Killed, Assaulted and Robbed for the crimes themselves.
- **Greetings and prices** (`DANpcAttentionComponent`, shops): known thieves are watched in shops, may be refused or pay
  more; known killers get fear or hatred, guards follow them; someone who served their time in jail is "the one who did
  their time"; a released murderer is still a murderer.
- **Faction standing:** a crime in a faction's land lowers standing with that faction by its severity; serving the
  sentence there restores part of it, escaping lowers it further.
- **Quests and arcs:** theft opens a path of restitution (pay back the victim, work for the merchant you robbed, or go
  further into the thieves' world); murder opens the victim's family (vengeance, blood-price, forgiveness), and a
  released prisoner who made contacts gets underworld work. Quests read `GetKnownFor`, the history counts and
  underworld standing.
- **Bounty hunters** treat escaped prisoners as fair game.

## Prison and the underworld

Underworld standing (built, it only grows for now) is the thread between prison and the criminal side of the world:

1. Standing from prison activities opens **contacts**: named NPCs who remember you from inside.
2. Contacts give **underworld jobs** after release: fencing stolen goods, smuggling, safehouses, forged papers that
   lower lockout, and work for the gangs met in prison.
3. The underworld has its own **economy**: fences buy what honest shops won't, scrip turns into coin there, and
   smuggled prison goods sell outside.
4. High standing could open **thieves' guild** membership, hideouts in towns and a place to lie low while wanted.

## Server pieces (first slice)

| Piece | Where | Job |
| --- | --- | --- |
| `EDACrimeKind`, `FDACrimeKindRules`, `FDASentenceActivity`, `FDAJusticeRules`, `FDACriminalHistory` | `Infamy/DAJusticeTypes.h` | Crime kinds, sentencing rules, activities, history |
| `FDAInfamyRules::Justice` | `Infamy/DAInfamyTypes.h` | All justice tuning in the infamy rules asset |
| `FDAInfamyRecord::WorstCrimeByLand` | `Infamy/DAInfamyTypes.h` | Worst crime behind each land's share |
| `FDACrimeReport`, `ResolveCrime`, `ChooseConfinement`, `SetSentenceActivity`, `Histories` | `Infamy/DAInfamyLedger.h` | Pure rules |
| `RecordCrime`, `SetSentenceActivity`, `GetKnownFor`, the three events | `Infamy/DAInfamySubsystem.h` | Server entry points |
| `RequestSentenceActivity` | `Infamy/DAInfamyComponent.h` | Client request (intent only) |
| `DAInfamy` section version 4 | `Persistence/DAInfamyPersistence.*` | Saves kinds, sentence details and histories |

Tests: `DA.Gameplay.Justice` (rules, crime kinds, jail or prison, activities and the cap, known-for, saving and old
saves).

## Second slice: crimes in play and the world reacting

**Built** (unbuilt in Unreal, like the first slice):

- **Assault between players:** the first hostile hit starts a fight (as self-defence already tracked). Where hurting
  someone is a crime (a town, or outside the full-loot wilds, never on an outlaw or in a siege), the fight is marked,
  and if it goes quiet without a kill (`AggressionExpirySeconds`, 5 minutes) it becomes assault. A kill ends the fight
  first, so it is murder instead, never both. `FDAJusticeRules::bAssaultEnabled`, `bAssaultInWilds`.
- **Assault on villagers:** a player's hit on a simulation NPC is assault against that NPC, once per pair every
  `AssaultCooldownSeconds` (2 minutes). Killing villagers is not a crime yet.
- **Theft from remains in town:** taking from someone else's remains inside a town is theft, a magnitude per stack.
  The victim, the killer's window and either side's party or guild are exempt. `bTheftFromRemainsInTown`.
- **Pickpocketing villagers:** `UDAInteractionComponent::RequestSteal(Target)` (its own input; no key or screen yet).
  The server checks range and liveness as for any use, then judges the try as a contest (`FDAPickpocket`, rules in
  `FDAPickpocketRules` under DarkAge Simulation settings, every weight tunable). No flat chances:
  - **Thief:** the new **Pickpocketing** skill (most of it), Acrobatics, Haggling as patter when the mark faces you,
    and underworld standing. Gear and body cost points: armour noise by class, a heavy load, running up, a weapon in
    hand, a long reach. Crouching helps from behind and looks odd from the front.
  - **Scene (measured by the villager's body):** approach angle (behind best), the mark walking past (a jostle), how
    many people are about (cover) and how many watchful ones (soldiers), market day, light (daylight, moon, town
    lamps) and weather (fog and storm hide most, blending as weather turns).
  - **Mark:** archetype `Vigilance` (soldiers 0.8, labourers -0.3), shopkeepers, standing, how full the purse is,
    resting or working, tired, hungry, frightened (more alert), grieving, drunk (ready for taverns), and what they
    believe about this player: thief, brute, served time, hurt their kin, friend or foe, infamy tier, known record.
  - **Wariness:** each try leaves the mark warier and the thief's name in the square's mouth; both fade with a
    5-minute half-life. A 3-second spam guard per pair is the only hard limit.
  - **Outcome:** the margin between the two sides runs through two logistic curves: a clean lift, a fumble (nothing
    taken, unnoticed) or a caught hand (a theft for the law). The share taken grows smoothly with the margin, and the
    most one hand holds grows with the skill (15 to 120 coins). Rolls are server side; the pure rules are tested with
    fixed rolls.
  - **Learning:** every try trains Pickpocketing (clean fully, caught 75%, fumbled 50%), and the skill system's
    challenge is the level that would make that try a coin toss, so harder marks teach more and easy ones nothing.
- **Every crime goes through the witnesses:** the NPC witness source now takes the crime kind, so a theft is
  remembered and gossiped as a robbery, an assault as an attack, a killing as a killing, against a player or an NPC.
  Rumour checks for unreported crimes use the same kind.
- **Sentences are village news:** when someone is locked up, the town that did it remembers (`Jailed` or `Imprisoned`
  facts) and gossip spreads it.
- **Greetings by crime type:** villagers who believe the player robbed someone are **Watchful**; who believe an attack,
  Wary; who believe a killing, **Shunning** (or Fearful when unsafe), and they refuse to talk or trade with a killer
  unless they think well of the player overall (`bShunKillers`). Someone known to have done time is greeted
  **Released**. Infamy tiers still apply on top.
- **Gossip and accusations:** dialogue has stories for being jailed or imprisoned, and remarks to the person
  themselves ("Out of the cells already?").
- **Faction standing:** a known crime in a faction's land costs standing by severity (x1.5 in town, at most 15);
  serving the sentence there wins half the severity back (`FDACrimeStandingRules` in Livelihood settings).
- **Arc hooks:** `EDAJusticeArcHook` from the history: fence offers (2 thefts or underworld standing), restitution
  (served for theft), underworld work (standing 5), the victims' families (a killing), bounty-hunter interest (2
  killings) and ex-prisoner (a prison term). `OnArcHookOpenedNative` announces each newly opened one.

**Later:** the quest generator and NPC offers reading the arc hooks (a fence NPC, restitution quests, family
vengeance), theft from NPC stalls and farms once they are actors, NPC killings as murder, guards reacting in town, a
UI for the steal action and the sentence activities.

## Third slice: life inside as contests, not flat chances

Every prison activity is a contest of skills and conditions run through smooth curves, like pickpocketing. The rules
are pure (`FDAPrisonLife`, `Source/DAGameplay/Public/Infamy/DAPrisonLife.h`); every weight sits in the justice rules
(`Escape`, `Gambling`, `Labour`) so it can be tuned without code.

- **Escapes, four ways out** (`UDAInfamyComponent::RequestEscape(Method)`; the client sends only the method):
  - **Pick the locks:** Lockpicking, quick fingers (Pickpocketing), a bone pick helps.
  - **Over the wall:** Acrobatics, a little strength (Brawling); darkness and weather matter most.
  - **Lift the keys:** Pickpocketing, patter (Haggling); a crowd of prisoners matters most.
  - **Fight your way out:** Brawling, Daggers, a shiv helps; caught at it is assault as well as a failed escape.
  - Against: the walls (jail 2, prison 4 points), the way's own difficulty, guards nearby (NPC soldiers through the
    simulation's scene provider), the guards' alertness after recent tries (fades with online time), infamy tier and
    a record of breaks. For: time served (knowing the routine), underworld standing (friends inside), other prisoners
    about, darkness, moon and weather. Injury and a heavy load count against.
  - Three outcomes on one margin: out, backed off unseen (the guards a little warier) or caught. Caught adds time,
    smoothly more for a botch than a near miss, and more again with contraband on you. Out earns more standing the
    longer the odds. Every try trains the way's main skill, with the challenge set by how hard it was. A 10-second
    spam guard is the only hard limit.
- **Gambling** (new **Gambling** skill): skill, sleight of hand (Pickpocketing), loaded dice, underworld standing,
  nerve (stake against purse), health and a winning streak against the table's sharpness (jail drunks, prison card
  sharps). The win curve's ceiling is held below even money whatever the settings say, so the tables are always a
  coin sink. Loaded dice can be spotted (sleight and standing against the table and the streak): the stake is lost,
  face is lost (standing from this stretch first, then the name) and the dice are taken.
- **Labour and business inside:** each activity names the skill it uses and trains (chores: Cooking; quarry: Mining;
  workshop: Woodworking; dice and cards: Gambling; yard fights: Brawling; smuggling: Pickpocketing; contacts:
  Haggling). Its listed rates are an average hand's; output runs from 0.6 (novice) to 1.6 (master), sinks toward half
  over unbroken hours at one activity (a change of work is a rest), drops when hurt, and the guards credit a
  troublemaker's honest work less. Underworld business goes further with a name. A lesson every minute at it.
- **Prison workshop:** shivs, loaded dice and the new bone pick need the prison workbench, and only someone serving
  time can make them there. The prison workbench also serves ordinary workbench recipes.
- **Steal key:** U picks the pocket of whoever is in front of you (rebindable in Settings).
- `DAInfamy` section version 5 keeps the guards' alertness, time at the current activity, the streak and escape
  counts; version 4 saves still load.

## Fourth slice: designer options (sites, gear, arrest)

The open questions on prison places, prisoners' gear and arrest are not answered in code: each is a set of choices in
data, per land and per site, with smooth curves wherever chance is involved (`FDAJusticeOptions`,
`Source/DAGameplay/Public/Infamy/DAJusticeOptions.h`; tuning under the infamy rules' `PrisonSites`, `Gear` and
`Arrest`).

- **Prison sites:** drop an `ADAPrisonSite` in a level. Each has a land (or none, for a shared or regional prison),
  jail and/or prison, capital flag, capacity, security, radius, its own list of activities and its own gear policy.
  A sentence picks a site by fallbacks in order (`SiteOfLand`, `CapitalOfLand`, `AnySite`, `TownOfLand`, any order
  or subset), and among fitting sites by a smooth score: distance, crowding against capacity (never a hard refusal),
  how well its security fits the crime, and own land over shared. Time counts only inside the site; its security
  adds to the walls an escape must beat; it can offer fewer activities. With no site, a town of the land works as
  before. Sentences remember their site (`DAInfamy` v6).
- **Prisoners' gear:** named policies (Standard, Lenient, Strict and Crooked ship as examples), chosen per land with
  a per-site override. Each sets what is taken (nothing, contraband only, weapons and contraband, everything but the
  Tether slots), whether contraband is destroyed or kept, whether gear comes back on release, the release fee (base,
  per stack, rising smoothly with infamy and with the crime's severity), what happens to unclaimed lockers (kept
  forever, sold off with an event for the land's treasury, destroyed) and after how long, whether a locker can be
  stolen back during an escape (Lockpicking or quick hands against locker security, the guards' alertness and
  infamy), and bribes (Haggling, the keepers' corruption and the offer against what they expect, against alertness
  and infamy; a refusal can be reported as Bribery). Items only ever move between bags and the locker; what doesn't
  fit stays held. Requests: `RequestReclaimGear`, `RequestBribeForGear`.
- **Arrest instead of kill:** per land, the law's choice between ignoring, warning, arresting and killing is a
  softmax over scores from the crime's severity, infamy tier, times resisted, a drawn weapon and the land's mercy
  (`GetLawResponse`, for guard AI). Taking someone in (`RequestArrest`, or `TryArrest` for guards) works only once
  they are worn down (health, stamina) or have surrendered, then Brawling and helpers against their Brawling,
  Acrobatics, health, stamina and weapon. Held: a sentence begins (site, gear and all) and bounties that allow a
  capture pay the hunter with the land's alive bonus. Broke free: Resisting arrest, a new crime. Surrender
  (`RequestSurrender`) takes a share off the sentence, less the more infamous. Bounty terms per land by crime (dead or
  alive, alive only, dead only; by default thieves and bribers are wanted alive): a kill can't claim an alive-only
  bounty, nor a capture a dead-only one.
- New crimes: Resisting arrest (severity 3), Bribery (2).
- Not yet: NPC guards don't fight or arrest on their own (no guard combat AI yet); `GetLawResponse` and `TryArrest`
  are ready for it.

## Open design questions

1. **Prison sites.** Where are the prisons, one per faction or shared? Until they exist, prison counts in a town of
   that land like jail. Should a prisoner be moved there and kept inside automatically?
2. **Gear in prison.** Do keepers hold a prisoner's gear and Tether slots, or only weapons? Is anything lost if they
   escape?
3. **Turning yourself in versus being caught.** Today a sentence is only ever chosen by the outlaw in town. Should
   guards or bounty hunters be able to arrest someone and send them to jail or prison instead of killing them?
4. **Assault as a crime.** Hostile hits are already tracked for self-defence. Should a fight the aggressor starts and
   the defender survives count as assault, and from what damage?
5. **How long is too long.** Prison caps at 12 hours of online time. Is that right for a murderer, and should repeat
   offenders get more (the history knows)?
6. **Can players be guards?** A faction job guarding a prison, catching smugglers and stopping escapes would give
   prison a player side.
7. **Underworld standing going down.** Should it decay, drop when you inform on someone, or only ever grow?
8. **Logging out in prison.** Time stops. Should a prisoner who logs out reappear in their cell, and should repeated
   logouts mid-sentence add anything?

[← Infamy and Bounties](09-Infamy-and-Bounties.md) | [TDD Overview](00-Overview.md)
