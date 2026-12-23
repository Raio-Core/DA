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

Materials, most foods and salves get icons from `ItemIcons.json` once the icon pack is copied in (see `Docs/TDD/06-Items-and-Inventory.md`); gear has none yet. Market rows have no icons. Market page size is inferred from the largest page seen. Slots are rebuilt on every change (fine at 30 slots).
