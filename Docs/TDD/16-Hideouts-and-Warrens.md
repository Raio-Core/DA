# Bandit Hideouts and Rootrot Warrens

Status: unbuilt. Two more kinds of dungeon beside the barrow. Everything in [16-Barrow-Dungeons](16-Barrow-Dungeons.md) about
placing, hand-building, gates, lockouts and garrisons holds for them too; this page has only what differs.

| Kind | Dungeon | Gate | Dungeon Id |
| :--- | :--- | :--- | :--- |
| Bandit hideout | `ADABanditHideout` | `ADABanditHideoutGate` | `BanditHideout` |
| Rootrot warren | `ADARootrotWarren` | `ADARootrotWarrenGate` | `RootrotWarren` |

Both are `ADADungeon` with other defaults, so each has the same `Auto Layout` switch: on lays it out from `Seed` and `Rules`, off
builds the rooms and doors listed by hand. Each has its own boss lockout.

`Kit` on any dungeon changes only what it is built of. The generator profiles are `FDADungeonRules::BanditHideout()` and
`RootrotWarren()`; the garrisons are the functions of the same names on `FDADungeonGarrisonRules`.

## How they are built

| | Hideout | Warren |
| :--- | :--- | :--- |
| Layout | 5 yards on the way, 3 side yards, one level, short lanes | 7 caves, 4 side caves, three flights down, tunnels up to 16 m |
| Walls | Palisade of logs, open to the sky | Rock |
| Doorway | Gap between two posts, with a beam | Between two boulders, under a lintel |
| `Chamber` | Yard; a firepit from 3 by 3 cells | Cave |
| `Crypt` | Tent yard: tents in the corners, a firepit if bigger than 3 by 3 | Root den: twice the roots |
| Boss room | Lookout tower in one corner, braziers in the others | Rock pillars, roots |

Switches and chances for all of it are in `Dressing`, under Bandit Hideout and Rootrot Warren. The tower is scenery: it cannot be
climbed, because from the top players would see that the camp hangs 1 km above its gate.

## Meshes

Project Settings > DarkAge Dungeons has a list for each kit. A piece that is not listed uses the barrow's mesh. Because the meshes
come from several packs, an entry can also hold:

- `Fit`: moves, turns and scales the mesh to the size the kit expects (`FDADungeonKit::GetPlaceholder`).
- `Material`: on every part instead of the mesh's own. The ground, cave walls and tent canvas are the engine cube with a material.
- `Box Collision`: players bump into plain boxes instead of the mesh. On for all of these, so the server does not need the packs.

`Mesh Overrides` on one dungeon has the same fields.

| Pack folder | Used for |
| :--- | :--- |
| `/Game/Medieval_Environment/Medieval_Houses_Vol2` | Logs, posts, beams, tower |
| `/Game/Dungeon_Modular_V1` | Firepit, crate, barrel, ladder, torches, braziers, stairs |
| `/Game/DarkMedieval` | Sacks |
| `/Game/Megascans` | Ground |
| `/Game/SoulCave` | Cave rock, boulders, roots, stalactites, tent canvas |

**One step on the PC:** Soul Cave sits in `Content/DarkAge/Environment/SoulCave/Content/SoulCave`, but its assets refer to
`/Game/SoulCave`. With the editor closed, copy that inner `SoulCave` folder to `Content/SoulCave` (ignored by git). Until then the
warren's rocks and roots are grey boxes, and its cave walls and the tents are plain grey.

No tent or wooden watchtower was found in the packs, so both are put together from simple parts. A packaged build needs these
folders under Additional Asset Directories to Cook, like the barrow's, and the four materials need `Used with Instanced Static
Meshes`, which the editor sets by itself the first time they are shown.

## Who lives there

| | Hideout | Warren |
| :--- | :--- | :--- |
| Rooms | Bandits, poachers with bows, unpaid sellswords, crossbow deserters, a brute | Root-touched wretches, root-fed curs, severed runners, husks, rejoined roots deeper down |
| Boss | The Seal-Eater (`Boss_SealEater`) with a sellsword and a crossbow; bandits join at 50% | The Knot at the Graft-Stone (`Boss_GraftKnot`) with two runners; curs join at 60%, wretches at 30% |
| Drops | Coin, broken weapons, torn leathers, split mail, the captain's seal | Pale root, grey sap, now and then a Rootrot core, the knot's heartwood. No coin |

About 17 enemies in a hideout and 22 in a warren (19 in a barrow). Both bosses also live in the world already; pick others under
`Garrison` > `Boss` if they should be found in one place only. The root-gnawed bear is left out because it has no body yet.

Two new settings on every garrison:

- `Salvage`: finished gear in an enemy's own drops becomes damaged salvage, by weapon, metal armour and leather, with a factor on the
  chance. Off for barrows, where gear is left out as before.
- `Coin`: off = nobody there drops coin.

New items: `Item_BrokenWeapon`, `Item_SplitMail`, `Item_TornLeathers` and the catalyst `Item_RootrotCore`. Two broken weapons melt
down to one ingot and one split mail to two (forge); two torn leathers are retanned to one leather (tannery).

Known gaps:

- No recipe uses the Rootrot core yet, like the barrow catalysts: the catalyst crafting code has its own `cat_*` IDs.
- No chests. The `Treasure` rooms are marked and guarded.
- Numbers are tuned on paper only.

## Checking it

`DA.Dungeon.Show hideout 7` or `DA.Dungeon.Show warren 7` builds one above the first player; `DA.Dungeon.Gate hideout` puts its gate in
front of them. Look at: no gaps between logs, tents standing on the ground, nothing visible over the palisade but sky, roots flat
against the walls, enough light in the warren, and enemies walking around tents, fires and boulders.

`Automation RunTests DA.Encounters.Dungeon`.
