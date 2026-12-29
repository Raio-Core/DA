# Trade Hearsay and Survey Maps

Information is something players carry. **Market prices travel** along trade roads with the date they were true, blurring each time they are retold, and players can carry word between markets themselves. **Survey maps** drawn at a cairn record what was there that day and go stale with age. This page is an overview; the design is in [TDD 16: Trade Hearsay and Survey Maps](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Trade-Hearsay-and-Survey-Maps.md).

---

## How it plays

1. **Hear the news.** A tavern-keeper (`ADAHearsayTeller`) tells you what prices were heard from other markets, with how old the news is. Older and more retold news is vaguer.
2. **Carry it yourself.** What you saw at one market goes with you to the next, so a trader who travels knows more than the gossip.
3. **Make a survey sheet.** Craft a blank sheet (`Recipe_SurveySheet` at the Workbench gives `Item_SurveySheet`).
4. **Draw a map at a cairn.** At a survey cairn (`ADASurveyCairn`) the sheet becomes a survey map (`Item_SurveyMap`) marking veins, salt, herbs, fords, the Rootrot, camps and springs nearby, as they are that day.
5. **Use, sell or keep it.** The map's contents travel with the item between bags, so it can be traded. As time passes it goes stale.
6. **Learn Cartography.** Drawing maps trains `Skill_Cartography`.

---

## How it works

- `UDAInformationSubsystem` (server) keeps the hearsay, the loose maps and each player's maps. `DATradeHearsay.h` holds the rules for news spreading and blurring; `DASurveyMaps.h` the rules for what a map records and how it ages. `ADASurveyLandmark` marks things a survey can find.
- Settings are in `UDAInformationSettings` (`DAInformationSettings.h`).

---

## Saving

Three sections ([Server Persistence](Server-Persistence)): hearsay and loose maps as world sections, and each player's maps as a player section (`DASurveyMaps`, `DASurveyLoose`).

---

## Tests

`DA.Livelihoods.Information.Hearsay` and `DA.Livelihoods.Information.Survey`.

---

## Known gaps and open work

- Hearsay tellers and survey cairns need placing on the map in the editor.
- Not yet tried in a running game.

---

## Related pages

- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Skills and Progression](Skills-and-Progression)
