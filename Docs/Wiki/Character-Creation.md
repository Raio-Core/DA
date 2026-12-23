# Character Creation

Character creation gives each player one saved character: a unique name, a homeland that gives a small head start in two skills, and a look (body, face, height and starting clothes). DarkAge is classless and humans only, so nothing chosen here locks a skill, an area or a role, and looks never change stats. A player who has not created a character plays exactly as before, which is why the rest of the game keeps working while the creation screen does not exist yet.

This is the first of three planned pieces (looks, homelands and saving). Worn gear on the body, the creation and select screens, and more than one character per account come later.

Code lives in `DAGameplay` under [Source/DAGameplay/Public/Character](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character), with the body component attached to the player pawn in `DACharacters`. Design notes: [Docs/TDD/14-Character-Creation.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Character-Creation.md). The TDD status line says it was built and unit-tested on UE 5.9 but not yet tried in play.

---

## How it plays

There is **no creation screen yet**. Until there is, a character is created with the development console command `da.Character.Create` (see [Console and admin commands](#console-and-admin-commands)), which sends exactly the request the screen will send.

1. The player picks a **name**, a **homeland**, a **body** (female or male), a **face**, a **height** (94 to 106 percent) and **clothes** (top, hands, cloak).
2. The client sends the request. The server checks every part of it and either creates the character or answers with the reason it refused.
3. On success:
   - the character's name becomes the player's name everywhere (`APlayerState::SetPlayerName`);
   - the homeland's two skills each rise by 5 levels;
   - everyone nearby sees the body, height and clothes;
   - the character is saved with the player and the name is reserved in the world, so nobody else can take it while the player is offline.
4. After that the player can no longer rename themselves, and nobody else can take or borrow the character's name.

| Homeland (ID) | +5 levels in | Own cloak option |
| --- | --- | --- |
| Heartvale (`Homeland_Heartvale`) | `Skill_Swords`, `Skill_Cooking` | `Cloak_Heartvale`, "Heartvale red cloak" |
| Saltmarch (`Homeland_Saltmarch`) | `Skill_Axes`, `Skill_Woodworking` | `Cloak_Saltmarch`, "Saltmarch striped cloak" |
| Thornwold (`Homeland_Thornwold`) | `Skill_Herbalism`, `Skill_Woodcutting` | `Cloak_Thornwold`, "Thornwold forest cloak" |
| Ashen Steppe (`Homeland_AshenSteppe`) | `Skill_Archery`, `Skill_Leatherworking` | `Cloak_Steppe`, "Steppe wolf cloak" |
| Hollow Crowns (`Homeland_HollowCrowns`) | `Skill_Mining`, `Skill_Smithing` | `Cloak_Crowns`, "Hollow Crowns fur cloak" |

Homeland descriptions from the data file:

- **Heartvale**: farmland and old market roads at the middle of the Reach. Its children learn to hold a sword in the village levy and a ladle at home.
- **Saltmarch**: tidal flats, stilt houses and boatyards. People there grow up with an axe in hand and salt in their hair.
- **Thornwold**: deep forest where the paths move. Its folk know which plants heal, which kill and which trees to leave standing.
- **Ashen Steppe**: grey grass to the horizon and herds that never stop moving. A steppe child can shoot before they can sew, and can sew soon after.
- **Hollow Crowns**: bare peaks over older halls. Every family there has someone at the rock face and someone at the forge.

The GDD asks for five homelands but does not name them; the TDD calls these proposals, using the five living regions. A homeland never locks a skill or an area.

---

## Rules and numbers

### Names (`FDACharacterCreation::IsNameAllowed`, `MakeNameKey`)

| Rule | Value |
| --- | --- |
| Length | 3 to 20 characters (`MinNameLength`, `MaxNameLength`), and at least 3 letters once separators are left out |
| Letters | A-Z, a-z and the accented letters of Latin-1 (code points 0xC0 to 0xFF, except the multiply and divide signs) |
| Separators | space, hyphen or apostrophe, each only between two letters, at most 2 in a name |
| Other alphabets | Refused for now, because look-alike letters make impersonation easy |
| Sameness | Two names are the same if they match in lower case with spaces, hyphens and apostrophes removed. Lower-casing is done by hand, not by the machine's locale. |
| Reserved names | `ReservedNames` in the data file, compared the same way. On master: Admin, Administrator, Moderator, Game Master, System, Server, Support, DarkAge, Raioix, Raiocore. |

So "Ash-Wood" and "ash wood" are the same name, and "Game-Master" is reserved.

### Looks (`FDACharacterCreation::IsLookAllowed`)

| Rule | Value |
| --- | --- |
| Sex | `Female` or `Male` (`EDACharacterSex`). Picks which bodies are used and nothing else. |
| Height | `MinHeightPercent` 94 to `MaxHeightPercent` 106. Visual only: only the visible mesh is scaled; capsule, reach and speed are the same for everyone. |
| Choices | At most 32 (`MaxChoices`). Each must name a known slot and one of its options, no slot twice, and the option must be open to the chosen homeland. |
| Missing slots | Allowed in the request; the server fills them with defaults. |

An option is open to a homeland if its `Homelands` list is empty (everyone) or contains that homeland. The default for a slot is its first option open to the homeland.

### Homeland skills (`FDACharacterCreation::ApplyHomelandSkills`)

For each skill the homeland lists, the level rises by `HomelandSkillLevels` (5), but never past the skill's `MaxLevel` (100 by default) and never past the total skill-point cap (`FDASkillRules::TotalPointCap`, 600 by default). The skill's XP is raised to at least what that level needs. Unknown skill IDs are skipped. This happens once, at creation. See [Skills](Skills-and-Progression).

### Request results (`EDACharacterCreateResult`)

The server checks in this order and changes nothing unless the answer is `Success`:

| Result | When |
| --- | --- |
| `NotReady` | The player has no character or skill component, or the skill catalog is missing; the saved name list could not be read; or the player's save is still loading or failed to load (`UDAPersistenceSubsystem::IsPlayerReadyToTrade` is false), because they may already have a character the server cannot see yet. |
| `AlreadyCreated` | This player already has a character. |
| `BadName` | The name breaks the name rules. |
| `BadHomeland` | Unknown homeland ID. |
| `BadLook` | Unknown slot or option, a repeated slot, an option closed to the homeland, height out of range, too many choices, or an unknown sex value. |
| `NameTaken` | The name is reserved, or another player holds it. |
| `TooManyRequests` | More than 20 requests in a minute (sent once when the limit is crossed, then silence). |
| `Success` | Created. |

### Rate limit

20 creation requests per player per minute (`MaxRequestsPerMinute` in [DACharacterComponent.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Character/DACharacterComponent.cpp)): enough for someone hunting for a free name, far too few to probe the name list or flood the server. The 21st request in the window gets one `TooManyRequests` answer; later ones in the same window get no answer.

---

## How it works

### Pieces

| Piece | Where | Role |
| --- | --- | --- |
| Choices | [Content/DarkAge/Data/CharacterCreation.json](https://github.com/Raio-Core/DA/blob/master/Content/DarkAge/Data/CharacterCreation.json) | Homelands, bodies, look slots and options, starting clothes, reserved names, height range, homeland skill levels. New art is a data change. |
| Types | [DACharacterTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character/DACharacterTypes.h) | `FDACharacterLook`, `FDALookChoice`, `FDACharacterRequest`, `FDACharacterProfile`, `EDACharacterCreateResult`, and the data file structs (`FDACharacterCreationData`, `FDAHomelandDef`, `FDACharacterBodyDef`, `FDALookSlotDef`, `FDALookOptionDef`). |
| Rules | [DACharacterCreation.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character/DACharacterCreation.h) | `FDACharacterCreation`: pure functions for names, looks, clothing paths, the skill bonus and data checks. `FDACharacterNames`: who holds which name. Shared by the server (which decides), a future creation screen (which can warn early) and the tests. |
| Player | [DACharacterComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character/DACharacterComponent.h) | `UDACharacterComponent` on `ADAPlayerState` (default subobject `CharacterComponent`). Creation request; name, homeland and look replicated to everyone. Lives on the player state, so it outlasts death and respawn. |
| Server | [DACharacterSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character/DACharacterSubsystem.h) | `UDACharacterSubsystem` (world, server only). Checks requests, keeps names unique, grants skills, saves. |
| Body | [DACharacterBodyComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character/DACharacterBodyComponent.h) | `UDACharacterBodyComponent` on `ADAPlayerCharacter` (default subobject `BodyComponent`). Loads and shows the body, height and clothes. Does nothing on a dedicated server. |
| Saving | [DACharacterPersistence.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Character/DACharacterPersistence.h) | Player section `DACharacter`, world section `DACharacterNames`. |
| Names | [DA/DAGameMode.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DA/DAGameMode.cpp) | `ADAGameMode::ChangeName` asks `UDACharacterSubsystem::FilterPlayerName` before any rename. |

### Data held

- `FDACharacterLook` holds **IDs, never asset paths**: sex, height percent and a list of slot/option choices. So a client cannot make other players load anything the data file does not offer, and art can be swapped without touching saves.
- `FDACharacterProfile`: `CharacterId` (a `FGuid` made by the server once and never reused, not replicated, so an online database can key characters by it later), `CreatedAt` (Unix seconds, not replicated), `CharacterName`, `Homeland`, `Look`. An empty name means no character.

### Creating (`UDACharacterSubsystem::CreateCharacter`)

1. Run every check above.
2. Claim the name in `FDACharacterNames` under the player's stable trader key (`UDAMarketComponent::MakeTraderId`). A player whose ID lasts only this session gets an unsaved claim.
3. Build the profile: new `CharacterId`, `CreatedAt` now, the requested name, the homeland's ID, and the look completed with defaults (`CompleteLook`).
4. Raise the homeland's skills on a copy of the player's skill set and commit it with `UDASkillComponent::ServerSetSkillSet`.
5. Set the profile on the component (`ServerSetProfile`) and the player's name.
6. Log "Characters: {name} of {homeland} created ({id})."

### Names in the game mode (`FilterPlayerName`)

- A player with a character can never be renamed (the rename is dropped).
- A rename to a name another player's character holds is dropped.
- At login, a borrowed name gets `#` and the player's ID appended (for example "Ash#3").
- `HandlePlayerLeft`: when a player whose ID was only good for this session leaves, their name is freed.

### Bodies and faces (`UDACharacterBodyComponent`)

The player's animation class is **never replaced**, because swings and jumps play through it. So:

1. `FindBodies` lists the bodies of the chosen sex, those of the family the chosen face option names (`BodyFamily`) first, then the rest in file order.
2. The component loads every installed candidate asynchronously.
3. It uses the first whose skeleton is the animation's own or is marked compatible with it (`FDASmoothBodies::AreSkeletonsCompatible`). Skipped bodies are logged with the skeleton to add.
4. It loads every installed piece from `FindPieces`: the body's own `Parts`, then `BaseClothes`, then each chosen option's `Meshes`, with `{Set}` replaced by the body's `ClothesSet` and any `Rename` swaps applied.
5. Body and clothes change together, so nobody is seen half dressed. The mesh is scaled by `HeightPercent / 100` from the Blueprint's own scale. Each piece is a transient `USkeletalMeshComponent` that follows the body's pose (`SetLeaderPoseComponent`), with no collision and the body's owner-no-see setting.
6. A ragdolling body keeps what it fell in; the respawned pawn gets the look afresh.

The pawn calls `WatchPlayer(GetPlayerState())` on every machine as soon as it knows its player state, and the component listens to `OnCharacterChanged` so a created or loaded character shows at once.

Bodies in the data file on master (tried in this order per sex):

| Family | Female mesh | Male mesh | Clothes set |
| --- | --- | --- | --- |
| `CC` | `SK_CC_Female` | `SK_CC_Male` | `Characters_CC/CC_Female`, `CC_Male` |
| `ROG` | `SK_ROG_Female` | `SK_ROG_Male` (renames one boot mesh) | `Characters_ROG_CodeSpartan/ROG_Female`, `ROG_Male` |
| `CCMH` | `SK_CCMH_Body_Female` (+1 part) | `SK_CCMH_Body_Male` (+1 part) | `Characters_CCMH/CCMH_Female`, `CCMH_Male` |
| `Mannequin` | `SKM_Quinn_Simple` | `SKM_Manny_Simple` | `Characters_UE5_Mannequins/Quinn`, `Manny` |

The first three come from the ROG Modular Assets pack under `/Game/ROG_Modular_Assets/Common/Characters` (not in the repo). The project's own Manny and Quinn are last and always work, dressed in the pack's mannequin clothes.

### Look slots on master

| Slot (ID) | Options (ID, name) | Notes |
| --- | --- | --- |
| Face (`Face`) | `Face_1` First face, `Face_2` Second face, `Face_3` Third face | Pick body family `CC`, `ROG`, `CCMH`. |
| Clothes (`Top`) | `Top_Shirt` Plain shirt, `Top_Robe1` to `Top_Robe4` First to Fourth robe | One mesh each. |
| Hands (`Hands`) | `Hands_Bare` Bare hands, `Hands_Wraps` Cloth wraps | |
| Cloak (`Cloak`) | `Cloak_None`, `Cloak_DarkGrey`, `Cloak_Black`, `Cloak_Yellow`, plus one per homeland (see table above) | Homeland cloaks are open only to their homeland. |

Starting clothes everyone wears (`BaseClothes`): `SK_Pants_04_Light_T2` and `SK_Boots_08_Type5_Light_T6_m1` from the chosen body's clothes set.

### Data checks (`FindDataProblems`)

At first use, `FDACharacterCreation::GetData()` reads the file once and logs an error for each problem: no homelands; a height range that does not contain 100 or leaves 50..150; a homeland with no ID or name, or listed twice; no female or no male body with a mesh; more than 32 slots; a slot or option with no ID or listed twice; an option naming an unknown body family or homeland; a slot with no option open to some homeland. If the file is missing or broken, the lists are empty and nobody can create a character.

---

## Server authority and replication

- `UDACharacterSubsystem` is created only for game worlds that are not clients. `GetServer` returns null on clients.
- The client sends a name and IDs only, never asset paths or skill numbers.

| Call | RPC | Answer |
| --- | --- | --- |
| `UDACharacterComponent::RequestCreateCharacter(const FDACharacterRequest&)` | `ServerCreateCharacter` (Server, Reliable); called directly on the authority | `ClientCreateResult(EDACharacterCreateResult)` (Client, Reliable), then `OnCreateResult` on the machine that asked |

- `Profile` (`FDACharacterProfile`) replicates to **everyone** (`DOREPLIFETIME`), because everyone sees the body. `CharacterId` and `CreatedAt` are marked `NotReplicated`. `OnRep_Profile` broadcasts `OnCharacterChanged` on every machine.
- `ServerSetProfile` only works on the authority.

---

## Data assets, settings and content

All choices are in **`Content/DarkAge/Data/CharacterCreation.json`**, read with `FJsonObjectConverter` into `FDACharacterCreationData`. IDs are saved with characters, so rename `Name` fields freely but keep `Id`s.

| Field | Master value | Meaning |
| --- | --- | --- |
| `HomelandSkillLevels` | 5 | Levels added to each homeland skill. |
| `MinHeightPercent` / `MaxHeightPercent` | 94 / 106 | Height range. |
| `ReservedNames` | 10 names | Names nobody may take. |
| `Homelands` | 5 | `Id`, `Name`, `Description`, `Skills`. |
| `Bodies` | 8 | `Family`, `Sex`, `Mesh`, `ClothesSet`, `Parts`, `Rename`. |
| `BaseClothes` | 2 paths | Clothes every new character wears. |
| `Slots` | 4 | `Id`, `Name`, `Options` (`Id`, `Name`, `Homelands`, `Meshes`, `BodyFamily`). The first open option is the default. |

There are no Project Settings for character creation.

**Needed once in the editor to see faces** (from the TDD): add `/Game/Characters/Mannequins/Meshes/SK_Mannequin` to the Compatible Skeletons of each skeleton below, the same way the work-animation skeletons were added for NPCs. The pack is not in the repo, so the change stays on the local machine.

| Face | Skeletons under `/Game/ROG_Modular_Assets/Common/Characters` |
| --- | --- |
| First | `CC_mlindborg/CC_Female/SKEL_CC_Female`, `CC_mlindborg/CC_Male/SKEL_CC_Male` |
| Second | `ROG_CC_CodeSpartan/ROG_Female/SKEL_ROG_Female`, `ROG_CC_CodeSpartan/ROG_Male/SKEL_ROG_Male` |
| Third | `CCMH/Common/Skeletons/CCMH_Skeleton` |

Until then the log says which skeleton was skipped, and everyone is a clothed mannequin.

---

## Saving

Two sections in the existing server checkpoint (see [Server Persistence](Server-Persistence)), registered in `UDACharacterSubsystem::Initialize` (not at begin play), because a listen-server host logs in before the world begins play and a character not read then would look like a player who may create a new one.

| Section | Kind | Version | Layout |
| --- | --- | --- | --- |
| `DACharacter` | Player | 1 | Character ID (4 x u32), created at (i64), name (string), homeland (name), sex (u8), height percent (u8), choice count (u32), then per choice slot (name) and option (name). Written only for a player with a character. |
| `DACharacterNames` | World | 1 | Claim count (u32), then per claim the name key (string) and player key (string). Written only if the list is readable and not empty. Only saved claims are written (claims of players whose ID lasts one session are left out), sorted by key so the same names always give the same bytes. |

- The player file and the name list are written in the same checkpoint, so they agree. On load, a character's name is claimed again; a clash (only possible with hand-edited saves) is logged and both players keep the name until an admin renames one.
- A character's look is completed again on load, so an option removed from the data file is replaced by the slot's default, and a homeland the file no longer has is not an error.
- A player section that fails to read (newer version or damaged bytes) keeps the player from trading, as with other player sections.
- **If the name list cannot be read, creation is closed** (`bNamesUnreadable`, every request gets `NotReady`) until it is fixed, rather than giving a name out twice.
- PIE and offline sessions are never saved (their IDs are not persistable), per the TDD.

**One character per player for now.** Inventory, coin, bank, guild, infamy and market records are all keyed by the player's online ID, so several characters per account need those keyed by character first.

---

## Console and admin commands

Development builds only (not in Shipping).

| Command | Where | What it does |
| --- | --- | --- |
| `da.Character.Options` | Any | Lists homelands (ID and description) and every `Slot=Option` with its name and which homelands it is limited to. |
| `da.Character.Preview <Female\|Male> [Height=100] [Slot=Option ...]` | Client | Shows a look on your own body only, using the first homeland that allows it. Nothing is created or saved. Defined in `DACharacterBodyComponent.cpp`. |
| `da.Character.Create <Name> <Homeland> <Female\|Male> [Height=100] [Slot=Option ...]` | Your own player | Creates your character for real through the normal request. `_` in the name is a space. |

Example: `da.Character.Create Ash_Reed Homeland_Saltmarch Male Height=103 Face=Face_2 Cloak=Cloak_Saltmarch`.

In-play checks listed in the TDD: feet on the ground, swings and jumps still play, the first-person camera (attached to the `head` bone) sees no hood or face, clothes do not poke through, other players see the look, and it is back after a relog (needs an online ID).

---

## Tests

Run `Automation RunTests DA.Gameplay.Character` (or `DA.`). File: [DACharacterCreationTests.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DACharacterCreationTests.cpp).

| Test | Covers |
| --- | --- |
| `DA.Gameplay.Character.Names.Allowed` | Name letters, separators and lengths. |
| `DA.Gameplay.Character.Names.Unique` | Name keys, reserved names, claims. |
| `DA.Gameplay.Character.Look.Checked` | Look validation and completion. |
| `DA.Gameplay.Character.Look.BodiesAndClothes` | Body order and clothing paths. |
| `DA.Gameplay.Character.HomelandSkills` | The skill bonus and its caps. |
| `DA.Gameplay.Character.Saving` | Both sections round trip and refuse damage. |
| `DA.Gameplay.Character.ShippedData` | The shipped `CharacterCreation.json` has no data problems. |
| `DA.Gameplay.Character.PlayerStateHasCharacter` | `ADAPlayerState` carries the component; a new player has no character. |

---

## Known gaps and open work

- **No creation or character select screen.** Use `da.Character.Create`. The first-hour guide's "Choose your homeland" step stays off (`bAskForHomeland`) until the screen exists (see [First-Hour Guide](First-Hour-Guide)).
- **Hair, beards, scars, tattoos, skin tone and face or body sliders**: no meshes or materials for them were found in the ROG pack. A slot and its options in the data file cover meshes; sliders and skin tone need code and art.
- The origin quest line of each homeland.
- Worn gear on the body.
- More than one character per account.
- Packaged builds: meshes named only in JSON are not cooked by themselves (the same is true of NPC looks).
- Faces need the one-time Compatible Skeletons edit on each machine.
- Not yet tried in play according to the TDD.

---

## Related pages

- [Skills](Skills-and-Progression): the skill set homelands raise.
- [Server Persistence](Server-Persistence): checkpoints and player sections.
- [First-Hour Guide](First-Hour-Guide): the homeland step.
- [First Playable Loop](First-Playable-Loop): what a new character does next.
- [Architecture and Modules](Architecture-and-Modules)
