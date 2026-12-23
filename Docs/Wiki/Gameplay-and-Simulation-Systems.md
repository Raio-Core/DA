# Gameplay & Simulation Systems

## 1. Living World & NPC Simulation (`DASimulation` + `DALivelihoods`)
- **43 Settlements across Sundered Reach (8 km map, 52 roads):** NPCs follow daily work shifts, walk errands, tend farms & livestock, run shops, and trade in regional markets based on settlement needs.
- **Social & Visual Polish:** Visible NPC bodies, pack looks, smooth motion, glance-and-greet head turns, talk windows, and nameplates.
- **World Naming (`FDAWorldNames`):** Dialogue, quests, and war banners display human-readable region and faction names rather than raw IDs.

## 2. Combat, Survival & Progression (`DAGameplay` + `DAEncounters`)
- **Classless Use-Based Skills:** 14 skill presets with progression and power-rating tracking.
- **Stamina, Sprint & Combat:** Stamina-gated actions, gathering (`ADAGatherNode` mining/logging/skinning/herbalism), and crafting (`ADACraftingStation`).
- **Enemies & Bosses:** 9 Rootrot enemies, outlaws/deserters representing all 10 powers, 4 bosses, and trophy drops.
- **Seasonal PvP & Economy:** Seasonal PvP rulesets, wallet/bounty bank (`DAWalletBountyBank`), and player-to-player / NPC trade.

## 3. HUD, Minimap & Social (`DAUI` + `DAQuests`)
- **Corner Minimap & Ground View:** Live top-down corner minimap with ground-view support, dead-marker hiding, and calm-animal color coding.
- **Parties & Chat:** Party grouping, in-game chat, and `/p` party chat channel.
- **Quests & Bounties:** Bounty coin adapters, quest tracking, and escort quest groundwork.
