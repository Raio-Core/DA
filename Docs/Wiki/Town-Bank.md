# Town Bank

Per-player safe storage in town. Every player has a 40-slot bank vault and a coin reserve held on the server. What is in the bank is not carried, so it can never drop on death in any zone tier; it is reached by standing at a town bank vault (`ADABankVault`) and moving goods or coin between the bag or purse and the vault. Like every other store in DarkAge, the vault is a plain `FDAInventory` with the same all-or-nothing rules, and coin only moves between the player's own purse and the player's own reserve: nothing is created or destroyed.

The code labels it "Stage 2.0 Economy & Storage". Module: `DAGameplay` (`Public/Bank/DABankVault.h`), with the screen in `DAUI` (`UDAUIBankPanel`).

---

## How it plays

1. Walk up to a town bank vault. The prompt reads **"[E] Open Town Bank Vault"** (the vault's `VaultName`).
2. Press **E**. The Bank screen opens as a tab ("Bank") in the main window. Pressing E again toggles it.
3. The screen shows a coin line, "Purse: X | Town Vault: Y", and two columns:
   - **Your Pack (Click to Deposit):** each item you carry, summed across stacks, as "ItemId xCount". Click a row to deposit **one** unit.
   - **Town Vault (Click to Withdraw):** each item in the vault. Click a row to withdraw one unit.
4. **Deposit 10 Coin** and **Withdraw 10 Coin** buttons move coin in steps of 10.
5. If you are not near a vault, the screen says "Move closer to a Town Bank Vault to deposit or withdraw." and sends nothing.
6. The bank is the same everywhere: any vault in the world opens the same per-player vault and reserve.
7. Death: the bank is on the player state, not the body, so nothing in it can drop in Safe, Partial or Full loot zones (see [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)).

### End-to-end flow

```mermaid
sequenceDiagram
    participant UI as UDAUIBankPanel (owning client)
    participant BC as UDABankComponent (server)
    participant V as ADABankVault (world)
    participant Inv as UDAInventoryComponent
    participant W as UDAWalletComponent
    UI->>UI: EnsureVaultInReach (client-side courtesy check)
    UI->>BC: RequestDepositItem(ItemId, 1)  [Server, Reliable]
    BC->>V: FindVaultInReach(pawn) within 450 cm?
    alt no pawn, no inventory or no vault in reach
        BC-->>UI: (nothing happens)
    else in reach
        BC->>BC: copy bag + copy vault, TransferItem (all or nothing)
        BC->>Inv: CommitServerInventory(bag copy)
        BC->>BC: VaultInventory = vault copy, OnBankChanged
        BC-->>UI: VaultInventory replicates (owner only) -> OnRep -> OnBankChanged -> Redraw
        Inv-->>UI: changed bag slots replicate (owner only)
    end
```

Coin works the same way with `RequestDepositCoins(Amount)` / `RequestWithdrawCoins(Amount)` and the wallet.

---

## Rules and numbers

| Rule | Value | Where |
|---|---|---|
| Vault slots | `UDABankComponent::DefaultVaultSlots = 40` | Set in the component constructor (`VaultInventory.Initialize(40, 0)`). |
| Vault weight limit | none (0) | Same. |
| Stack sizes | each item's `MaxStack` | Normal `FDAInventory` stacking. |
| Server reach | `ADABankVault::FindVaultInReach(Body, MaxRange = 450)` cm | Nearest vault within range; the range is clamped to at least 50. |
| Prompt range | `ADABankVault::InteractionRange = 250` cm (min 50) | When the E prompt appears. |
| Coin cap | `FDACoinPurse::MaxCoins` = 10^15 | A deposit that would push the reserve past the cap is refused. |
| UI steps | 1 item per click, 10 coin per button | `UDAUIBankPanel`. The server accepts any positive amount. |

### Item transfer (`UDABankComponent::TransferItem`)

A static, world-free helper used for both directions:

1. `Count <= 0` or no item ID: `InvalidCount`.
2. `From` holds fewer than `Count`: `NotEnoughItems`.
3. `To.CanAddItem(Catalog, ItemId, Count)` fails (no room, unknown item, over weight): that result.
4. `From.RemoveItem`, then `To.AddItem`. If the add fails anyway, the items are put back in `From` and the failure is returned.

Deposits take from the **last** bag slots first (the `RemoveItem` rule) and stack into the vault's existing stacks first, then fill empty vault slots.

### Server operations

| Call | Rule |
|---|---|
| `ServerDepositItem(PlayerInv, ItemId, Count)` | Authority required. Runs `TransferItem` on copies of the bag and vault, commits the bag with `CommitServerInventory`, then the vault. Fires `OnBankChanged`. |
| `ServerWithdrawItem(PlayerInv, ItemId, Count)` | Same, the other way. |
| `ServerDepositCoins(Wallet, Amount)` | Authority, `Amount > 0`, the wallet can afford it, and `StoredCoins + Amount` stays within `MaxCoins`. Then `Wallet.RemoveCoins`, `StoredCoins += Amount`, `OnBankChanged`. |
| `ServerWithdrawCoins(Wallet, Amount)` | Authority, `Amount > 0`, `StoredCoins >= Amount`, and `Wallet.AddCoins` succeeds (the purse has room). Then `StoredCoins -= Amount`. |

Off the server, the item calls return `UnknownItem` and the coin calls return false.

### Coin conservation

Depositing moves coin from the wallet into the reserve and withdrawing moves it back; the sum of purse and reserve never changes. The economy dashboard counts reserves as their own line of the money supply (`FDAEconomySnapshot::BankVaultSupply`, summed over online players), and `GetTotalCoinSupply()` adds wallets, bank reserves, guild treasuries and market escrow. Bank moves are not recorded as faucets or sinks. See [Regional Markets and Coin](Regional-Markets-and-Coin#coin-conservation).

---

## How it works

| Type | File | Role |
|---|---|---|
| `UDABankComponent` | [`DAGameplay/Public/Bank/DABankVault.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Bank/DABankVault.h) | Per-player vault (`FDAInventory VaultInventory`) and reserve (`int64 StoredCoins`) on `ADAPlayerState`. Created in the player state constructor as `BankComponent`; `ADAPlayerState::GetBankComponent()` returns it. |
| `ADABankVault` | same | Placeable vault actor implementing `IDAInteractable`. Holds no storage: it only marks where the bank can be used and opens the screen. |
| `UDAUIBankPanel` | [`DAUI/Public/DAUIBankPanel.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIBankPanel.h) | The Bank tab in `UDAUIRoot`. Builds its layout in C++ and only calls the component's `Request*` functions. |
| `FDALoopClientEvents::OnOpenBank` | `DAGameplay/Public/Loop/DALoopEvents.h` | Client event the vault fires on E; `UDAUILoopSubsystem` toggles the Bank panel for the local pawn. |

### `ADABankVault`

| Property | Default | Notes |
|---|---|---|
| `Mesh` | `UStaticMeshComponent`, **no mesh set** | Give a Blueprint subclass a mesh. Unlike crafting stations and gather nodes, there is no engine placeholder shape. |
| `VaultName` | "Town Bank Vault" | Shown in the prompt. |
| `InteractionRange` | 250 cm | |
| `bReplicates` | true | |

`OnInteractLocal` broadcasts `FDALoopClientEvents::OnOpenBank(this, Interactor)` on the client. `FindVaultInReach` iterates every `ADABankVault` in the body's world and returns the nearest one within range (vaults are few).

### Where vaults come from

- Placed by hand in a level (or as a Blueprint with a mesh).
- The world populator (`UDAWorldPopulatorSubsystem::SpawnSettlementKit`, module `DA`) spawns one at offset (0, -350, 0) cm from every city, hold, town and village site, next to the respawn shrine, the four crafting stations and the merchant. See [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality#settlement-kit).

### The screen (`UDAUIBankPanel`)

- `OnPanelShown` binds to the component's native `OnBankChanged` and redraws on every change.
- `Redraw` lists bag items (from `UDAInventoryComponent`) and vault items (from `GetVaultInventory()`), aggregated by item ID, with counts, plus the purse and reserve.
- Each action first runs `EnsureVaultInReach()` on the client (the same `FindVaultInReach` with the 450 cm default) so the player gets a message instead of a silent refusal. The server checks again regardless.
- Rows show the raw item ID (`FText::FromName`), not the item's display name.

---

## Server authority and replication

- The four requests are themselves `UFUNCTION(Server, Reliable, BlueprintCallable)`: `RequestDepositItem(FName ItemId, int32 Count)`, `RequestWithdrawItem(FName ItemId, int32 Count)`, `RequestDepositCoins(int64 Amount)`, `RequestWithdrawCoins(int64 Amount)`.
- Each server handler takes the owning `ADAPlayerState`, its pawn, and its inventory or wallet from the server's own state, and requires `ADABankVault::FindVaultInReach(*Pawn)` (450 cm from the pawn the server knows). No pawn (dead or not spawned), no component or no vault in reach: the request is dropped.
- The client sends an item ID and a count, but nothing it sends can create anything: a deposit only moves what the server's copy of the bag holds, and a withdrawal only what the vault holds.
- `VaultInventory` and `StoredCoins` replicate with `COND_OwnerOnly` (with `OnRep_VaultInventory` / `OnRep_StoredCoins` firing `OnBankChanged`). Nobody else sees what is in another player's bank.
- Bag changes replicate through the inventory component's own owner-only fast array; coin through the wallet's owner-only purse.

---

## Data assets, settings and content

There is no data asset or Project Settings section for the bank. Tuning lives in code and on the actor:

| What | Where |
|---|---|
| Vault size | `UDABankComponent::DefaultVaultSlots` (constant, 40). |
| Reach | `FindVaultInReach` default 450 cm (code), `InteractionRange` per vault (instance). |
| Vault look and name | `Mesh`, `VaultName` on an `ADABankVault` Blueprint or instance. |

---

## Saving

**The bank is not saved on master.** `UDABankComponent` registers no save section with `UDAPersistenceSubsystem`, and `FDAPlayerSaveRecord` holds only the bag (`Slots`), the purse (`Coins`) and other systems' sections. After a server restart every vault is empty and every reserve is 0. Items and coin deposited before the restart are lost. See [Server Persistence](Server-Persistence).

---

## Console and admin commands

No admin command reads or edits a bank directly. `da inspect` and `da economy` (which shows the bank reserve total) are covered on [Admin Suite and Debugging](Admin-Suite-and-Debugging) and [Regional Markets and Coin](Regional-Markets-and-Coin#console-and-admin-commands).

---

## Tests

| Test | File | Covers |
|---|---|---|
| `DA.Gameplay.Bank.TransferItemConservation` | [`DABankTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DABankTests.cpp) | `TransferItem` rejects a bad count; deposit 10 of 15 leaves 5 in the bag and 10 in the vault; withdraw restores 15 and empties the vault. |
| `DA.Gameplay.Bank.CoinsAndVaultReach` | same | In a throwaway world: grant 500, deposit 300 (wallet 200, bank 300, `OnBankChanged` fired once), an overdraft deposit of 250 is refused, withdraw 150; a vault at 200 cm is in reach and at 1000 cm is not (450 cm range). |
| `DA.Gameplay.Bank.DepositWithdrawItems` | [`Combat/DACombatTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Combat/DACombatTests.cpp) | Item deposit and withdrawal with a stub catalog. |
| `DA.Gameplay.Economy.Dashboard.*` | `DAEconomyDashboardTests.cpp` | The dashboard's supply totals, including the bank reserve line. |

---

## Known gaps and open work

- **Not persisted.** The biggest gap: everything in the bank is lost on a server restart.
- **No feedback for server refusals.** The request RPCs return nothing to the client; a refused deposit (bag full, vault full, purse full, out of reach) only shows as nothing changing. The panel's client-side reach check covers the most common case.
- **No rate limit** on bank requests, unlike market, merchant and shop requests.
- `ADABankVault` has no placeholder mesh, so a code-spawned vault (the settlement kit) is invisible until a Blueprint gives it one, and may not be found by the interaction trace.
- The screen moves one item or 10 coin per click and shows item IDs rather than display names or icons.
- The bank reserve is not part of the persistence coin ledger that markets use, so coin conservation across restarts does not cover it (because it is not saved at all).
- No bank fees, no per-town vaults, no shared guild bank.

---

## Related pages

- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Server Persistence](Server-Persistence)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
