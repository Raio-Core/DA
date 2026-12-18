# DAUI: what the build thread should verify (PR 19)

Nothing in `Source/DAUI` or the bounty RPCs has been compiled or run.

## Authority review (done by reading the diff)

Server-side change: only `UDAInfamyComponent` (two Server RPCs, two Client replies) and the new `DABountyListing`.

- `ServerPostBounty(APlayerState*, int64)`: the client sends who and how much, nothing else. Server checks: owner connection only (component RPC), 0.5 s rate limit, target must be an `ADAPlayerState`, `0 < Coins <= FDACoinPurse::MaxCoins`, then `PostPlayerBounty` re-checks self-target, minimum, per-funder cap and funds, and takes the coin through the bank before the bounty exists. No client value is trusted as a balance or ID.
- `ServerRequestBountyBoard`: same rate limit, reply goes to the owner only. Rows are online players only, funders are never sent, the player-state pointer replaces any key or ID. `bFundedByViewer` tells a funder only about their own bounties.
- Rate-limited requests are dropped silently, so a spammer gets no reply. The two requests share one limiter.
- Fixed in review: `Summarize` was a scan per bounty (quadratic on a big board); now one pass.
- The rest of the UI only calls existing `Request*` functions; none creates or moves items or coin. Client-side checks (market draft, equip slot choice, bounty amount) are advisory and the server re-validates.
- `IDAInteractable::OnInteractLocal` runs on the client. An implementer must send a validated server request that re-checks distance and rules itself.
- Open risk, not changed: the per-funder bounty cap and alt/guildmate checks are the only brake on bounty farming (post on an alt, kill). They live in the existing ledger, not in this PR.

## Compile

1. New module `DAUI` (`ClientOnly` in `DA.uproject`; in DA, DAClient and DAEditor targets, not DAServer). Confirm DAServer still builds and never loads it.
2. Likely trouble spots: `UTickableWorldSubsystem::GetStatId`; `UInputComponent::BindKey` with member pointers; `UEditableTextBox::OnTextChanged` handlers; `UScrollBox`, `UUniformGridPanel`, `UProgressBar`, `UCanvasPanelSlot` calls; runtime `WidgetTree->ConstructWidget<UDAUISlotButton>`; `Cast<IDAInteractable>`; `TObjectPtr<APlayerState>` in `FDABountyListing` through a Client RPC.
3. Tests: `DA.UI` (Format, Character, Market, Hud) and `DA.Gameplay.BountyListing`.

## In the editor (PIE, listen server plus one client, then dedicated server plus client)

Keys: **I** Character, **M** Market, **J** Bounties, **Esc** closes, **E** interacts. All are raw `BindKey`s on the player controller's input component, added next to Enhanced Input.
- Each key opens its tab; pressing the same key again closes. Esc closes from any tab.
- Opening shows the mouse cursor; closing returns to game-only input and the cursor hides. Camera and movement still work after closing.
- Check E, I, M, J, Esc against your Input Mapping Contexts for clashes (an Enhanced Input action on the same key may swallow or double-fire). Esc also fires while typing in a market or bounty text box and closes the window.
- Keys do nothing before the player state exists, and survive respawn and travel (the window is rebuilt when the controller changes).

Character: bags show names (and icons once `Icon` is set); click-select then click-target moves, merges and swaps; Wear picks a regular slot first; Tether button only takes eligible gear; Take off and unequip-by-click work; Split needs a free slot; Discard needs two clicks. Refusals show red text. Three Tether slots show in the accent colour.
Market: with no region, the header says to stand in one. Inside an `ADAMarketRegionVolume`: listings load, paging works, item summary shows, order form enables Place only for a valid draft, own orders cancel, Collect works, fees and rejections appear at the bottom. Price accepts `120`, `3l 4s 2d`.
Bounties: your tier shows; board refreshes every 5 s while open; with two clients, post on the other player: coin leaves the funder, the row appears for both, the target sees the total on their own head, the funder never appears anywhere.
HUD: bars follow damage and stamina spend; "DODGE - untouchable" lights during the dodge i-frame window.
Interaction: an actor implementing `IDAInteractable` in front of the camera and in range shows `[E] ...`; none shows nothing; prompt hides while the window is open.

## Known gaps

No item icons until `Icon` is set (`scripts/assign_item_icons.py` is unrun, editor Python). Market rows have no icons. Market page size is inferred from the largest page seen. Slots are rebuilt on every change (fine at 30 slots).

## HUD minimap (feature/hud-minimap, unbuilt)

Files: `DAUIMinimap`, `DAUIMinimapCapture`, `DAUIMinimapLogic`, `DAUIMinimapPrefs`, `DAUIMinimapTypes`, wired in `DAUIHud` and `DAUISubsystem`. `DAUI` now depends privately on `DAEncounters` and `DASimulation`, read-only, to tell enemies, animals and simulated NPCs apart.

Compile trouble spots: `ADAUIMinimapCapture` (`USceneCaptureComponent2D` show flags `SetAtmosphere`/`SetVolumetricFog`, `UTextureRenderTarget2D::InitAutoFormat`), `FSlateBrush::SetUVRegion(FBox2f)`, the rounded-box dot brush (`ESlateBrushRoundingType::HalfHeightRadius`), `UImage::SetDesiredSizeOverride`, the mouse overrides on `UDAUIMinimap` (`NativeOnMouseCaptureLost`, `FReply::CaptureMouse(TakeWidget())`), nested non-reflected `enum class` and struct inside the `UCLASS`. Tests: `DA.UI.Minimap`.

Editor setup: nothing is required. Optional, in Project Settings > Game > DarkAge UI > Minimap:
- **Minimap Background**: Scene Capture (default, live top-down camera, no art), Map Texture (crops the map screen's picture; set Map Texture, World Min and World Max to match it), or Plain.
- **Capture Height** must clear the tallest ground near the player (default 500 m). **Capture Lit** off draws unlit surface colours, readable at night.
- **Minimap Class**: a Blueprint subclass of `DAUIMinimap` changes colours, sizes and scan rate in Class Defaults. Do not add widgets in its designer; the layout is built in C++.
- **Show Other Players** is off: the map screen hides players too, and a minimap that shows them is a radar in PvP.
- Theme: `DAUITheme` has a new **Minimap Frame** brush (Box or Border draw mode).
- Any actor with the tag `Minimap.Hidden` never gets a dot.

In PIE:
- The minimap shows top right with your arrow in the middle. Dots: green simulated NPCs, red enemies and wolves, tan skittish or defensive animals. Dead ones vanish.
- **N** hides and shows it; **+ / -** (or numpad) zoom. Open any screen (I, B, M, J) and the minimap gets buttons and a grip: drag it anywhere and it snaps to the nearest corner, drag the grip on its inner corner to resize, use the mouse wheel to zoom, "N up"/"Turn" switches between north-up and turning with the camera, Reset puts it back.
- Quit and restart: position, size, zoom, rotation and hidden state come back (saved in `Saved/Config/<Platform>/GameUserSettings.ini`, section `/Script/DAUI.DAUIMinimapPrefs`).
- Resize the game window: the minimap stays on screen and keeps its corner.
- Check N, =, -, numpad + and - against the Input Mapping Contexts for clashes.
- Cost: `stat scenerendering` or `profilegpu` with the minimap open; raise Capture Interval or lower Capture Resolution if the capture is expensive. Trees and roofs hide the ground under them from above.

Known gaps: square only (a round minimap needs a masked material); no quest, market or party pins yet; guildmates are not shown even with players hidden; enemy definitions load on the client the first time a new kind comes near, which may hitch once.
