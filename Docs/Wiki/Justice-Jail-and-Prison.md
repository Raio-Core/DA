# Justice, Jail and Prison

The law in DarkAge remembers **what kind of crime** someone committed, not only how much infamy they carry. Thieves go to **jail** for short sentences; attackers and killers go to **prison** for longer ones. Sentences are served **online only**, prisoners always have something to do, and prison is a door to the underworld. Everything is decided on the server. This page is an overview; the full design, with every rule and number, is [TDD 26: Justice, Crimes, Jail and Prison](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/26-Justice-Jail-and-Prison.md).

The law sits on top of [Infamy and Bounties](Infamy-and-Bounties): the same rules asset (`UDAInfamyRulesAsset`, `FDAInfamyRules::Justice`) tunes both, and the code is in `DAGameplay/Infamy`.

---

## How it plays

1. **You commit a crime.** Killing a weaker player, starting a fight that ends without a kill (assault), hitting a villager (assault), taking from someone else's remains in town (theft), or picking a villager's pocket and getting caught (theft).
2. **Someone has to see it.** In a town a crime is always seen. Outside, a crime too few NPCs saw waits as a pending crime until gossip spreads or the victim's side reports it. Villagers remember and retell it as what it was: a robbery, an attack or a killing.
3. **The world reacts by crime type.** Villagers who think you robbed someone watch you; an attack makes them wary; a killing makes them shun you (no talk or trade) unless they think well of you overall. Known crimes cost standing with that land's power.
4. **You settle it.** In a town of the land you can ask to be locked up, or take a timed stat penalty instead for lesser crimes. Lesser crimes get **jail**; serious ones (assault and up, or 300 infamy or more) get **prison**. A faction's redemption clears only the crimes in its own land.
5. **You serve your time online.** The clock runs only while you are connected and inside the jail or prison. Logging out stops it.
6. **You pass the time.** Labour takes time off (up to half the sentence). Dice, cards, yard fights, smuggling and contacts build **underworld standing**, which the criminal history keeps for good.
7. **Or you break out.** Pick the locks, go over the wall, lift the keys or fight your way out. Each is a contest of skills and conditions; get caught and more time is added.
8. **Or the law takes you in.** A worn-down or surrendering player can be arrested instead of killed. Surrender takes time off; resisting arrest and bribery are crimes of their own.

---

## Rules and numbers

Default crime kinds (`EDACrimeKind`, `FDAJusticeRules::Crimes`):

| Kind | Severity | Infamy for one ordinary crime | Locked up in | Sentence multiplier |
|---|---|---|---|---|
| Trespass | 1 | 5 | Jail | 0.75 |
| Theft | 3 | 15 | Jail | 1.0 |
| Bribery | 2 | | Jail | |
| Resisting arrest | 3 | | Jail | |
| Assault | 5 | 25 | Prison | 1.25 |
| Murder | 8 | kill rules | Prison | 1.5 |

Sentences (`FDAInfamyLedger::ChooseConfinement`):

| | Jail | Prison |
|---|---|---|
| Rate | 6 s per infamy point | 18 s per infamy point |
| Shortest | none | 30 min |
| Longest | 4 h | 12 h |
| Timed stat penalty instead | allowed | refused |

Prison is chosen when the worst crime still owed in that land has severity 5 or more, or the infamy is 300 or more. Activities can cut at most half of a sentence.

### Contests, not flat chances

Pickpocketing, escapes, gambling and prison work are all judged as contests run through smooth curves, with every weight in the rules:

- **Pickpocketing** (`FDAPickpocket`, rules `FDAPickpocketRules` under DarkAge Simulation): the Pickpocketing skill, Acrobatics and Haggling, gear noise, load, approach angle, crowd, watchers, light, moon, weather and market day, against the villager's vigilance, trade, purse, needs, activity, grief and beliefs about you. Each try leaves the mark warier for a while. The result is a clean lift, an unnoticed fumble or a caught hand. Harder marks teach more. The steal key is **U**.
- **Escapes** (`FDAPrisonLife`): four ways out, each led by its own skills (Lockpicking, Acrobatics, Pickpocketing, Brawling and Daggers), against the walls, the site's security, guards nearby and their alertness, infamy and your record of breaks; time served, underworld friends, other prisoners, darkness and weather help.
- **Gambling** (new Gambling skill): skill, sleight, loaded dice that can be spotted, nerve, health and streaks against the table. The win curve stays below even money, so gambling is always a coin sink.
- **Labour:** each activity names the skill it trains (quarry: Mining, workshop: Woodworking, chores: Cooking, cards and dice: Gambling, yard fights: Brawling, smuggling: Pickpocketing, contacts: Haggling); output follows skill, fatigue, health and how the guards see you.
- **Prison workshop:** shivs, loaded dice and bone picks can be made only by someone serving time, at the prison workbench.

### Designer options

The open questions about prison places, gear and arrest are answered in data, per land and per site (`FDAJusticeOptions`, `DAJusticeOptions.h`):

- **Prison sites:** `ADAPrisonSite` actors placed in a level, per land or shared, with capacity, security, their own activities and gear policy. A sentence picks a site by a list of fallbacks and a smooth score (distance, crowding, how well security fits the crime). With no site placed, a town of the land works as the jail.
- **Gear policies:** what is taken (nothing, contraband, weapons, everything but the Tether slots), release fees that rise with infamy and severity, what happens to unclaimed lockers, stealing a locker back during an escape, and bribes that can be reported. Standard, Lenient, Strict and Crooked ship as examples.
- **Arrest instead of kill:** the law's choice to ignore, warn, arrest or kill (`GetLawResponse`), arrests that work only on worn-down or surrendering targets (`RequestArrest`, `TryArrest`), and bounty terms per crime (dead or alive, alive only, dead only) with an alive bonus.

---

## How it works

- `UDAInfamySubsystem::RecordCrime` is the one way other systems report a crime. Nothing a client sends becomes a crime.
- Three records: the worst crime still owed per land (`FDAInfamyRecord::WorstCrimeByLand`), pending crimes that keep their kind, and the criminal history (`FDACriminalHistory`), which is never forgotten and says what someone is known for (`GetKnownFor`).
- `UDAInfamyComponent` on the player state carries the client's requests: sentence activities, `RequestEscape`, `RequestSurrender`, `RequestReclaimGear`, `RequestBribeForGear`. `UDAInteractionComponent::RequestSteal` starts a pickpocket try.
- Events `OnCrimeKnownNative`, `OnSentenceStartedNative`, `OnSentenceEndedNative` and `OnArcHookOpenedNative` let NPC memory, rumour, dialogue and quests react. Arc hooks (`EDAJusticeArcHook`) mark fence offers, restitution, underworld work, victims' families, bounty-hunter interest and ex-prisoners.

---

## Saving

All of it is saved in the `DAInfamy` world section, now version 6 (prison sites on sentences). Older versions still load. See [Server Persistence](Server-Persistence).

---

## Tests

`DA.Gameplay.Justice`, `DA.Gameplay.Prison`, `DA.Gameplay.JusticeOptions`, `DA.Simulation.Justice` and `DA.Simulation.Pickpocket`, beside the `DA.Gameplay.Infamy` tests.

---

## Known gaps and open work

- **NPC guards don't fight or arrest on their own yet.** There is no guard combat AI; `GetLawResponse` and `TryArrest` are ready for it.
- No prison sites are placed on the map yet, so jail and prison happen in a town of the land.
- No quests read the arc hooks yet (a fence, restitution quests, family vengeance), and killing villagers is not yet murder.
- Sabotage of public works reports harm but doesn't record a crime yet ([Public Works and Sabotage](Public-Works-and-Sabotage)).
- Still open in the design: how long is too long and whether repeat offenders get more; players as prison guards; whether underworld standing ever goes down; what happens to a prisoner who logs out.
- Not yet tried in a running game.

---

## Related pages

- [Infamy and Bounties](Infamy-and-Bounties)
- [Morality and Renown](Morality-and-Renown)
- [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family)
- [Forensics and Tracking](Forensics-and-Tracking)
- [Skills and Progression](Skills-and-Progression)
- [Roadmap](Roadmap)
