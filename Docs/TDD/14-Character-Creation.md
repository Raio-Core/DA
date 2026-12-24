# 14 · Character creation

Status: built and unit-tested on UE 5.9; not yet tried in play. Branch `feature/character-looks`.
This is the first of three pieces: looks, homelands and saving. Worn gear on the body and the creation and select
screens come later.

## What a player gets

One character: a unique name, a homeland, a body (female or male), a face, a height (94 to 106 percent, visual only)
and starting clothes. Humans only, no classes, no stats from looks. A player without a character
plays as before and is shown as a stranger in plain clothes (`MakeStrangerLook`), the same one on every machine, until the screens exist.

The GDD asks for five homelands but doesn't name them. These are proposals, using the five living regions:

| Homeland | +5 levels in | Own cloak |
|---|---|---|
| Heartvale | Swords, Cooking | Red |
| Saltmarch | Axes, Woodworking | Striped |
| Thornwold | Herbalism, Woodcutting | Forest |
| Ashen Steppe | Archery, Leatherworking | Wolf |
| Hollow Crowns | Mining, Smithing | Fur |

A homeland never locks a skill or an area. The bonus stops at a skill's top level and at the total skill cap.

## Pieces

| Piece | Where | In one line |
|---|---|---|
| Choices | `Content/DarkAge/Data/CharacterCreation.json` | Homelands, bodies, look slots and options, reserved names. New art is a data change. |
| Rules | `DAGameplay/Character/DACharacterCreation` | Pure functions: names, looks, clothing paths, skill bonus, name claims. |
| Player | `UDACharacterComponent` on `ADAPlayerState` | Creation request; name, homeland and look replicated to everyone. |
| Server | `UDACharacterSubsystem` (world, server only) | Checks requests, keeps names unique, grants skills, saves. |
| Body | `UDACharacterBodyComponent` on `ADAPlayerCharacter` | Loads and shows the body, height and clothes. Nothing on a dedicated server. |
| Names | `ADAGameMode::ChangeName` | A player with a character can't be renamed; nobody can take a character's name. |

## What the server checks

The client sends a name and IDs, never asset paths or skill numbers. The server refuses:

- a second character, or any request while the player's save is loading or failed to load;
- names that are not 3 to 20 English or Western European letters with single spaces, hyphens or apostrophes between
  them (two at most), are reserved, or match a taken name ignoring case, spaces, hyphens and apostrophes;
- unknown homelands, slots or options, repeated slots, options of another homeland, heights out of range;
- more than 20 requests a minute.

## Saving

Two sections in the existing server checkpoint (`DACharacterPersistence`): `DACharacter` in the player's file, and
`DACharacterNames` in the world file, so a name stays taken while its owner is offline. Every character has its own
ID, so records can move to an online database later. If the name list can't be read, creation is closed until it is
fixed, rather than giving a name out twice. An option removed from the data file is replaced by the slot's default.

**One character per player for now.** Inventory, coin, bank, guild, infamy and market records are all keyed by the
player's online ID. Several characters per account needs those keyed by character first.

## Bodies and faces

The player's animation class is never replaced, because swings and jumps play through it. Each body in the file is
tried in order (the chosen face's first), and the first that is installed and whose skeleton is the animation's own,
or marked compatible with it, is used. The project's own Manny and Quinn are last and always work, dressed in the
pack's mannequin clothes.

**Needed once on each PC** to see faces: `scripts/editor/mark_pack_materials.py` does it. By hand: add `/Game/Characters/Mannequins/Meshes/SK_Mannequin` to the Compatible
Skeletons of each skeleton below, the same way the work-animation skeletons were added for NPCs. All are under
`/Game/ROG_Modular_Assets/Common/Characters` (not in the repo, so the change stays on the PC).

| Face | Skeletons |
|---|---|
| First | `CC_mlindborg/CC_Female/SKEL_CC_Female`, `CC_mlindborg/CC_Male/SKEL_CC_Male` |
| Second | `ROG_CC_CodeSpartan/ROG_Female/SKEL_ROG_Female`, `ROG_CC_CodeSpartan/ROG_Male/SKEL_ROG_Male` |
| Third | `CCMH/Common/Skeletons/CCMH_Skeleton` |

Until then the log says which skeleton was skipped, and everyone is a clothed mannequin.

## Trying it

| Console command (not in Shipping) | What it does |
|---|---|
| `da.Character.Options` | Lists homelands and options. |
| `da.Character.Preview Male Height=103 Face=Face_2 Cloak=Cloak_Steppe` | Shows a look on your own screen only. |
| `da.Character.Create Jory_Reed Homeland_Saltmarch Male Cloak=Cloak_Saltmarch` | Creates your character for real. `_` in the name is a space. |

Check in play: feet on the ground, swings and jumps still play, the first-person camera (attached to the `head` bone)
sees no hood or face, clothes don't poke through, other players see the look, and it is back after a relog
(needs an online ID; PIE and offline sessions are never saved).

Tests: `Automation RunTests DA.Gameplay.Character`.

## Not in this piece

- **Hair, beards, scars, tattoos, skin tone and face or body sliders**: no meshes or materials for them were found in
  the ROG pack. A slot and its options in the data file cover meshes; sliders and skin tone need code and art.
- The origin quest line of each homeland.
- Worn gear on the body, the creation and select screens, and more than one character per account.
- Packaged builds: meshes named only in JSON are not cooked by themselves (the same is true of NPC looks).
