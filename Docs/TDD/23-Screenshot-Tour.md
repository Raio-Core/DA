# Screenshot tour: check the look without playing

`scripts/editor/screenshot_tour.py` flies a camera to every town, crafting station, gather node, chest, bell, merchant,
job board, dice table, shrine, vault, discovery marker, war banner and dungeon in the open map, saves one picture of
each and builds a contact sheet. It is for checking art (placeholder swaps, lighting, dressing) by eye, and for handing
pictures to anyone reviewing the game who cannot run it: Claude Code, Kilo Code, a reviewer on GitHub.

It only looks. It never edits the level, an actor or a setting, and everything it writes goes under `Saved/`, which git
ignores.

## Running it

Editor open on `Lvl_SunderedReach`, Output Log in Python mode:

```
py "D:/Work Station/Projects/UE/DA/scripts/editor/screenshot_tour.py" plan
py "D:/Work Station/Projects/UE/DA/scripts/editor/screenshot_tour.py" shoot
```

`plan` writes `Saved/DarkAgeArt/Tour/plan.md`, a list of every stop, and takes no pictures. `shoot` takes them; leave
the editor alone until the Output Log says `tour done` (roughly half a second a stop, plus a few seconds the first time
textures stream in). `stop` ends a tour early and puts the camera back.

### Editor, Simulate or Play

| Where | What is found | Camera |
| --- | --- | --- |
| Editor (not playing) | Towns from `Data/World/sundered_reach_sites.json`, plus actors placed in the level | Editor viewport |
| **Simulate (Alt+S), best** | The above plus everything the server spawns at begin play (`DAWorldPopulatorSubsystem` spawns most stations, nodes, merchants, job boards, shrines and vaults) | Editor viewport, no player body in the way |
| Play (PIE) | Same as Simulate | A camera the tour spawns; the view goes back to the player afterwards |

Placeholder art (`UDAPlaceholderArtSubsystem`) and the other look-only systems only run in Simulate or Play, so take
the tour there to see the dressed world.

### Narrowing a tour

Words after the mode narrow it:

| Word | Meaning |
| --- | --- |
| `towns`, `settlements`, `stations`, `nodes`, `treasure`, `town_props`, `markers`, `battle_and_siege`, `dungeons` | only those categories |
| `max=N` | at most N of each kind (N forges, N trees, N cities) |
| `near=city_01` | only stops within 300 m of that site; `near=city_01:800` for 800 m |

Example: `shoot stations nodes max=2 near=city_01` takes two of each station and node kind around the first city.

## What it writes

`Saved/DarkAgeArt/Tour/<date>_<time>/`:

- one `.png` per stop, in a folder per category, named by kind, number and nearest site, for example
  `stations/Forge_03_city_01_y210.png` (`_y210` is the side it was shot from when a category uses two sides);
- `index.html`, the contact sheet: every picture with its kind, name, nearest site and position;
- `tour.json`: every stop with the target's centre and radius, the planned camera, the camera actually used (after
  moving in front of walls and above the ground), the file and whether it worked;
- `summary.md`: counts per kind and the stops that have no picture, with why.

`compare` writes `compare.html` into the newer of the last two tours: the same stop from both, side by side, matched by
category, kind, nearest site and number. `compare <older-folder> <newer-folder>` picks two. Use it before and after an
art change.

## How the camera is placed

For each target the script takes its bounds (or, for towns, a radius by kind; for placed settlements, their `Radius`)
and stands back `distance` radii along the category's `yaws` and `pitch`, never closer than `min_distance_cm` and never
so close that the target overflows the 90 degree view. Before each picture it traces from the target to the camera: if
a wall, roof or hill is in between, the camera moves to just in front of it. It then traces down and lifts the camera
above the ground if it ended up under the terrain, and turns it back toward the target.

All of this is set in `Data/Art/screenshot_tour.json`:

| Field | Meaning |
| --- | --- |
| `output.folder` | where tours go, under the project |
| `output.resolution` | picture size, default 1600 x 900 |
| `output.settle_frames` | frames to wait after each move before the picture, so streaming and lighting catch up |
| `output.shot_timeout_seconds` | how long to wait for a picture before marking it missing |
| `categories[].classes` | actor classes (children included); a class not built yet (an open PR) is skipped and noted |
| `categories[].sub_property` | property that names the kind (`StationTag`, `Kind`), used in names and grouping |
| `categories[].yaws`, `pitch`, `distance`, `min_distance_cm` | framing, see above |
| `categories[].max_per_group` | 0 takes every actor; a number caps each kind |
| `skip_label_starts` | actor labels to leave out (admin and debug actors) |

## Pictures for reviewers who cannot run the game

Commit nothing from `Saved/`. To show a reviewer the look, attach a few pictures to the pull request or issue, or zip
the tour folder. The reviewer reads `summary.md` and `tour.json` first; the file names alone tell them what each picture
is.

## If no pictures appear

The script asks for each picture with `AutomationLibrary.take_high_res_screenshot`. If the first picture never arrives
it switches to the `HighResShot` console command for the rest of the tour and says so in the log and in `summary.md`.
Pictures that `HighResShot` writes to `Saved/Screenshots` are moved into the tour folder. If both fail, check that the
level viewport is visible (not minimised) and is the last one clicked.

## Checking the script without Unreal

```
python scripts/editor/screenshot_tour.py selftest
```

checks the framing sums, the stop planner and the pages, and writes sample pages to `Saved/DarkAgeArt/Tour/selftest`.
