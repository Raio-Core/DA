# UI, HUD and Minimap

Everything the player sees on screen in DarkAge lives in the `DAUI` module: the tabbed main window (character and bags, quests, market, bank, map, bounties, job board, hirelings, settings), the talk window, the crafting/merchant/remains window, the journal of discoveries, the chat box, the party frame, nameplates, the always-on combat HUD and the corner minimap. The module is **client-only** (`"Type": "ClientOnly"` in `DA.uproject`, and it is not in `DAServer.Target.cs`), so a dedicated server never loads it. Every screen builds its own layout in C++ (no Blueprint asset is required), reads only replicated state, and changes the game only by calling the owning components' ID-only `Request*` functions; the server re-checks and decides everything.

Source: [Source/DAUI](https://github.com/Raio-Core/DA/blob/master/Source/DAUI). Older design notes: [Docs/UI-Screens.md](https://github.com/Raio-Core/DA/blob/master/Docs/UI-Screens.md), [Docs/Minimap.md](https://github.com/Raio-Core/DA/blob/master/Docs/Minimap.md), [Docs/UI-Build-Checklist.md](https://github.com/Raio-Core/DA/blob/master/Docs/UI-Build-Checklist.md), [Docs/UI-Asset-Wishlist.md](https://github.com/Raio-Core/DA/blob/master/Docs/UI-Asset-Wishlist.md).

---

## How it plays

### Keys at a glance

Default keys, read from the code on master. "Rebindable" means the player can change it in Settings > Controls.

| Key | Does | Where it is defined | Rebindable |
|---|---|---|---|
| E | Interact / talk with the actor in front of you (the prompt shows the bound key) | `UDAUIUserPrefs::DefaultHotkey` (`EDAUIHotkey::Interact`) | Yes |
| I | Character and bags | `EDAUIHotkey::Character` | Yes |
| L | Quest log | `EDAUIHotkey::Quests` | Yes |
| B | Market | `EDAUIHotkey::Market` | Yes |
| M | Map | `EDAUIHotkey::Map` | Yes |
| J | Bounties | `EDAUIHotkey::Bounties` | Yes |
| H | Hirelings | `EDAUIHotkey::Hirelings` | Yes |
| Esc | Closes the minimap layout mode, the talk window or the open screen; opens Settings when nothing is open | Raw `BindKey(EKeys::Escape)` in `UDAUISubsystem::BindKeys` | No |
| K | Journal of discoveries (open / close) | `UDAUIJournalSettings::JournalKey` (Project Settings) | Project setting only |
| N | Show / hide the minimap | `UDAUIMinimapSettings::ToggleKey` | Project setting only |
| Shift + N | Edit the minimap layout | Same key with Shift held (`HandleMinimapToggleKey`) | Project setting only |
| = / - | Minimap zoom in / out | `ZoomInKey = EKeys::Equals`, `ZoomOutKey = EKeys::Hyphen` | Project setting only |
| Numpad + / Numpad - | Minimap zoom in / out (always bound while the minimap is enabled) | `EKeys::Add` / `EKeys::Subtract` | No |
| Enter | Open the chat box empty; with it open, send | `UDAUIChatSubsystem` (`EKeys::Enter`) | No |
| / | Open the chat box with a slash already typed | `UDAUIChatSubsystem` (`EKeys::Slash`) | No |
| F10 | Staff admin panel (staff only; see [Admin Suite and Debugging](Admin-Suite-and-Debugging)) | `UDAAdminSettings::PanelKey` | Project setting only |

Movement and combat keys are not part of `DAUI`, but the HUD legend and Settings > Controls list them. They come from the runtime mapping context `IMC_DAAbilities_Runtime` that `ADAPlayerCharacter` builds when no input assets are set ([DAPlayerCharacter.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DACharacters/Private/DAPlayerCharacter.cpp)):

| Key | Action |
|---|---|
| Left mouse | Light attack / shoot (`IA_ComboAttack` or the runtime melee action) |
| Middle mouse | Heavy attack (breaks guard) |
| Right mouse | Block / timed parry |
| Left Alt | Dodge roll |
| Left Shift | Sprint |
| X | Bandage (out of combat) |
| Tab | Lock on to a target |
| Space | Jump / vault / climb (from the project's default mapping context) |

The HUD shows this legend in the bottom-right corner: `LMB Light | MMB Heavy | RMB Block/Parry | Alt Dodge | X Bandage | Tab Lock-On`.

### How the screen keys behave

1. The main window is created once the local player's `ADAPlayerState` exists (`UDAUISubsystem::TryCreate`). Before that, the screen keys do nothing.
2. Each frame, `UDAUISubsystem::PollHotkeys` reads the player's own hotkeys from `UDAUIUserPrefs` and checks `WasInputKeyJustPressed`. A rebind therefore takes effect at once, and the keys never sit in the input component next to Enhanced Input.
3. A screen key opens the tab that shows its panel class (`UDAUIRoot::FindTabByClass`), or closes the window if that tab is already showing. Because keys find tabs by class, reordering `PanelClasses` in a Blueprint subclass cannot send a key to the wrong screen.
4. Pressing Interact runs `IDAInteractable::OnInteractLocal` on the actor the prompt offers (only while no window or talk window is open).
5. Escape: if Settings is waiting for a key to bind, Escape cancels that; else if the minimap is in layout mode, layout mode ends; else if the talk window or the main window is open, it closes; else Settings opens.
6. While the minimap is in layout mode or Settings is capturing a key, the screen hotkeys are ignored.
7. Opening the main window switches to Game-and-UI input and shows the mouse cursor; closing it returns to Game-only input and hides the cursor (`UDAUISubsystem::SetMenuInput`).

### Main window tabs

The window is `UDAUIRoot`: a tab bar, a coin readout ("Purse: ..."), and one panel at a time inside a `UWidgetSwitcher`. Its default `PanelClasses`, in tab order ([DAUIRoot.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIRoot.cpp)):

| # | Panel class | Tab | Opened by |
|---|---|---|---|
| 0 | `UDAUICharacterPanel` | Character (I) | I |
| 1 | `UDAUIQuestPanel` | Quests (L) | L |
| 2 | `UDAUIMarketPanel` | Market (B) | B |
| 3 | `UDAUIBankPanel` | Bank | Tab bar only |
| 4 | `UDAUIMapPanel` | Map (M) | M |
| 5 | `UDAUIBountyPanel` | Bounties (J) | J |
| 6 | `UDAUIJobBoardPanel` | Job board | Opens by itself when a job board is read |
| 7 | `UDAUIHirePanel` | Hirelings (H) | H |
| 8 | `UDAUISettingsPanel` | Settings | Esc with nothing open |

The hint line under the tabs reads: "Esc closes - press a screen's key again to close it - change keys in Settings". The test `DA.UI.Root.FullPanelRoster` checks this roster.

### Character, bags, gear and Tether (I)

`UDAUICharacterPanel` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUICharacterPanel.h)) shows the bags as a grid and the worn gear as a list, including the three Tether slots (gear that never drops on death; drawn in the accent colour).

- Click a bag slot to select it. Click another bag slot to move, merge or swap (`UDAInventoryComponent::RequestMoveItem`), or click a gear slot to wear it (`UDAEquipmentComponent::RequestEquip`).
- Click a worn item, then a bag slot, to take it off (`RequestUnequip` / `RequestMoveEquipped`).
- Buttons do the same without a second click:
  - **Wear** picks a regular slot first (`DAUICharacterLogic::FindEquipSlot`).
  - **Tether** only takes gear whose definition has `bTetherEligible`, and only into a free Tether slot (`DAUICharacterLogic::FindTetherSlot`). With none free it says "No free Tether slot takes that item."
  - **Take off** unequips the selected worn item.
  - **Split** moves half the stack (`SplitCount(Count) = Count / 2` for counts of 2 or more) into an empty bag slot with `RequestMoveItem`. It is disabled for a single item.
  - **Discard** needs two clicks ("Click Discard again to destroy this stack.") and then calls `RequestDiscardFromSlot`.
- The detail line shows name, count, weight each, "can be tethered" when eligible, and the description. The header shows "Bags X / Y weight".
- Refusals from the server show in red at the bottom. Nothing in the panel creates or moves an item by itself.

### Quest log (L)

`UDAUIQuestPanel`: left, every quest the player carries, finished work first; right, the chosen quest's giver ("Asked by ..."), place, what is asked, a progress bar, the reward ("held by the giver until you finish"), time left, and two buttons: **Turn in** (`UDAQuestComponent::RequestTurnIn`) and **Abandon** (press twice; `RequestAbandon`). With no quests: "You carry no work. Talk to people, or read the job board in a settlement, to find some."

### Job board

`UDAUIJobBoardPanel` opens on its own when the player reads an `ADAJobBoard`: the server's answer arrives through `UDAQuestComponent::OnBoardReceived`, `UDAUISubsystem::HandleBoard` opens the tab and hands the offers to the panel. Rows show the offer and time left with **Accept** (`RequestAccept`, ID-only). **Read again** calls `RequestBoard`. The board explains that rewards come out of the asker's own purse and are set aside when you accept, so they are paid even if the asker comes to harm.

### Hirelings (H)

`UDAUIHirePanel` lists everyone working for the player: task, wage per day, time left and loads of goods waiting. **Collect** (`UDAHireComponent::RequestCollect`) takes the goods; **Dismiss** (press twice, `RequestDismiss`) lets them go early with no refund. Hiring itself happens in the talk window, where the NPC names their price.

### Market (B)

`UDAUIMarketPanel` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIMarketPanel.h)) only works inside an `ADAMarketRegionVolume`; outside one the header reads "Stand in a market region to trade".

- **For sale here**: the region's listings with buy, sell and last price per item, paged with Prev / Next (`RequestListings`). The page size is inferred from the largest page the server has sent (`PageSizeSeen`).
- Picking an item asks for its order book (`RequestItemSummary`): "For sale (lowest first)" and "Wanted (highest first)".
- **Place an order**: Buy or Sell, a price each (accepts `250`, or `1l 5s 2d`) and a quantity. `DAUIMarketLogic` checks the draft (coin for a buy, held items for a sell, overflow-safe cost) and only enables **Place order** for a valid draft; the server re-checks everything (`RequestPlaceOrder`).
- **Sell from your bags** lists bag stacks aggregated by item.
- **Your orders**: click an open order to cancel it (`RequestCancelOrder`); **Collect** gathers proceeds (`RequestCollect`); **Refresh** reloads (`RequestMyOrders`).
- Footer explains holds and fees: "Up to {0} is held until the order fills. A listing fee applies to any part that waits on the book." / "Up to {0} before sales tax. Tax and any listing fee are set by the market."

### Bank

`UDAUIBankPanel` shows "Your Pack (Click to Deposit)" and "Town Vault (Click to Withdraw)". Clicking a stack deposits or withdraws **one** item (`UDABankComponent::RequestDepositItem` / `RequestWithdrawItem` with count 1). **Deposit 10 Coin** and **Withdraw 10 Coin** move 10 pence at a time (`RequestDepositCoins(10)` / `RequestWithdrawCoins(10)`). The server checks reach to an `ADABankVault`; away from one the panel says "Move closer to a Town Bank Vault to deposit or withdraw."

### Map (M)

`UDAUIMapPanel` draws the map picture (Project Settings > Game > DarkAge UI > Map Texture, or a flat parchment colour when unset) and, on top of it:

- the zone risk areas from every `ADAZoneRiskVolume`, lowest priority first so a safe town sits on top of the wilds (colours from `UDAUISettings::GetZoneRiskColor` and the colour-blind mode);
- market regions (`$` plus the region name, with the `MarketRegion_` prefix stripped);
- places you have discovered (`+`) and places seen from a lookout (`?`), from the local `UDADiscoveryComponent`;
- your own position and facing (`^`).

Other players are deliberately not shown. The legend reads: "Green: safe - Amber: borderland, some loot drops - Red: wilds, everything but Tether gear drops - $: market - +: place found - ?: seen from a lookout". The status line reads "Facing {heading} - {x} m east, {y} m north", with "(off the map)" when outside the picture, and "In market: {region}".

Convention (`DAUIMapLogic`): world +X is north (up on the map), +Y is east (right), yaw 0 faces north and yaw 90 faces east.

### Bounties (J)

`UDAUIBountyPanel` shows "Your standing" (your infamy tier, coloured; "there is a bounty on your head" when true) and the "Bounty board (players online)" with each target's total reward. Funders are never shown; rows you helped fund say "(includes yours)". Pick a player, type an amount ("Amount, e.g. 5s or 120") and press **Place bounty** (`UDAInfamyComponent::RequestPostBounty`). The server checks the minimum, your bounty cap and your funds, and takes the coin. While open, the board refreshes every 5 seconds (`BoardRefreshInterval = 5.f`, `RequestBountyBoard`). Bounties are collected by killing the target, so there is nothing to accept.

### Settings (Esc)

`UDAUISettingsPanel` has four tabs. Everything is per machine; nothing reaches the server.

| Tab | Rows | When it applies |
|---|---|---|
| Graphics | Window mode, Resolution, Render scale (steps of 5, 50 to 100 percent), Vertical sync, Frame limit, Overall preset, View distance, Shadows, Textures, Effects, Anti-aliasing, Post-processing, Foliage, Shading, Global illumination, Reflections. Buttons: **Auto-detect** (engine hardware benchmark), **Defaults**, **Apply**. | On Apply ("Changes take effect when you press Apply.") Graphics edits a draft of the engine's `UGameUserSettings`. |
| Audio | Master, Music, Effects, Ambience, Voices (steps of one tenth, shown as a percentage) | At once, saved on this computer ("Changes take effect at once and are saved on this computer.") |
| Controls | The seven screen keys (press a row, then a key; "Press a key (Esc cancels)"), then "Movement and combat" | At once. Taking a key another screen uses swaps the two (`UDAUIUserPrefs::SetHotkey`). Escape, mouse axes and touch cannot be bound (`DAUISettingsLogic::IsBindableKey`). |
| Interface | On screen: Quest tracker, First steps guide, Corner minimap, Names over people, Greetings from passers-by. Rules: d20 rolls on checks. Accessibility: Bark subtitles, Zone & marker palette, UI text size. | At once |

Quality levels offered: Low, Medium, High, Epic, Cinematic (`NumQualityLevels = 5`).

**Movement and combat rows** become rebindable only when the project turns on Enhanced Input user settings and gives each action a Player Mappable Key Settings name (Project Settings > Enhanced Input). Until then the tab shows a fixed reference ("These become rebindable here once the game marks them as player-mappable (Enhanced Input user settings).").

**Accessibility** rows:

- **Bark subtitles** toggles `UDAUISettings::bShowBarkSubtitles` and, with it, `bShowNpcGreetings`.
- **Zone & marker palette** cycles `EDAColorBlindMode`: Default, Deuteranopia, Protanopia, Tritanopia, High Contrast.
- **UI text size** cycles `UiTextScale` between 100, 115 and 130 percent (clamped 0.85 to 1.50).
- **d20 rolls on checks** toggles the dice subsystem (`UDADiceSubsystem::SetDnDRollsEnabled`; console variable `da.DnDRolls`).

### Talk window

`UDAUIDialogueWindow` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIDialogueWindow.h)) sits at the bottom of the screen (780 wide) and opens when the server's dialogue answer arrives (`UDAQuestComponent::OnDialogueReceived`). Lines appear one after another (one every 0.22 s, with a 0.15 s fade in), coloured by topic with small markers (`!`, `?`, `~`, `-`).

- **Work**: each offer with **Accept** (`UDAQuestComponent::RequestAccept`); finished work for this NPC with "Hand over: ..." and **Turn in** (`RequestTurnIn`).
- **Hire**: "Ask their wage: To labour / To stand guard" (`UDAHireComponent::RequestQuote`), then days with `<` and `>`, the quoted price per day ("paid up front") and **Hire** (`RequestHire`).
- **Trade** (shopkeepers): **Buy 1** and **Sell 1** at the prices the server sent (`UDAShopComponent::RequestBuy` / `RequestSell`), and **Haggle** (`RequestHaggle`); a won haggle gives "A friend's price" for a while.
- The first-hour guide may add one hint line (`UDAUIGuideSubsystem::AddDialogueHint`).
- It closes with **Farewell (Esc)**, Escape, or by walking more than `TalkWalkAwayDistance` (600 cm) from the NPC, or when the NPC is gone or dead (`UDAUISubsystem::CheckDialogueRange`).

### Crafting, merchant and remains window

`UDAUILoopWindow` (the "first playable loop" window) is opened by `UDAUILoopSubsystem` when a crafting station, a merchant or a set of remains is used (events in `FDALoopClientEvents`). Modes (`EDAUILoopMode`):

| Mode | Shows | Requests |
|---|---|---|
| Crafting station | Each recipe: name, seconds, inputs and outputs with how many you have; **Make**. Also "By hand, anywhere:" recipes. While a craft runs: "Stay at the station while you work; walking away spoils nothing but stops the work." | `UDAInventoryComponent::RequestCraft` |
| Merchant | Each line with what you have and what they have; **Buy 1**, **Buy 5**, **Sell 1**, and **Sell N** (as many as the merchant will take from you, `MaxPlayerSell`). Footer: your coin and their purse. "This merchant is closed." when closed. | Shopper `RequestBuy` / `RequestSell` |
| Remains | The items in the remains; **Take** and **Take all**. While the claim lasts: "For {0} more seconds only the fallen and their killer may take from these. Then anyone may." | Looter `RequestTakeSlot` / `RequestTakeAll` |

It closes with **Close (Esc)**, when the player walks farther than 1.6 times the actor's interaction range (`CloseRangeScale = 1.6f`), dies, or opens the main window. The always-on `UDAUILoopFeed` shows a short feed on the right ("+2 Log", coin changes, "You need the right tool") and a progress bar while a craft runs.

### Death message

When the player dies, the loop subsystem shows: "You died. Anything you dropped lies in your remains where you fell; others may take it once your claim runs out." The server also replicates an owner-only `FDADeathSummary` (`ADAPlayerState::LastDeathSummary`: death and remains location, zone tier, items dropped, killer name, preferred respawn) and fires `OnDeathSummaryUpdated`; on master no `DAUI` widget draws it yet (see Known gaps).

### Journal of discoveries (K)

`UDAUIJournalSubsystem` opens `UDAUIJournalWindow` with the journal key (K by default, `UDAUIJournalSettings::JournalKey`) and closes it with K or Escape. Left: collections and the places in them that the player knows of ("{0} of {1} places found"); right: the open page. With nothing found: "Nothing yet. Walk away from the road and see what is there." It reads the replicated `UDADiscoveryComponent` and sends nothing.

`UDAUIDiscoveryBanner` shows a banner near the top centre when something is found or learned: one at a time, fading 0.4 s between them, at most 6 queued, shown for `BannerSeconds` (5 s) and stretched for long text (22 letters per second, up to 14 s).

### Chat box

`UDAUIChatSubsystem` creates `UDAUIChatBox` for the local player: Enter opens it empty, `/` opens it with a slash typed, Enter sends, Escape closes. Tabs: All, Nearby, Region, Guild, Party, Whisper. Lines are prefixed `[Nearby]`, `[Region]`, `[Guild]`, `[Party]`, `[Whisper]` or `[System]`; whispers read `[To name]` / `[From name]`.

Slash commands parsed by `DAChatCommands::ParseLine` (in `DAGameplay`):

| Command | Aliases | Does |
|---|---|---|
| `/s` | `/say`, `/n`, `/near`, `/nearby` | Nearby channel |
| `/rg` | `/region`, `/z`, `/zone` | Region channel |
| `/g` | `/guild` | Guild channel |
| `/p` | `/party` | Party channel |
| `/w name message` | `/whisper`, `/t`, `/tell`, `/msg` | Whisper |
| `/r` | `/reply` | Reply to the last whisper |
| `/ignore name` | | Ignore (`RequestIgnore`) |
| `/unignore name` | | Stop ignoring (`RequestUnignore`) |
| `/help` | `/?` | List commands |
| `/dowse` | | Registered by `UDAUIChatSubsystem` itself: hold out a dowsing rod (`UDAInteractionComponent::RequestDowse`) |

Commands chat does not know go to handlers registered with `UDAUIChatSubsystem::RegisterSlashCommand`, then to a Blueprint `OnUnhandledSlashCommand` listener, otherwise the box says "Unknown command /{0}. Type /help." Handlers run on the client only, so anything that changes the game must still go through a server-checked request. Sending uses `UDAChatComponent::RequestSend`; the server decides who hears what.

Chat box styling properties (set in a Blueprint subclass): `BoxSize` 460 x 230, `ScreenOffset` (24, -190) from the bottom-left, `FontSize` 13, `MaxLines` 150, `IdleOpacity` 0.35, `ActiveOpacity` 0.85, `ChannelColors`, `Tabs`, and the events `OnLineAdded`, `OnInputOpened`, `OnInputClosed`. Config (optional, `DefaultGame.ini`):

```ini
[/Script/DAUI.DAUIChatSubsystem]
ChatBoxClass=/Game/DarkAge/UI/WBP_ChatBox.WBP_ChatBox_C
bEnabled=True
```

### Party frame

`UDAUIPartyFrame` sits top left (offset 24, 96): one row per partymate (leader first) with health from each member's own replicated attributes, an open invite ("{0} invites you to a party ({1}s)") with **Accept** / **Decline** (`UDAPartyComponent::RequestRespondToInvite`), and **Leave party** (`RequestLeave`). Server refusals are worded (for example "That party is full.", "Only the party leader can do that.", "Slow down a moment."). Restyle it with a Blueprint subclass set as **Party Frame Class** in Project Settings > Game > DarkAge UI.

### First-hour guide

`UDAUIGuideSubsystem` is the client side of the first-hour guide: what the HUD tracker shows while it runs, and hints from townspeople (a hint replaces a passer-by's greeting now and then, and adds one line to the talk window). The server (`UDAGuideSubsystem`) decides what is done; the client only words it. When the guide finishes the HUD toasts "You know your way around now. The rest is yours to find." for 6 s. Turning off "First steps guide" in Settings > Interface stops all of it.

---

## The HUD

`UDAUIHud` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIHud.h), [cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIHud.cpp)) is always on screen (viewport Z order 10). It is read-only: it polls the local player's ability system and components and never changes anything.

| Piece | Position (anchor, offset) | What it shows | Source of truth |
|---|---|---|---|
| Vitals | Bottom left (24, -24) | Health bar with "Health X / Y" (ceil), shield bar (only when `MaxShield > 0`), stamina bar "Stamina X / Y" (floor), posture bar "Posture X / Y", mana bar (only when `MaxMana > 0`), dodge line, combat status line, supply line | `UDAAttributeSet` attributes on the player state's ASC |
| Dodge indicator | In the vitals column | "DODGE - untouchable" (accent colour) while `State.Invulnerable`; "Dodging..." while `State.Dodging`; otherwise "Dodge ready" | `DAUIHudLogic::ResolveDodgeState`. The client's copy of these tags is predicted and cosmetic; the server decides hits. |
| Combat status | In the vitals column | Priority Dead > Downed > PostureBroken > Staggered > Parrying > Blocking > Healing > Invulnerable > Ready. Words: "DEAD - awaiting shrine", "DOWNED - bleedout", "POSTURE BROKEN", "PARRIED - staggered", "PARRY WINDOW", "GUARDING", "BANDAGING", "DODGE - untouchable", "Combat ready" | `DAUIHudLogic::ResolveCombatStatus` over `State.*` gameplay tags |
| Supply line | In the vitals column | "[X] Bandages: n \| Poultices: n" | `UDAInventoryComponent::CountItem` for `Item_Bandage` and `Item_HealingPoultice` |
| World clock | Top centre (0, 16) | Day, season, phase and hour, weather, for example "Day 3 • Autumn • Dusk 17:30 • Rain" | `ADAWorldEnvironment::GetSkyState` and the first weather region's report; `DAUIHudLogic::FormatWorldClock` |
| Lock-on target | Top centre (0, 48) | Name and health bar of the locked target | `UDALockOnComponent::GetLockedTarget` and the target's ASC |
| Interaction prompt | Centre, 60 percent down | A key cap and a label on a dark pill, for example `[E] Talk to Mira` | `UDAUISubsystem::UpdateInteraction` |
| Toast | Centre, 82 percent down | One message on a dark pill; default 3.5 s, minimum 0.5 s, fading over the last 0.75 s | `UDAUIHud::PushToast` (BlueprintCallable) |
| Tracker ("Work in hand") | Right edge, middle height (-24, 0), 260 wide | The first-hour guide's step while it runs, then up to 3 quests ("Bring to {giver} - {time} left" or "{progress} - {time} left"). Rebuilt every 0.5 s, only when something changed | `UDAQuestComponent` owner-only view, `UDAUIGuideSubsystem` |
| Controls legend | Bottom right (-24, -20) | Combat keys | Fixed text |
| Party frame | Top left (24, 96) | See above | `UDAPartyComponent` |
| Minimap | Top right by default | See below | `UDAUIMinimap` |

There is no separate compass widget: the world clock "replaces redundant large compass; minimap has its own compass" (comment in `UDAUIHud::RebuildWidget`). The minimap draws N/E/S/W letters and a "Facing ..." coordinates line.

There is no damage-number widget in `DAUI` on master.

### Interaction prompt and `IDAInteractable`

[`IDAInteractable`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Interaction/DAInteractable.h) (module `DAGameplay`) is the client-side interface for anything the player can walk up to and use:

| Function | Default | Meaning |
|---|---|---|
| `GetInteractionPrompt(const APawn*)` | empty | What to show ("Talk to Mira"). Empty means not usable right now, so no prompt. |
| `GetInteractionRange()` | 250 cm | How close the pawn must be. |
| `OnInteractLocal(APawn*)` | nothing | Runs on the local client when the player presses Interact. |

How the prompt finds a target (every 0.1 s, only while no window or talk window is open):

1. Take the player's view point and sweep a 30 cm sphere 400 cm along the view on `ECC_Visibility`, ignoring the pawn.
2. If the hit actor implements `IDAInteractable`, measure the distance **from the pawn, not the camera** (so a far camera cannot extend reach) and compare with `GetInteractionRange()`.
3. If in range and the prompt is not empty, show `[key] prompt`, with the key's display name from the player's Interact hotkey.

Implementations on master include `ADASimulationNpc`, `ADAMerchant`, `ADAJobBoard`, `ADACraftingStation`, `ADALootContainer` (range `LootRange * 0.8`), `ADABankVault`, `ADAGatherNode`, `ADAWarBanner`, `ADATavernDiceTable`, `ADATreasureSite`, `ADALoreMarker`, `ADADiscoverySite`, `ADAEnemyCharacter` and `ADACharacterBase`.

`OnInteractLocal` must never change the world itself. Anything that changes the world goes through a validated server request that re-checks distance and rules. The shared path is `IDAServerInteractable` plus `UDAInteractionComponent` ([DAServerInteraction.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Interaction/DAServerInteraction.h)): the server checks the rate limit, liveness and `GetServerInteractRange()` (default 350 cm, "a little above the client's prompt range") before calling `ServerInteract`, and answers with an `EDAInteractResult`.

### Nameplates

`UDAUINameplates` (viewport Z order 5, under the HUD) floats names over nearby NPC bodies ("Name, title") from the replicated title on each `ADASimulationNpc`, scanning every 0.25 s.

| Setting (`UDAUISettings`, category Nameplates) | Default |
|---|---|
| `bShowNpcNameplates` | true |
| `NameplateRange` | 1500 cm |
| `NameplateFadeDistance` | 400 cm (names fade over the last stretch of the range) |
| `MaxNameplates` | 20 (nearest win) |
| `NameplateHeight` | 120 cm above the capsule centre |
| `NameplateFontSize` | 13 |
| `bNameplatesNeedLineOfSight` | true (one line trace per visible name, a few times a second) |
| `bShowNpcGreetings` | true (what an NPC says when it greets you shows under its name for a few seconds) |

---

## The corner minimap

`UDAUIMinimap` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIMinimap.h), [cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIMinimap.cpp)) paints everything directly in `NativePaint` (no child widgets), so hundreds of markers cost one widget. It is client-only and read-only: it only looks at actors the client already has. It must sit in a `UCanvasPanel` slot (the HUD puts it there) and positions its own slot.

### Player controls

| Input | Does |
|---|---|
| N | Show / hide |
| Shift + N | Enter layout mode (the mouse cursor appears; the main window and talk window close) |
| = / - (or numpad + / -) | Zoom in / out one step |
| In layout mode: drag the map | Move it |
| In layout mode: drag the gold square in the inner corner (`ResizeHandleSize` 18) | Resize it (Ctrl + mouse wheel also resizes) |
| In layout mode: mouse wheel | Zoom |
| In layout mode: R | Turn the map with the camera (off = north stays up) |
| In layout mode: Backspace or Delete | Reset to the project defaults (and save) |
| In layout mode: Shift + N, N, Enter or Esc | Finish (and save) |

While editing, a legend of the marker colours shows. When you let go, the map hangs from the nearest screen corner, so it stays in place at any resolution. Layout, zoom, visibility and rotation are saved per player in `Saved/Config/<platform>/GameUserSettings.ini`, section `[/Script/DAUI.DAUIMinimapPrefs]` (`UDAUIMinimapPrefs`: `bSaved`, `bVisible`, `Corner`, `Offset`, `Size`, `ZoomMetres`, `bRotateWithPlayer`). Until `bSaved` is true the project defaults are used.

### Designer settings: Project Settings > Game > DarkAge UI - Minimap

Class `UDAUIMinimapSettings`, saved to `Config/DefaultGame.ini` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIMinimapSettings.h), defaults in [DAUIMinimapSettings.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Private/DAUIMinimapSettings.cpp)).

| Category | Setting | Default | Notes |
|---|---|---|---|
| General | `bEnabled` | true | Also the "Corner minimap" toggle in Settings > Interface |
| Layout | `DefaultCorner` | TopRight | TopLeft, TopRight, BottomLeft, BottomRight |
| Layout | `DefaultOffset` | (24, 24) | Pixels from the corner, before UI scale |
| Layout | `DefaultSize` | (240, 240) | |
| Layout | `MinSize` / `MaxSize` | (120, 120) / (560, 560) | |
| Layout | `bKeepSquare` | true | Off allows a wide strip (Square shape only) |
| Layout | `bPlayerCanMove` / `bPlayerCanResize` | true / true | |
| Layout | `ResizeHandleSize` | 18 | 8 to 40 |
| Layout | `Shape` | Square | Square shows the map picture; Circle shows it only through a Background Material |
| Layout | `bDefaultRotateWithPlayer` | false | |
| Layout | `bHideWhileWindowOpen` | false | Hide while the I/B/M/J window is open |
| Zoom | `ZoomLevelsMetres` | 40, 80, 150, 300, 600, 1200, 2500 | Metres from centre to edge, closest first |
| Zoom | `DefaultZoomMetres` | 150 | |
| Zoom | `bPlayerCanZoom` | true | |
| Look | `BackgroundBrush` / `BackgroundColor` | none / (0.09, 0.075, 0.055, 0.82) | Brush wins over the theme's `MinimapBackground` |
| Look | `BackgroundMaterial` | none | See "Map picture" below |
| Look | `bUseMapPicture` | true | Uses DarkAge UI > Map Texture and world bounds |
| Look | `FrameBrush` / `BorderColor` / `BorderThickness` | none / (0.80, 0.62, 0.28, 0.95) / 2 | Brush wins over the theme's `MinimapFrame` |
| Look | `GridSpacingMetres` / `GridColor` | 100 / white at 0.06 alpha | 0 = no grid |
| Look | `PlayerIcon` / `PlayerColor` / `PlayerSize` | chevron / (1, 0.95, 0.8) / 16 | |
| Look | `bShowViewCone` | true | |
| Look | `bShowCompassLetters` | true | N/E/S/W |
| Look | `bShowCoordinates` | true | Facing and position in metres under the map |
| Look | `LabelFontSize` / `LabelColor` | 10 / (0.95, 0.90, 0.78) | |
| Look | `LabelPrefixesToStrip` | `Region_`, `MarketRegion_`, `DAMarketRegion:` | Then underscores become spaces ("Region_city_01" becomes "city 01") |
| Ground View | `bLiveGroundView` | true | |
| Ground View | `GroundViewResolution` | 512 | 64 to 2048 |
| Ground View | `GroundViewInterval` | 0.1 s | |
| Ground View | `GroundViewHeight` | 50000 cm (500 m) | Must clear the tallest ground nearby |
| Ground View | `bGroundViewLit` | false | Off draws plain surface colours, readable at night |
| Markers | `Markers` | 9 rows (below) | |
| Roads | `bShowRoads` | true | |
| Roads | `RoadFiles` | `Lvl_SunderedReach` reads `Data/World/sundered_reach_sites.json` | Made by `scripts/editor/plan_settlements.py` |
| Roads | `RoadActorTag` | `MinimapRoad` | Tagged actors drawn along their spline, else along their longest side |
| Roads | `RoadColor` | (0.78, 0.66, 0.46, 0.85) | |
| Roads | `RoadWidthMetres` | 4.5 | Line thickens as you zoom in |
| Roads | `RoadMinThickness` / `RoadMaxThickness` | 1.5 / 6 | |
| Roads | `bShowRoadFileSites` / `SiteColor` | true / (0.95, 0.78, 0.35) | Marks road-file sites with no settlement marker within 60 m |
| Performance | `RescanSeconds` | 3 s | Fixed things re-scanned for streamed-in cells; moving things are read every frame |
| Keys | `ToggleKey` / `ZoomInKey` / `ZoomOutKey` | N / Equals / Hyphen | Raw keys, next to Enhanced Input |

### Marker rows

Each `FDAMinimapMarkerRule` names an actor class by soft path (so `DAUI` does not depend on the owning module; a missing class is skipped). Add a row to show something new; no code change. Rows draw in order, so later rows sit on top. The shipped defaults:

| Row | Class | Colour | Size | Special |
|---|---|---|---|---|
| Hunting grounds and danger | `/Script/DAEncounters.DAEnemySpawnRegion` | (0.85, 0.35, 0.2) | 7 | Radius ring (0.45 alpha), label `RegionName` up to 300 m zoom |
| Settlements | `/Script/DALivelihoods.DASettlement` | (0.95, 0.78, 0.35) | 10 | Radius ring (0.30 alpha), label `Region` up to 1200 m zoom |
| Markets | `/Script/DAGameplay.DAMarketRegionVolume` | (0.95, 0.85, 0.45) | 8 | Label `Region` |
| Gates | `/Script/DACharacters.DALevelGate` | (0.6, 0.5, 0.95) | 10 | Pinned to the edge |
| Job boards | `/Script/DALivelihoods.DAJobBoard` | (0.9, 0.9, 0.9) | 6 | Hidden past 300 m zoom |
| War banners | `/Script/DALivelihoods.DAWarBanner` | (0.85, 0.15, 0.15) | 9 | Pinned to the edge |
| Gathering spots | `/Script/DALivelihoods.DAGatherNode` | (0.45, 0.8, 0.35) | 5 | Within 150 m only, hidden past 300 m zoom |
| People | `/Script/DASimulation.DASimulationNpc` | (0.55, 0.8, 1.0) | 5 | Moves, dead flag `bDead`, hidden past 600 m zoom, at most 150 |
| Creatures and enemies | `/Script/DAEncounters.DAEnemyCharacter` | (0.95, 0.25, 0.2) | 5 | Moves, dead flag `IsDead`, calm animals coloured, hidden past 600 m zoom, at most 100 |

Rule fields: `bEnabled`, `DisplayName` (legend), `ActorClass`, `RequiredActorTag`, `bMoves`, `DeadFlag` (a bool property or no-argument bool function that is true once dead), `Icon` (UI-kit brush, tinted by `Color`), `Color`, `bColourCalmAnimals` with `CalmAnimalColor` (0.85, 0.75, 0.45: skittish and defensive animals read by name from the enemy definition's Animal settings, so wolves and monsters keep the row colour), `Size` (default 8), `bPinToEdge`, `MaxDistanceMetres` (0 = no limit), `HideWhenZoomedOutPastMetres` (0 = every zoom), `bDrawRadius` with `RadiusProperty` (default `Radius`) and `RadiusColor`, `LabelProperty` (name, string, text or primary-asset-id property) with `LabelMaxZoomMetres` (default 600), and `MaxCount` (default 100, nearest first).

If the Markers list was saved to `Config/DefaultGame.ini` before the dead-flag and calm-animal fields existed, set those two fields there by hand.

### Map picture and live ground view

- **Map picture**: the same picture and world bounds as the M screen (`UDAUISettings::MapTexture`, `WorldMin`, `WorldMax`). With a square, north-up minimap it is drawn directly.
- **Round or turning map**: make a UI-domain material with scalar parameters `CenterU`, `CenterV`, `SpanU`, `SpanV`, `Angle` (degrees) and a texture parameter `MapTexture`; sample `MapTexture` at `(UV - 0.5)` rotated by `Angle`, times `(SpanU, SpanV)`, plus `(CenterU, CenterV)`; mask to a circle if wanted; set it as **Background Material**.
- **Live ground view**: with no map picture and no Background Material (or **Use Map Picture** off), a square minimap shows a live top-down camera view of the ground under the markers. It is `ADAUIMinimapCapture` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIMinimapCapture.h)): a `NotPlaceable`, `Transient`, non-replicated actor with an orthographic `USceneCaptureComponent2D` drawing into a render target, spawned on the local machine only, rendering every `GroundViewInterval` and stopping shortly after the minimap is hidden. Trees and roofs hide what is under them, and a round minimap needs the Background Material instead.

### Minimap maths

`DAUIMinimapLogic` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIMinimapLogic.h), [extra](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIMinimapExtraLogic.h)) holds the pure functions: world to minimap pixels with and without turning, inside / pin-to-edge for square and circle, road segment clipping, zoom steps, corner snapping and on-screen clamping, size limits, label cleanup, ground-view texture size, and the calm-animal rule. Same convention as the map: +X north, +Y east, yaw 0 faces north; "local" points are pixels from the minimap centre, x right and y down.

---

## How it works

### Classes

| Class | Kind | Role |
|---|---|---|
| `UDAUISubsystem` | `UTickableWorldSubsystem` (Config = Game) | Owns the main window, HUD, nameplates and talk window for the local player; polls hotkeys; finds interaction targets; binds Escape and minimap keys; handles dialogue and job board answers. `RootClass` (config) can name a Blueprint subclass of `UDAUIRoot`. Never created on a dedicated server. |
| `UDAUIRoot` | `UUserWidget` | Tabbed window; `PanelClasses` list; coin readout; fade-in on open (Z order 50). |
| `UDAUIPanel` | Abstract `UUserWidget` | Base for screens: builds its layout in C++ when its widget tree is empty, reads the local `ADAPlayerState`. |
| `UDAUISlotButton` | `UButton` | A button that remembers its group and index, so one handler serves a whole grid (dynamic delegates cannot carry a payload). |
| `DAUIBuild` | namespace | Shared layout helpers: `Text`, `BoldText`, `Divider`, `Inset`, `KeyCap`, `SetFeedback`, `TextButton`, `SlotButton`, `ItemSlotButton`, `SetItemIcon`, `StyleBar`, `SetButtonColor`, and the palette (`PanelColor`, `SlotColor`, `SelectedColor`, `AccentColor`, `BadColor`, `DimTextColor`, `TextColor`, `RowColor`, `GoodColor`). |
| `UDAUIHud` | `UUserWidget` | The combat HUD (Z order 10). |
| `UDAUINameplates` | `UUserWidget` | Names over NPCs (Z order 5). |
| `UDAUIMinimap` / `ADAUIMinimapCapture` | `UUserWidget` / `AActor` | Corner minimap and its ground-view camera. |
| `UDAUIDialogueWindow` | `UUserWidget` | Talk window. |
| `UDAUILoopSubsystem`, `UDAUILoopWindow`, `UDAUILoopFeed` | Subsystem / widgets | Crafting, merchant and remains window plus the feed. |
| `UDAUIJournalSubsystem`, `UDAUIJournalWindow`, `UDAUIDiscoveryBanner` | Subsystem / widgets | Journal and discovery banner. |
| `UDAUIChatSubsystem`, `UDAUIChatBox` | Subsystem / widget | Chat. |
| `UDAUIPartyFrame` | `UUserWidget` | Party frame. |
| `UDAUIGuideSubsystem` | `UWorldSubsystem` | First-hour guide, client side. |
| `UDAUIUserPrefs` | `UObject` (Config = GameUserSettings) | The player's hotkeys, volumes, tracker and guide toggles. |
| `UDAUISettings`, `UDAUIMinimapSettings`, `UDAUIJournalSettings` | `UDeveloperSettings` | Project settings. |
| `UDAUITheme` | `UDataAsset` | Skin. |

### Pure logic, kept testable

Every screen keeps its decisions in a namespace of pure functions with no world or widget: `DAUIFormat` (coin text, coin parsing), `DAUICharacterLogic`, `DAUIMarketLogic`, `DAUIHudLogic`, `DAUIMapLogic`, `DAUIMinimapLogic`, `DAUIQuestLogic`, `DAUIShopLogic`, `DAUISettingsLogic`, `DAUIPartyLogic`, `DAUILoopLogic`, `DAUILoopText`, `DAUIJournalLogic`, `DAUIGuideText`. "Nothing here decides gameplay: it only words what the server already decided."

### How a screen builds its layout

1. `UDAUIPanel::RebuildWidget` checks whether the widget tree is empty. If a Blueprint subclass supplied its own tree, that is used; otherwise the panel's C++ `BuildLayout(UWidgetTree&)` constructs ordinary UMG widgets (`UVerticalBox`, `UUniformGridPanel`, `UScrollBox`, `UProgressBar`, `UEditableTextBox`, `UDAUISlotButton`) with the `DAUIBuild` helpers.
2. In `NativeConstruct` the panel binds button `OnClicked` / `OnSlotClicked` handlers and subscribes to component change events (inventory changed, coins changed, board received).
3. On a change event it rebuilds the affected rows. Bag slots are rebuilt on every change (fine at 30 slots, per the build checklist).
4. A button handler calls one `Request*` function with IDs and counts only, never with a balance, price or item it made up.
5. The server answers through replicated state or a client RPC; refusals come back as result codes that the panel words in red with `DAUIBuild::SetFeedback`.

```mermaid
sequenceDiagram
    participant P as Player
    participant W as DAUI panel (client)
    participant C as Component on ADAPlayerState (client copy)
    participant S as Same component (server)
    P->>W: clicks "Place order"
    W->>W: DAUIMarketLogic checks the draft (advisory)
    W->>C: RequestPlaceOrder(item ID, side, price, qty)
    C->>S: Server RPC (rate limited, owner only)
    S->>S: checks region, wallet, inventory, rules, moves items and coin
    S-->>C: replicated state / result
    C-->>W: change event
    W->>P: rows rebuilt, result shown
```

### Theme: `UDAUITheme`

`UDAUITheme` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUITheme.h)) is the look of every screen as data. Nothing in C++ names a pack. Project Settings > Game > DarkAge UI > **Theme** points at it (`Config/DefaultGame.ini` sets `Theme=/Game/DarkAge/UI/DA_UITheme.DA_UITheme`; that asset is in git). A missing or unset asset leaves the plain built-in look: rounded umber panels with a faint gold edge, buttons that light with a gold edge on hover, darken when pressed and fade when disabled.

| Field | Category | Used for |
|---|---|---|
| `WindowFrame` | Window | Behind the whole window (stretches to about 900 x 560, so it must 9-slice) |
| `SlotNormal`, `SlotHovered`, `SlotPressed`, `SlotSelected` | Slots | Bag, gear and list slots; also tabs, rows and buttons |
| `BodyFont`, `BoldFont` | Fonts | Body text and headings (size is set per use) |
| `BarBackground`, `HealthFill`, `StaminaFill`, `ShieldFill`, `ManaFill` | HUD | Bar trough and fills |
| `MinimapBackground`, `MinimapFrame` | Minimap | Behind and over the minimap (the minimap settings' brushes win when set) |

A brush counts as set when it has a resource object. Use Draw As = Box with margins for 9-slice frames. `scripts/editor/build_ui_theme.py` builds `DA_UITheme` from the tintable white shapes of the Adventurer's Inventory Kit (see [Editor Scripts and Tools](Editor-Scripts-and-Tools)).

---

## Server authority and replication

- `DAUI` never runs on a dedicated server and contains no server code. Each subsystem's `ShouldCreateSubsystem` / `DoesSupportWorldType` limits it to worlds with a local player.
- Screens read replicated state only: the player state's components (inventory, equipment, wallet, quests, hire, market, infamy, bank, party, chat, discovery) and level actors the client already has.
- Every change is a `Request*` call on a component; the component's server RPC validates ownership, rate limits and rules. Client-side checks (market draft, equip slot choice, bounty amount) are advisory and re-validated on the server.
- From the UI build review ([UI-Build-Checklist.md](https://github.com/Raio-Core/DA/blob/master/Docs/UI-Build-Checklist.md)): bounty requests (`ServerPostBounty`, `ServerRequestBountyBoard`) share one 0.5 s rate limiter, drop spam silently, reply to the owner only, never send funders, and take the coin through the bank before the bounty exists.
- `IDAInteractable::OnInteractLocal` runs on the client; anything that changes the world uses `IDAServerInteractable` / `UDAInteractionComponent`, which re-checks range and liveness on the server.
- Slash-command handlers registered in `UDAUIChatSubsystem` run on the client only.
- The player's preferences (`UDAUIUserPrefs`, `UDAUIMinimapPrefs`) are saved per machine and never sent anywhere.

---

## Data assets, settings and content

### Project Settings > Game > DarkAge UI (`UDAUISettings`)

| Category | Setting | Default | Notes |
|---|---|---|---|
| Theme | `Theme` | `/Game/DarkAge/UI/DA_UITheme` (from `DefaultGame.ini`) | Unset or missing uses the built-in look |
| HUD | `PartyFrameClass` | unset (C++ frame) | Blueprint subclass of `UDAUIPartyFrame` |
| Map | `MapTexture` | unset (flat parchment) | Also used by the minimap |
| Map | `WorldMin` / `WorldMax` | code default (-100000, -100000) / (100000, 100000); `DefaultGame.ini` sets (-400000, -400000) / (400000, 400000) for the 8 km Sundered Reach | World X/Y in cm at the picture's bottom-left and top-right |
| Nameplates | see the Nameplates table above | | |
| Talking | `TalkWalkAwayDistance` | 600 cm | |
| Accessibility | `bShowBarkSubtitles` | true | |
| Accessibility | `ColorBlindMode` | Default | |
| Accessibility | `UiTextScale` | 1.0 | 0.85 to 1.50 |
| Audio | `VolumeMix` | unset | Sound mix pushed to set volumes; with none, only Master works (it scales the whole game) |
| Audio | `MasterClass`, `MusicClass`, `EffectsClass`, `AmbientClass`, `VoiceClass` | unset | Each optional; a volume whose class is unset still saves but changes nothing through the mix |

Zone colours by palette (`UDAUISettings::GetZoneRiskColor`, alpha 0.30, or 0.38 for High Contrast):

| Mode | Safe | Partial (borderland) | Full loot (wilds) |
|---|---|---|---|
| Default | green (0.2, 0.7, 0.3) | amber (0.85, 0.65, 0.15) | red (0.85, 0.2, 0.15) |
| Deuteranopia / Protanopia | blue (0.20, 0.55, 0.90) | yellow (0.95, 0.80, 0.20) | vermilion (0.80, 0.35, 0.10) |
| Tritanopia | teal (0.15, 0.70, 0.65) | rose (0.90, 0.55, 0.70) | red (0.85, 0.15, 0.15) |
| High Contrast | cyan (0.10, 0.90, 0.90) | gold (1.00, 0.85, 0.00) | magenta (1.00, 0.15, 0.55) |

### Project Settings > Game > DarkAge UI - Journal (`UDAUIJournalSettings`)

| Setting | Default |
|---|---|
| `JournalKey` | K |
| `BannerSeconds` | 5 s (1 to 15) |

### Project Settings > Game > DarkAge UI - Minimap

See the minimap table above.

### Volumes

`UDAUIUserPrefs` defaults: `MasterVolume` 1.0, `MusicVolume` 0.8, `EffectsVolume` 1.0, `AmbientVolume` 1.0, `VoiceVolume` 1.0. `DAUIAudio::Apply` runs when the window is created and whenever a slider moves: Master scales the whole game (engine volume multiplier) unless `MasterClass` is set; Music, Ambience, Effects and Voice go to DAAudio's `FDAAudioVolumes::Set` and through the mix to any sound classes set. See [Audio](Audio).

### Item icons

Bag and gear slots show `UDAItemDefinition::Icon` through `DAUIBuild::SetItemIcon` (soft reference, loaded synchronously the first time, so the server never loads icons). Materials, foods and salves get icons from `Content/DarkAge/Data/ItemIcons.json` once the icon pack is copied in; other items need `Icon` set on the definition (`scripts/assign_item_icons.py` matches by name).

### Asset wishlist (optional skinning)

From [UI-Asset-Wishlist.md](https://github.com/Raio-Core/DA/blob/master/Docs/UI-Asset-Wishlist.md): unchanged purchased UI kits go under `Content/ThirdParty/UI/<PackName>/` with their licence file; anything reworked goes in `Content/DarkAge`. Fill the theme fields with a dark panel or parchment frame (9-slice), inventory cells in four states (about 64 x 64), a readable body font and a bold cut, a bar trough and four distinct bar fills (keep them distinct for colour-blind players, not just by hue). Icons should be 64 or 128 square. A top-down picture of the first level is wanted for the map.

---

## Saving

| What | Where | Class |
|---|---|---|
| Screen hotkeys, volumes, quest tracker and guide toggles | `Saved/Config/<platform>/GameUserSettings.ini` | `UDAUIUserPrefs` |
| Minimap layout, zoom, visibility, rotation | `GameUserSettings.ini`, `[/Script/DAUI.DAUIMinimapPrefs]` | `UDAUIMinimapPrefs` |
| Graphics | Engine `UGameUserSettings` | |
| Nameplates, greetings, accessibility toggles, minimap on/off | `SaveConfig()` on the `UDAUISettings` / `UDAUIMinimapSettings` defaults | |

The UI saves nothing on the server.

---

## Console and admin commands

`DAUI` registers no console commands. Related ones: `da.DnDRolls` (0/1, d20 rolls; also the Settings toggle), `da.Audio.Debug` ([Audio](Audio)), and the F10 admin panel and `da ...` commands ([Admin Suite and Debugging](Admin-Suite-and-Debugging)).

---

## Tests

Run with the filter `DA.UI` (or `DA.` for everything; see [Build and Test Guide](Build-and-Test-Guide)). 42 tests live in `Source/DAUI/Private/Tests`: 40 named `DA.UI.*` and 2 party-frame tests named `DA.Gameplay.Party.Frame.*`.

| Test | Covers |
|---|---|
| `DA.UI.Accessibility.ColorBlindPalettes` | Zone and marker colours per palette |
| `DA.UI.Character.EquipSlotChoice`, `DA.UI.Character.SlotChoices` | Which slot Wear / Tether / Split ask for |
| `DA.UI.Format.CoinText`, `DA.UI.Format.ParseCoins` | Coin words and parsing `3l 4s 2d` |
| `DA.UI.Guide.Way`, `DA.UI.Guide.Words` | First-hour guide wording |
| `DA.UI.Hud.BarFraction`, `.CombatStatusPriority`, `.DodgeState`, `.WorldClockFormat` | HUD helpers |
| `DA.UI.Journal.Page`, `DA.UI.Journal.Sections` | Journal text |
| `DA.UI.Loop.ClaimSecondsLeft`, `.FeedDiff`, `.MerchantRow`, `.RecipeRow` | Loop window rows and feed |
| `DA.UI.Map.Heading`, `DA.UI.Map.WorldToMap` | Map maths |
| `DA.UI.Market.Bags.AggregatesStacks`, `.Cost.OverflowSafe`, `.Draft.ChecksCoinsAndHeldItems`, `.Draft.RejectsBadInput`, `.Paging.Offsets`, `.Text.CoinsAndClaims` | Market logic |
| `DA.UI.Minimap.CalmAnimals`, `.ClipSegment`, `.GroundViewSize`, `.InsideAndEdge`, `.Layout`, `.SizeAndLabel`, `.WorldToLocal`, `.Zoom` | Minimap maths |
| `DA.UI.Root.FullPanelRoster` | The nine tabs |
| `DA.UI.Settings.CycleAndStep`, `.Hotkeys`, `.Lists`, `.Volume` | Settings helpers and hotkey swapping |
| `DA.UI.Shop.Buttons`, `DA.UI.Shop.Words` | Trade section wording |
| `DA.Gameplay.Party.Frame.Rows`, `DA.Gameplay.Party.Frame.Invite` | Party frame rows and invite |

### What to check in play (PIE)

1. Each key opens its own screen (I, L, B, M, J, H); the same key closes it; Esc closes; Esc with nothing open opens Settings.
2. Rebind a screen key in Settings > Controls; it works at once; taking a key another screen uses swaps them.
3. Read a job board: the Job board tab opens with offers; Accept moves one to the quest log and the HUD tracker.
4. Hire from the talk window, then Collect / Dismiss from Hirelings.
5. Graphics Apply, Defaults and Auto-detect; volumes change sound; Interface toggles take effect.
6. Minimap: N, Shift + N layout mode, drag, resize, R, Backspace, zoom; layout survives a restart.
7. With two clients on a listen or dedicated server: bounty board updates for both and never shows the funder.

---

## Known gaps and open work

- **Death summary screen**: `FDADeathSummary` replicates to the owner and `OnDeathSummaryUpdated` fires, but no `DAUI` widget shows it; the player gets only the loop subsystem's feed line.
- **Damage numbers** are on master with hit feedback; their look per damage type comes from the `DT_DamageNumbers` table once `build_combat_feedback.py` has made it.
- **UI text size**: `UiTextScale` is saved by the Settings screen but nothing else reads it yet, so text does not change size.
- **Colour-blind palette**: applied to the M map's zone patches only. `UDAUISettings::GetEnemyMarkerColor` exists but is not called; minimap rows keep their own colours.
- **Bark subtitles**: the toggle also flips greetings under nameplates; there is no separate subtitle widget.
- **Compass**: no HUD compass; the minimap's letters and coordinates line stand in. The discovery banner's header comment still says "under the compass".
- **Icons**: gear has no icons yet; market rows have no icons.
- **Market page size** is inferred from the largest page seen.
- **Bank** moves one item or 10 coin per click; there is no amount field.
- Movement and combat keys are not rebindable until the project enables Enhanced Input user settings and names each action.

---

## Related pages

- [Home](Home)
- [Architecture and Modules](Architecture-and-Modules)
- [Audio](Audio)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Build and Test Guide](Build-and-Test-Guide)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Items Recipes and Inventory](Items-Recipes-and-Inventory)
- [Equipment and Tether Slots](Equipment-and-Tether-Slots)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Town Bank](Town-Bank)
- [Quests](Quests)
- [Livelihoods and Jobs](Livelihoods-and-Jobs)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [First Playable Loop](First-Playable-Loop)
- [First Hour Guide](First-Hour-Guide)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [Parties and Chat](Parties-and-Chat)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [World Time and Weather](World-Time-and-Weather)
- [Dice and Checks](Dice-and-Checks)
- [Combat](Combat)
- [Stamina Sprint and Dodge](Stamina-Sprint-and-Dodge)
