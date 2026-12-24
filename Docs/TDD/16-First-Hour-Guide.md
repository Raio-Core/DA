# First-hour guide (not yet built or played)

A quiet signpost for new players. One entry at the top of the HUD tracker says what to try next and which way it is, and townspeople mention it in passing. No pop-ups, no rewards, nothing locked.

## The steps

| Step | Done when the server sees |
| --- | --- |
| Choose your homeland | the player has a character (only asked when `bAskForHomeland` is on) |
| Set out | 30 m walked from where they woke and, if they woke outside a town, a town reached |
| Meet a shopkeeper | they talk to an NPC who keeps a shop, or open a merchant's stall |
| Gather something | any gathering node gives its yield |
| Make something | any craft finishes |
| Take a job | a quest is in their log, from a board or from talking |

They can be done in any order; the tracker shows the first one left. Doing a later step also counts as having set out. When the last is done, one line says so and the entry goes away for good.

"Set out" replaces "leave the inn": the approved start is an overlook above the town, with no inn. A player who wakes inside a town only has to walk 30 m, so it also works if an inn is added.

## Where the hints appear

- **HUD tracker:** step, one line of advice, and "Nearest: about 120 paces north-east". Gathering only points at nodes the tool in hand can work.
- **Passers-by:** at most every 45 seconds, someone who would nod or greet the player kindly says a hint instead. Only that player sees it.
- **Talk window:** one extra line after the greeting. Someone who accuses the player of something gives no help.

Settings > Interface > First steps guide turns all of it off for that player.

## First-time hints (unbuilt)

One line on the HUD the first time something happens, so the loop from gathering to selling explains itself. Each shows once per save. Backspace puts it away (rebindable: Settings > Controls > Put a hint away), otherwise it goes after a few seconds. No time passes while a window is open, so a hint earned at a shop counter is still there afterwards. The same Settings switch turns these off.

| Event | Happens when the server sees |
| --- | --- |
| Woke | their first moments in the world |
| ReachedTown | them inside a town's radius |
| Harvested | a gathering node give its yield |
| Crafted | any craft finish |
| WeaponEquipped | a weapon in hand other than the one they started the session with |
| DungeonSeen | an `ADADungeon` entrance, or an actor from Dungeon Entrance Classes, within 35 m and in view |
| HostileSeen | an enemy or aggressive animal within 30 m, in view, nothing in between |
| HostileKilled | them kill one, or do enough of the work to share the credit |
| Sold | a merchant, a shopkeeper or a filled market order pay them |

**Words are data.** `Content/DarkAge/Data/GuideHints.json` has a row per hint: event, text, seconds, priority, place in the loop, herald line and trainer line. To edit in Unreal, import that file as a Data Table with row type `DAGuideHintRow` and pick it as Hint Table in Project Settings > DarkAge First Hour Guide (in a folder that is always cooked). `{Map}`, `{Interact}`, `{Character}`, `{Market}`, `{Quests}`, `{Bounties}` and `{Hirelings}` become the player's own keys. A new kind of event needs code: add it before `Count` in `EDAGuideEvent` and call `UDAGuideComponent::ServerNoteEvent`.

**Heralds and trainers** say what to do next in the loop (Loop Order: town, gather, craft, dungeon, kill, sell) in greetings and talk, before the usual step hints. Who they are is set by trade in the same settings. No herald or trainer exists in the simulation, so cooks and soldiers stand in. The dungeon is skipped on a map that has none.

**Saved** in the same `DAGuide` player section, now version 2 (steps, then 16 event bits). Version 1 saves keep their progress and are not told about things they have already done. New code selling goods over a counter should broadcast `FDALoopServerEvents::OnPlayerSold`.

To check in the editor: `DA.Livelihoods.Guide`, `DA.UI.Guide`, then a new save played from spawn to a first sale, a relog (no hint repeats), and Backspace while a hint shows.

## Code

| Piece | Where |
| --- | --- |
| Rules (pure) | `DALivelihoods/Guide/DAGuideLogic` |
| Watching players, finding the nearest place, saving (player section `DAGuide`) | `UDAGuideSubsystem`, server |
| Progress and pointer, sent to the owner only | `UDAGuideComponent`, on the player state |
| Tuning | Project Settings > DarkAge First Hour Guide |
| Words | `DAUI/Guide/DAUIGuideText` |
| Tracker view and hints | `UDAUIGuideSubsystem`, client |

New hooks others can use: `UDAInteractionComponent::OnServerInteractedNative` and `UDANpcAttentionComponent::OnChooseWordsNative`.

## Fixed on the way, or the steps could not be done on the main map

- No job board was placed anywhere. The world populator now puts one in each town, with the town's region.
- Gathering nodes made by the populator had no mesh, so they were invisible and the E prompt could not find them. They now have an engine cone until they get real art, and clients are told what kind they are.

## To check in the editor

1. Tests: `DA.Livelihoods.Guide`, `DA.UI.Guide`.
2. New save on `Lvl_SunderedReach`, dedicated server and one client: do the five steps in order, then again on a fresh save starting with a craft.
3. Log out half way and back in: the tracker carries on where it was.
4. Each town has a cube job board that opens with offers for that town; tree, rock, vein and herb cones show the right prompt on the client.
5. Turn the guide off in Settings: tracker entry and hints stop, quests still show.

## Next

- Turn on `bAskForHomeland` when the character creation screen exists.
- Mark the current step on the minimap and map.
- Real meshes for boards and nodes.
