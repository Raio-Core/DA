# Morality and Renown

What a player does changes how each of the ten powers sees them (**renown**, the faction standing from -100 to 100) and a single **morality** score. Merchants, town guards and titles all read it. Everything runs on the server and is tuned from one data asset. This page is an overview; the design is in [TDD 16: Renown](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Renown.md).

---

## How it plays

1. **Good deeds raise renown.** Finished quests, escorts and claimed bounties raise a power's opinion of you and your morality.
2. **Crimes lower it, once people know.** Killing townspeople, guards or players lowers renown and morality, but only when enough people know about it. Hidden crimes wait until word gets out.
3. **Merchants react.** A power that likes you gives a discount; one that dislikes you charges more, and at the bottom refuses to trade.
4. **Guards react.** A town's soldiers attack criminals they can see (`ADATownGuard`, `UDATownGuardSubsystem`).
5. **Titles.** A power gives a title when your renown with it passes a cutoff.
6. **Amnesty.** A fine paid on the J screen buys amnesty and clears the standing loss for a crime.

Crimes recorded by the justice system also cost standing with the land's power, and serving the sentence there wins some back (see [Justice, Jail and Prison](Justice-Jail-and-Prison)).

---

## Rules and numbers

All values live on the `DA_RenownSettings` data asset (`UDARenownSettings`, `DARenownSettings.h`). Project Settings > DarkAge Renown only names which asset is in use, so a copy can be tried by pointing at it. Until the asset exists, the same C++ defaults apply; for example a friendly power gives 5 % off (`FriendlyDiscountPercent`) and the best discount is 15 % (`BestDiscountPercent`). Titles are a list of power, renown cutoff and title text (`FDARenownTitle`).

The editor's data validation reports cutoffs that meet or cross, discounts that shrink, and titles nobody can earn. Changing a discount on the asset during play takes effect at once; switches and timer intervals need a new session.

---

## How it works

- `UDARenownSubsystem` (server) moves standing and morality and decides prices, refusals and titles. `UDARenownComponent` carries what a player's own client needs to see.
- `UDATownGuardSubsystem` lets a town's soldiers pick out visible criminals.
- An older, separate rules set from earlier work, `UDAFableRenownSubsystem` with `FDAFableRenownAndCraftLogic` (titles, merchant reactions and d20 craft quality), is still in the code beside it.

---

## Saving

Renown and morality are saved in the `DARenown` world section ([Server Persistence](Server-Persistence)).

---

## Data assets and scripts

`scripts/editor/build_renown_settings.py` creates `DA_RenownSettings` under `/Game/DarkAge/Renown`. Run it once with the editor closed, then commit the asset. It never overwrites an existing one. The asset type is registered in `Config/DefaultGame.ini` so it is packaged.

---

## Tests

`DA.Livelihoods.Renown`: `Defaults`, `CutoffsAndPrices`, `Titles`, `HiddenCrimes`, `Amnesty`, `Saving` and `AssetCheck`.

---

## Known gaps and open work

- The `DA_RenownSettings` asset has not been created on the PC yet, so the C++ defaults are in use.
- Two renown code paths exist side by side (`UDARenownSubsystem` and the older `UDAFableRenownSubsystem`); which one gameplay should keep is not decided.
- Not yet tried in a running game.

---

## Related pages

- [Justice, Jail and Prison](Justice-Jail-and-Prison)
- [Infamy and Bounties](Infamy-and-Bounties)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Quests](Quests)
