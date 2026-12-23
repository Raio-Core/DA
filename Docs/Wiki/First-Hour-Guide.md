# First-Hour Guide

The first-hour guide is a quiet signpost for new players. One entry at the top of the HUD tracker says what to try next and which way the nearest place to do it is, and townspeople mention it in passing and in conversation. There are no pop-ups, no rewards and nothing is locked: it only points at the few things a new player needs to discover (getting to a town, meeting a shopkeeper, gathering, crafting and taking a job), and then it goes away for good.

The server decides what is done from things it saw happen; the client only shows words. Progress is saved per player, and each player can turn the guide off in Settings.

Code: server side in `DALivelihoods` ([Source/DALivelihoods/Public/Guide](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Guide)), client side in `DAUI` ([Source/DAUI/Public/Guide](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/Guide)). Design notes: [Docs/TDD/16-First-Hour-Guide.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-First-Hour-Guide.md). The CHANGELOG marks it "(unbuilt)", and the TDD title says "not yet built or played".

---

## How it plays

1. A new player wakes in the world. After the server has looked at them once, the HUD tracker shows **First steps 0 / 5** with the first step not yet done, one line of advice, and, when there is a place to point at, "Nearest: about 120 paces north-east".
2. The player does things in any order. Each time the server sees one of the steps happen, it ticks it off and the tracker moves to the first step still left.
3. Now and then a passer-by who would greet the player kindly says a hint about the current step instead of their usual greeting, sometimes with the way to look. Only that player sees it.
4. When the player talks to someone, the talk window may show one extra hint line after the greeting. Someone who is accusing the player of something gives no help.
5. When the last step is done, one toast says "You know your way around now. The rest is yours to find." and the entry disappears for good.

The guide shares the tracker with quests: if the player also has work in hand, a "Work in hand" heading follows the guide entry.

---

## Rules and numbers

### The steps (`EDAGuideStep`)

The number is the bit in the saved progress byte, so new steps must be added before `Count` and never reordered.

| # | Step | Tracker title | Tracker advice | Done when the server sees |
| --- | --- | --- | --- | --- |
| 0 | `Homeland` | Choose your homeland | Where you grew up gives you a head start in two skills. | The player has a character (`UDACharacterComponent::HasCharacter`). **Only asked when `bAskForHomeland` is on** (off by default). |
| 1 | `SetOut` | Set out | "There is a town nearby. Follow the road." with a pointer, or "Step outside and look around." without one | 30 m walked from where they woke (2D) and, if they woke outside a town and there is a town, a town reached. Any later step also counts as having set out. |
| 2 | `Shopkeeper` | Meet a shopkeeper | See what they sell, and what they pay for. | They talk to an NPC who keeps a shop, or open a merchant's stall. |
| 3 | `Gather` | Gather something | Fell a tree with your axe, or pick herbs by hand. | Any successful interaction with a gathering node (`ADAGatherNode`). |
| 4 | `Craft` | Make something | A workbench saws one log into planks. | Any craft finishes successfully (`UDAInventoryComponent::OnCraftFinished`). |
| 5 | `Job` | Take a job | Read a job board, or ask people what they need. | A quest is in their log, from a board or from talking. A saved log counts too. |

Steps can be done in any order; the tracker shows the first asked step not done yet (`FDAGuideLogic::CurrentStep`). The tracker counts asked steps only: 5 by default, 6 with `bAskForHomeland`.

"Set out" replaces "leave the inn": the approved start is an overlook above the town (see the starting town notes), with no inn. A player who wakes inside a town only has to walk 30 m, so it would also work if an inn were added, and in that case there is nothing to point at.

### Settings (Project Settings > Game > DarkAge First Hour Guide)

`UDAGuideSettings` ([DAGuideSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Guide/DAGuideSettings.h)). `Config/DefaultGame.ini` does not override these on master.

| Setting | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | `true` | Off: nobody is guided (no checks, no tracker). Saved progress is kept. |
| `bAskForHomeland` | `false` | Ask new players to pick a homeland as the first step. Turn on once the character creation screen exists; until then a homeland can only be picked with a console command and the guide would sit on a step nobody can do. |
| `SetOutDistance` | `3000` cm (30 m) | How far from where they woke a player must go to have set out. |
| `MaxPointDistance` | `150000` cm (1.5 km) | The guide never points at anything further away. |
| `CheckSeconds` | `1.5` s (min 0.2) | Real seconds between the server's looks at each guided player. |
| `PasserByHintSeconds` | `45` s | At most one passer-by this often gives a hint instead of a plain greeting. |

### Per-player switch

**Settings > Interface > First steps guide** (`UDAUIUserPrefs::bShowGuide`, default on, saved in the player's local preferences). Off stops the tracker entry, the passer-by hints, the talk-window hint and the finishing toast on that machine. The server still tracks progress, and the quest tracker is not affected.

### Where it points (`UDAGuideSubsystem::FindPlaceFor`)

The nearest qualifying place within `MaxPointDistance`, or nothing:

| Step | Points at |
| --- | --- |
| `SetOut` | The nearest `ADASettlement`. Nothing if the player woke in a town. |
| `Shopkeeper` | The nearest `ADAMerchant` stall or `ADASimulationNpc` who keeps a shop, can talk and is not dead. |
| `Gather` | The nearest `ADAGatherNode` with charges left that the item in the player's hand can work (`FDAGatherLogic::HasTool` against the node's `RequiredTool`), so a new axe is not sent to a rock. |
| `Craft` | The nearest `ADACraftingStation` that serves `Station.Workbench`. The first log saws into planks at a workbench; every other station needs more than a new player carries. |
| `Job` | The nearest `ADAJobBoard`. |
| `Homeland` | Nothing. |

When a step is ticked off and the current step changes, the old pointer is cleared at once so it is never shown under the new step; the next check finds the new one.

### Words for the way (`DAUIGuideText::Way`)

- Under 15 m: "close by".
- Otherwise: "about N paces {direction}", where N is the 2D distance in metres rounded to the nearest 10 (a pace is a metre) and the direction is one of eight compass points. World +X is north and +Y is east, as on the map.

### Passer-by and talk hints

- A passer-by hint replaces the NPC's greeting words (`UDANpcAttentionComponent::OnChooseWordsNative`) only if the greeting is `Nod`, `Friendly` or `Warm` (`DAUIGuideText::WouldHelp`): not the grieving, hungry, wary or hostile. At most one every `PasserByHintSeconds`.
- A talk-window hint is inserted as a second line (after the greeting) with the greeting topic. It is skipped if any line is an accusation.
- A shopkeeper never sends the player looking for a shopkeeper.
- Lines rotate through three wordings per step (a counter on the client). With a pointer, " Look {way}." is added.

| Step | Townsperson lines |
| --- | --- |
| Shopkeeper | "New here? Learn who buys and who sells before your purse is empty." / "A trader will tell you what things are worth in this town." / "If you've coin to spend, our shopkeepers won't turn you away." |
| Gather | "That axe isn't for show. There's always a want for timber." / "Herbs grow wild and cost you nothing but a bent back." / "Nobody goes hungry who can fell a tree and sell the logs." |
| Craft | "Planks fetch more than logs. Any workbench will do for the sawing." / "Got timber? Use the workbench, nobody minds." / "Everything worth owning here was made by somebody's hands. Try yours." |
| Job | "Looking for work? Folk pin what they need to the job board." / "Read the board before you take to the road. Somebody always needs something." / "Do a job for someone here and they'll remember your face." |

`Homeland` and `SetOut` have no townsperson lines.

---

## How it works

| Piece | Where | Role |
| --- | --- | --- |
| `EDAGuideStep`, `FDAGuideLogic` | [DAGuideLogic.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Guide/DAGuideLogic.h) | Pure rules over one byte of progress (bit N = step N done): `IsDone`, `WithDone`, `Sanitize`, `IsAsked`, `CurrentStep`, `IsFinished`, `CountSteps`, `HasSetOut`. |
| `UDAGuideSubsystem` | [DAGuideSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Guide/DAGuideSubsystem.h) | Server. Creates guide components, watches players, finds the nearest place, saves progress. |
| `UDAGuideComponent` | [DAGuideComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Guide/DAGuideComponent.h) | On each player state. Progress and pointer, sent to the owner only. Gives nothing for steps: a signpost, not a quest. |
| `UDAGuideSettings` | [DAGuideSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Guide/DAGuideSettings.h) | Tuning. |
| `DAUIGuideText` | [DAUIGuideText.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/Guide/DAUIGuideText.h) | Every word of the guide, as pure functions. |
| `UDAUIGuideSubsystem` | [DAUIGuideSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/Guide/DAUIGuideSubsystem.h) | Client. Tracker view, passer-by and talk hints, finishing signal, reporting merchant stalls opened. |
| HUD tracker | [DAUIHud.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIHud.cpp) | Shows "First steps {done} / {total}", the step title and advice, and the toast. |

### Server flow (`UDAGuideSubsystem`)

- Created only for game worlds that are not clients.
- `Initialize` hooks post-login (`FGameModeEvents::OnGameModePostLoginEvent`) and registers the `DAGuide` player section (registered now rather than at begin play, because a listen-server host logs in before the world begins play).
- `OnWorldBeginPlay`, if `bEnabled`: listens to `ADASimulationNpc::OnTalkNative` and `UDAInteractionComponent::OnServerInteractedNative`, and starts a looping timer every `CheckSeconds`.
- `EnsureComponent` creates the replicated `UDAGuideComponent` on an `ADAPlayerState` (at login, at save load, or on the first check) and calls `ServerStart`, which binds to the inventory's `OnCraftFinished`.

Event hooks:

| Event | Marks |
| --- | --- |
| `OnTalkNative` with an NPC that `UDAShopSubsystem::IsShopkeeper` | `Shopkeeper` |
| `OnServerInteractedNative` with result `Ok` on an `ADAGatherNode` | `Gather` |
| `OnCraftFinished` with `Success` | `Craft` |
| Client's `RequestNoteShopVisit` (checked) | `Shopkeeper` |

Each check (`CheckPlayers`, then `CheckPlayer` for every player who has not finished):

1. Skip players without a pawn.
2. Mark `Homeland` if they have a character.
3. Mark `Job` if their quest component holds any quest.
4. If `SetOut` is not done: remember where and whether in a town they were first seen this session (`WokeAt`, `bWokeInTown`, not saved), and mark it when `HasSetOut` is true. "In a town" means within the nearest `ADASettlement`'s radius (2D).
5. Work out the pointer for the current step (none for `SetOut` if they woke in town) and set it.
6. Set `bGuiding` true. Until then the client shows nothing.

Note that `WokeAt` is per session, so after a relog the 30 m are counted from where the player logged back in.

### Client flow (`UDAUIGuideSubsystem`)

- Created in Game and PIE worlds, not on a dedicated server or in commandlets.
- Finds the local player's guide component. It counts as active only if `bShowGuide` is on, the server has started guiding (`IsActive`), and a step is left.
- `GetView` builds the tracker's title, advice and "Nearest: ..." line, plus done and total counts.
- `TakeFinished` returns true once, when the guide was seen unfinished this session and is now finished (and the switch is on), which triggers the toast.
- `HandleChooseWords` swaps a kind passer-by's greeting for a hint (only for this machine's player, only in this world).
- `AddDialogueHint` is called by `UDAUISubsystem` before showing a dialogue, with the NPC's body if it is on this machine.
- `HandleMerchantOpened` listens to `FDALoopClientEvents::OnOpenMerchant` and, for this machine's own pawn, calls `RequestNoteShopVisit` (browsing a stall is local to the client, so the server is told).

### New hooks other systems can use

The guide added two events (from the TDD):

- `UDAInteractionComponent::OnServerInteractedNative(ADAPlayerState&, AActor&, EDAInteractResult)`: fired on the server after an interaction.
- `UDANpcAttentionComponent::OnChooseWordsNative(const ADASimulationNpc&, EDANpcGreeting, const APlayerState*, FText&)`: lets a client system change what a passer-by says.

### Fixes made so the steps can be done on the main map

From the TDD and CHANGELOG:

- **Job boards.** No job board was placed anywhere. `UDAWorldPopulatorSubsystem` now puts an `ADAJobBoard` in each city, hold, town and village on `Lvl_SunderedReach`, 250 cm from the site centre, with the settlement's region (`SetRegion` before `FinishSpawning`). A job board without a Blueprint mesh is the engine cube. See [Quests](Quests).
- **Gathering nodes.** Nodes made by the populator had no mesh, so they were invisible and the E prompt (a visibility sweep) could not find them. `ADAGatherNode` now uses the engine cone (`/Engine/BasicShapes/Cone`) until a Blueprint gives it real art, and its `Kind` is replicated once (`COND_InitialOnly`) so clients know what kind it is and show the right prompt.

---

## Server authority and replication

- Only the server marks steps (`ServerMarkDone` checks authority). It marks them from things it saw: talks, interactions, crafts, quest logs, character creation and pawn positions.
- `UDAGuideComponent` replicates `Progress` (uint8), `bGuiding`, `bHasPointer` and `Pointer` (`FVector_NetQuantize`), all `COND_OwnerOnly`.
- The one client RPC is `Server_NoteShopVisit(AActor* Merchant)` (Server, Reliable), sent only while guiding and only if the shopkeeper step is not done. The server checks the actor is a valid `IDAMerchantTrader` in the same world and that the player's pawn is within that merchant's `GetServerTradeRange()`. It can only ever mark the shopkeeper step.
- Hints and the tracker are words on the local machine only.

---

## Data assets, settings and content

- Project Settings > Game > DarkAge First Hour Guide (`UDAGuideSettings`), table above.
- Settings > Interface > First steps guide (player preference `bShowGuide`).
- All text is localizable `LOCTEXT` in [DAUIGuideText.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/Guide/DAUIGuideText.cpp) (namespace `DAUIGuide`).
- No data assets or JSON files.

---

## Saving

| Section | Kind | Version | Holds |
| --- | --- | --- | --- |
| `DAGuide` | Player | 1 | One byte: the progress bits. Not written while progress is 0. |

On load, unknown bits are dropped (`FDAGuideLogic::Sanitize`) and the saved bits are added to whatever the session already has. An unreadable section (other version or not exactly one byte) is logged as a warning and the guide **starts over** instead of failing the section, because refusing a player section locks the player out of trading and saving and hints are not worth that. See [Server Persistence](Server-Persistence).

---

## Console and admin commands

None. To see the guide again on a test character, use a fresh save.

---

## Tests

Run with `DA.Livelihoods.Guide` and `DA.UI.Guide` (or `DA.`).

| Test | Covers |
| --- | --- |
| `DA.Livelihoods.Guide.Progress` | Step bits, `WithDone` (later steps imply setting out), `Sanitize`, current step with and without the homeland step, counts. |
| `DA.Livelihoods.Guide.SetOut` | `HasSetOut` distance and town rules. |
| `DA.UI.Guide.Way` | Distance and compass words. |
| `DA.UI.Guide.Words` | Tracker text, townsperson lines, who would help, talk-window hint placement and the accusation rule. |

Editor checks listed in the TDD:

1. New save on `Lvl_SunderedReach`, dedicated server and one client: do the five steps in order, then again on a fresh save starting with a craft.
2. Log out half way and back in: the tracker carries on where it was.
3. Each town has a cube job board that opens with offers for that town; tree, rock, vein and herb cones show the right prompt on the client.
4. Turn the guide off in Settings: tracker entry and hints stop, quests still show.

---

## Known gaps and open work

- Turn on `bAskForHomeland` when the character creation screen exists (see [Character Creation](Character-Creation)).
- Mark the current step on the minimap and map.
- Real meshes for job boards and gathering nodes.
- Not yet built or played in the editor (TDD and CHANGELOG).
- `Lvl_Hollow` gets no job board from the populator (it only places them on Sundered Reach sites), so the "Take a job" pointer finds nothing there; jobs can still be taken by talking to NPCs.

---

## Related pages

- [Quests](Quests): job boards, talking, and what counts as taking a job.
- [First Playable Loop](First-Playable-Loop): gathering, crafting and merchants the guide points at.
- [Character Creation](Character-Creation): the homeland step.
- [Server Persistence](Server-Persistence)
- [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests)
