# NPC Bodies and Animation

Simulated NPCs in DarkAge live as data records on the server (see [NPC Simulation](NPC-Simulation)). Near players, the server gives each living NPC a visible body: an `ADASimulationNpc` character that walks to wherever the record says the NPC is (home, work, the market, strolling), wears clothes picked from its faction and trade, plays work loops with a tool in hand at its spot, glances at passing players and greets them with words chosen from its memories and needs. The body is a view: the record stays the truth, the body never changes it, and it reports only two things back (a player wants to talk, the body was killed).

Code: `Source/DASimulation/{Public,Private}/SimulationNpc/`, the animation instance and look-at maths in `Source/DAGameplay/{Public,Private}/Animation/`, and the nameplates and talk window in `DAUI`.

## How it plays

1. **Bodies appear near you.** Within 50 m of a player, NPCs' bodies spawn at their homes, on the ground. They go away once every player is more than 60 m off. Up to 50 bodies exist at once.
2. **They follow the record.** A resting NPC walks home and stays. A working NPC walks to its own fixed spot in the settlement's work area. An NPC that just traded on the market spends a minute and a half in the market square. An idle NPC strolls between random points around the settlement, pausing 5 to 20 seconds at each.
3. **They look like their people.** Bodies are the ROG pack's Character Creator (CC) bodies with faces, dressed by faction and trade: plain townsfolk clothes for most, distinct outfits for the six crafts and for Saltgrass and Barrow soldiers. Each NPC always looks the same, on every machine and every visit.
4. **No two walk alike.** Each NPC has a gait (steady, unhurried, brisk, weary, proud and four more with their own clips) and a small random change of pace.
5. **They work at their spot.** Labourers dig or chop, carpenters chop or hammer, smiths strike, tanners and cooks crouch at their work, soldiers stand guard, and at the market people chat, some with a cup in hand.
6. **They notice you.** A body turns its head and eyes to look at a player passing in front of it for a couple of seconds, then looks away.
7. **They greet you.** Sometimes a body greets a passing player. The words depend on what the NPC thinks of them: hostile to someone it believes hurt it or its family, fearful of the notorious, wary of the wanted or of someone it has heard bad things about, grieving if it lost kin, grateful, hungry, tired, warm, or just a nod or a hello. The words show under its nameplate for four seconds.
8. **Names and talk.** Each nearby body has a floating nameplate ("Edda Wainwright, Barrow tanner"). Press E to talk: the talk window shows dialogue built from the NPC's needs and memories, with offered work, hire quotes and, for shopkeepers, a Trade section.
9. **They die for good.** Bring a body's health to zero and the NPC dies in the simulation, the neighbours remember who did it, and the body lingers 10 seconds before going away.

## Rules and numbers

### Spawning (`UDASimulationNpcProxySubsystem`)

Config properties (set in `DefaultGame.ini` under `[/Script/DASimulation.DASimulationNpcProxySubsystem]`):

| Property | Default | Meaning |
|---|---|---|
| `RelevanceRadius` | 5000 cm | An NPC whose home is this close to a player gets a body |
| `DespawnRadius` | 6000 cm | A body this far from every player is removed (kept above `RelevanceRadius` so bodies don't flicker at the edge) |
| `MaxProxies` | 50 | Most bodies at once |
| `RelevanceCheckInterval` | 2 s | Seconds between checks |
| `SimulationNpcClass` | empty | The body class; empty = `ADASimulationNpc` itself. Set a Blueprint body here, for example `SimulationNpcClass=/Game/DarkAge/Characters/NPC/BP_SimulationNpc.BP_SimulationNpc_C` |

Bodies spawn on the ground found by a trace from `GroundTraceUp` (300 cm) above the home point down to `GroundTraceDown` (5000 cm) below; if nothing is found, a second trace looks down from 5000 cm above (steep hillsides). Keep `GroundTraceUp` below a house's height, so a trace starting inside a building lands on the floor, not the roof.

### Body settings (on `ADASimulationNpc` class defaults)

Make a Blueprint child to change these per body.

| Property | Default | Meaning |
|---|---|---|
| `WalkSpeed` | 160 cm/s | Walking pace (multiplied by the gait's speed scale) |
| `ErrandCheckInterval` | 1 s | Seconds between reads of the record |
| `ArriveRadius` | 100 cm | Close enough to count as at the spot |
| `WanderPauseMin` / `WanderPauseMax` | 5 / 20 s | Pause at each stroll point |
| `MarketVisitSeconds` | 90 s | Time spent in the market square after a market visit (real seconds) |
| `bUseNavMesh` | true | Path through the nav mesh when there is one; otherwise walk straight |
| `MaxMoveRetries` | 3 | Stalled walks retried before the body waits where it is until the next errand |
| `IdleSpeedThreshold` | 10 cm/s | Below this, a code-animated body stands |
| `MinAnimPlayRate` / `MaxAnimPlayRate` | 0.6 / 1.6 | Walk and run clips are sped up or slowed within these to match the real speed |
| `AnimBlendTime` | 0.3 s | Fade between standing and walking |
| `AnimSpeedSmoothing` | 6 | How quickly the legs follow the real speed (lower = smoother over choppy updates) |
| `DistanceCheckInterval` | 1 s | How often the nearest-player distance is checked for tick throttling |
| `bPlayActivities` | true | Play work loops and props at the errand spot |
| `DeathLingerSeconds` | 10 s | The body goes away this long after death |

### Errands

`FDANpcBodyErrands::Choose(Action, bVisitingMarket)`:

| Record | Errand (`EDANpcBodyErrand`) | Where |
|---|---|---|
| `Resting` | Home | Its home point |
| `Working` | Work | Its own fixed spot in the work area (a point in the disc, the same for the same NPC) |
| `Idle`, just traded | Market | A spot in the market square, for `MarketVisitSeconds` |
| `Idle` | Wander | Random points in the wander area, pausing at each |
| (spawned or dead) | None | |

A market visit wins over idling but not over resting or working, which the simulation is actually spending time on. A visit is noticed when the record's `NextTradeSimTime` moves on, so it needs `bNpcTradingEnabled`. Places come from the region's `ADASettlement` (`WorkArea` and `WorkAreaRadius` 1200, `MarketArea` and `MarketAreaRadius` 700, wander = settlement centre and `Radius` x `WanderRadiusFraction` 0.7). A region with no settlement does everything within `HomelessWanderRadius` (1000 cm) of home. `FDANpcRegionPlaces` struct defaults when a region registers places without values: work radius 1500, market radius 800, wander radius 2500.

### Looks

A body's look comes from, in order:

1. Its archetype asset's `Mesh` and `AnimClass`, if set.
2. Otherwise the looks data, by faction, trade and sex: `LookRules` in Project Settings plus `Content/DarkAge/Data/NpcLooks.json`. The most specific rule wins: faction and trade, then trade, then faction, then the catch-all rule (no faction, no role). At the same specificity, Project Settings win over the file.
3. Otherwise a default body from `DefaultBodyLooks` (the template mannequins `SKM_Manny_Simple` and `SKM_Quinn_Simple` with `ABP_Unarmed`, by sex).

Picks among several looks use the look's `Weight` and a scrambled NPC ID, so every machine shows the same clothes. Only faction, trade and sex replicate (`LookFaction`, `LookRole`, `LookSex`); every machine works out the rest. A look whose sex filter matches no look in a rule falls back to any of that rule's looks.

A look (`FDANpcBodyLook`) is:

| Field | Default | Meaning |
|---|---|---|
| `Mesh` | | The body; empty in a rule = the default body for the NPC's sex |
| `AnimClass` | | An Animation Blueprint; empty = play `IdleAnim`, `WalkAnim`, `RunAnim` from C++ (cheaper for crowds) |
| `IdleAnim`, `WalkAnim`, `RunAnim` | | Clips for code-driven animation |
| `WalkAnimSpeed` / `RunAnimSpeed` | 150 / 350 cm/s | Foot speed in the clips at normal rate |
| `bSetMeshPlacement`, `MeshHeight`, `MeshYaw` | false, -96, -90 | Place the mesh in the capsule for packs built facing another way |
| `Weight` | 1 | Pick weight (0 = never) |
| `Sex` | Any | Any, Female or Male |
| `Outfit` | | Skeletal meshes worn over the body, following its animation by bone name (leader pose) |

What `NpcLooks.json` ships on master:

- `FemaleBody` "CC_Female", `MaleBody` "CC_Male": `{Body}` in a path becomes one of these, so a look with sex Any whose paths contain `{Body}` becomes two looks, one per sex.
- `Body`: the CC body mesh and its idle, walk and run clips from the ROG Modular Medieval Accessories and Robes pack at `/Game/ROG_Modular_Assets` (`.../CC_mlindborg/{Body}/SK_{Body}`), walk 150 and run 350 cm/s, placement -96 cm and -90 degrees.
- 9 rules:

| Faction | Role | Looks (weights) |
|---|---|---|
| any | any | 3 (3, 1, 1): plain townsfolk clothes |
| any | Labourer | 3 (2, 1, 1) |
| any | Cook | 2 (2, 1) |
| any | Carpenter | 2 (1, 1) |
| any | Tanner | 2 (1, 1) |
| any | Smith | 1 |
| any | Soldier | 1 |
| `Faction_SteppeHosts` | Soldier | 2 (2, 1) |
| `Faction_Wyrdkin` | Soldier | 2 (2, 1) |

The pack is git-ignored (the repo is public) and copied into `Content` on each machine. If a body does not load (no pack), the NPC gets a default body from Project Settings, unclothed. Clothing pieces that fail to load are skipped with a warning. No material instances are created, so every body shares the pack's materials. Farmers have no rule of their own and wear the catch-all clothes.

### Gaits

Each NPC gets one gait by weight (its own roll, separate from clothes), plus a pace jitter of plus or minus `GaitSpeedJitter` (0.08). A gait sets `SpeedScale` (real walking speed, applied on the server), `CadenceScale` (step rate at that speed), `Posture` (bone rotations in degrees, bone space) and optionally its own `WalkAnim`, `RunAnim`, `IdleAnims` and clip speeds.

| Gait | Weight | Speed | Cadence | Posture or clips |
|---|---|---|---|---|
| Steady | 4 | 1.0 | 1.0 | |
| Unhurried | 3 | 0.85 | 0.95 | |
| Brisk | 2 | 1.15 | 1.08 | |
| Weary | 2 | 0.8 | 0.92 | `spine_02` 5, `spine_03` 4, `neck_01` 6 (yaw) |
| Proud | 1 | 1.05 | 1.0 | `spine_03` -4, `head` -3 (yaw) |
| Relaxed | 2 | 1.0 | 1.0 | own clips, walk 160, run 320 |
| Cheerful | 1 | 1.05 | 1.0 | own clips, walk 160 |
| Watchful | 1 | 0.9 | 1.0 | own clips, walk 140 |
| Purposeful | 1 | 1.2 | 1.0 | own clips, walk 185, run 420 |

The gaits with their own clips use the MoCap Online pack at `/Game/MCO_Mocap_Basics` (UE4 mannequin skeleton). Clips from another skeleton play only if `FDASmoothBodies::CanPlayOn` says so (same skeleton, or one lists the other as a Compatible Skeleton); otherwise the body's own clips are used.

### Activities (work loops at the spot)

Once a body reaches its errand's spot, the server sets the replicated `bAtSpot` (`IsAtErrandSpot()`), and every machine that draws looks up an activity with `FDANpcActivities::Resolve(Activities, NpcId, Errand, Role)`: entries for the errand and the NPC's trade win, else the errand's entries with no `Role`; among those, a weighted pick from the NPC's ID, so it is the same job every shift on every machine. The activity's clips replace the idles while standing (`UDALocomotionAnimInstance::SetStandingClips`, random order, cross-faded), and its prop (a static mesh) is attached to `Socket` (default `hand_r`) at `PropLocation`, `PropRotation`, `PropScale`, only while the loop really plays. Leaving the spot or a new errand fades back to idles and hides the prop. `OnActivityChanged` lets a Blueprint add sounds or effects.

The 12 entries shipped in the `Activities` section of `NpcLooks.json`:

| Errand | Role | Weight | Clips | Prop |
|---|---|---|---|---|
| Work | Labourer | 2 | 4 | pickaxe |
| Work | Labourer | 2 | 4 | hatchet |
| Work | Labourer | 1 | 3 | none (crouching at a task) |
| Work | Carpenter | 2 | 4 | mallet |
| Work | Carpenter | 1 | 4 | hatchet |
| Work | Smith | 1 | 4 | mallet |
| Work | Tanner | 1 | 3 | none |
| Work | Cook | 1 | 3 | wooden spoon |
| Work | Soldier | 1 | 3 | none (guard stances) |
| Work | any | 1 | 2 | none (standing and listening) |
| Market | any | 3 | 3 | none (chatting and listening) |
| Market | any | 1 | 2 | clay cup |

Clips come from Easy Building System (`/Game/EasyBuildingSystem`) and MoCap Online; props from Easy Building System's tools and the Medieval Fantasy Kitchen Accessories pack (`/Game/Medieval_Kitchen_Accesories_01`). All three packs are git-ignored and copied into `Content` per machine. The clips are on UE4 mannequin skeletons, so they play on CC bodies only once both packs' `UE4_Mannequin_Skeleton` assets are listed as Compatible Skeletons on `SKEL_CC_Male` and `SKEL_CC_Female`; until then the NPC stands with its idles and holds nothing. Prop offsets ship at zero and need tuning in the editor.

### Code-driven animation (`UDALocomotionAnimInstance`)

A look with no Animation Blueprint is animated by `UDALocomotionAnimInstance` (DAGameplay, `Animation/`): a native anim instance with no graph.

| Property | Default | Meaning |
|---|---|---|
| `BlendTime` | 0.25 s | Fade between standing and moving |
| `IdleBlendTime` | 0.5 s | Cross-fade between idles |
| `ActionBlendTime` | 0.12 s | Fade for one-shot actions |
| `IdleSpeedThreshold` | 12 cm/s | Stands below this smoothed speed; walks again only above 1.5x this |
| `SpeedSmoothing` | 6 | How quickly the smoothed speed follows the real one |
| `MinPlayRate` / `MaxPlayRate` | 0.6 / 1.7 | Walk and run play rates are kept within these |

It blends idles, walk and run by a smoothed speed (walk and run share one phase so the feet stay in step), cross-fades between idles in a random order, plays one-shot actions on top (`PlayAction`, with `bHold` for a death pose), adds the gait's posture after the clips, starts each body at a random point (seeded) so crowds do not move in step, and turns the head and eyes for look-at (below). A look that sets `AnimClass` uses its Blueprint instead.

### Glancing (client side)

`FDANpcGlanceSettings` (Project Settings > DarkAge Simulation > NPC Bodies > Glance):

| Setting | Default | Meaning |
|---|---|---|
| `bEnabled` | true | |
| `NoticeRange` | 700 cm | Players this close can catch an NPC's eye |
| `NoticeHalfAngle` | 100 degrees | ...within this angle either side of where it faces (90 = anywhere in front) |
| `MinGlanceSeconds` / `MaxGlanceSeconds` | 1.5 / 3.5 s | A glance lasts a random time in this range |
| `MinCooldownSeconds` / `MaxCooldownSeconds` | 3 / 8 s | Then it looks at nobody for a random time in this range |
| `GreetLookSeconds` | 2.5 s | Holds a greeted player's gaze this long |
| `ThinkInterval` | 0.25 s | Seconds between checks; checks are spread across bodies |
| `SlowThinkDistance` | 2000 cm | Bodies further than this from the local player check once a second |
| `Look` | `FDALookAtLimits` | Head and eye limits, speed and bones |

`FDANpcGlance::Update` picks who to look at: a forced look (after a greeting) wins while it lasts and the person stays reachable; otherwise a glance lasts its time unless the person walks out of range or out of reach, then a cooldown; after it, the nearest person in range and in view (lowest key on a tie) catches the eye. Each body starts with its own roll so neighbours do not glance in step. Nothing is sent over the network: each machine picks who its bodies look at.

Head and eye limits (`FDALookAtLimits`, DAGameplay `DALookAt.h`):

| Setting | Default | Meaning |
|---|---|---|
| `MaxHeadYaw` | 65 degrees | Head (neck and head bones together) turns at most this far left or right |
| `MaxHeadPitch` | 25 degrees | Up or down |
| `MaxEyeYaw` / `MaxEyePitch` | 20 / 12 degrees | Eyes turn this much further (skeletons with eye bones only) |
| `ReleaseMargin` | 15 degrees | A target further round than head plus eyes can reach (plus this) is let go |
| `WalkingYawScale` | 0.7 | While walking, the head turns at most this share of `MaxHeadYaw` |
| `TurnSmoothing` | 5 | How quickly the head follows (per second) |
| `MaxTurnSpeed` | 180 degrees/s | And never faster |
| `HeadBones` | `neck_01` 0.25, `neck_02` 0.25, `head` 0.5 (UE5 mannequin); `CC_Base_NeckTwist01` 0.4, `CC_Base_Head` 0.6 (Character Creator) | Bones that turn the head, with their share |
| `EyeBones` | `CC_Base_L_Eye`, `CC_Base_R_Eye`, `FACIAL_L_Eye`, `FACIAL_R_Eye` | Character Creator and MetaHuman eye bones |

Shares are added up over the bones the skeleton actually has and scaled to a whole turn, so one list covers several skeletons and missing bones are skipped. `FDALookAtMath` does the maths: `AnglesTo` (direction relative to facing), `CanReach`, `Split` (what the head takes, the rest for the eyes) and `StepToward` (eased, speed-capped). A body nobody looks at costs nothing in the animation. An Animation Blueprint body reads `UDANpcAttentionComponent::GetLookTarget` and `GetLookAngles` for a Look At node.

### Greetings (chosen on the server)

`FDANpcGreetingTuning` (Project Settings > DarkAge Simulation > NPC Bodies > Greetings):

| Setting | Default | Meaning |
|---|---|---|
| `bEnabled` | true | |
| `GreetRadius` | 400 cm | A player this close, in front, can be greeted |
| `GreetHalfAngle` | 75 degrees | |
| `bNeedLineOfSight` | true | One line trace per greeting, not per check |
| `CheckInterval` | 1 s | Seconds between each body's checks (server, spread across bodies) |
| `NpcCooldownSeconds` | 15 s | After greeting anyone, waits this long |
| `PerPlayerCooldownSeconds` | 120 s | Greets (or decides not to greet) the same player at most this often |
| `RememberedPlayers` | 8 | Players each body remembers for the per-player cooldown |
| `GreetChance` | 0.6 | Chance a passing player is greeted at all; a miss still counts for the cooldown |
| `NodOnlyChance` | 0.35 | Chance a neutral stranger only gets a nod |
| `BarkSeconds` | 4 s | How long spoken words stay over the NPC |
| `HungryBelow` | 0.25 | Hunger below this: a hungry greeting |
| `WearyBelow` | 0.2 | Rest below this (or resting): a tired greeting |
| `FearfulSafetyBelow` | 0.3 | Safety below this turns hostility into fear |
| `GriefSimHours` / `GriefMinSalience` | 72 / 0.3 | Grief window and salience floor |
| Opinion weights and thresholds | | See [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family) |
| `WaryFromTier` / `FearfulFromTier` | Wanted / Notorious | Infamy tiers that make NPCs wary or fearful |
| `Gestures` | empty | Animation per greeting kind (the gesture hook) |

`FDANpcGreetingRules::ChooseKind`, in priority order:

1. **Hostile** if opinion is at or below -1.5, or the NPC believes the player harmed it or its kin and opinion is at or below -0.4 (**Fearful** instead if its Safety is below 0.3).
2. **Fearful** of a player at the Notorious infamy tier or worse.
3. **Wary** if opinion is at or below -0.4, or the player is Wanted or worse.
4. **Grieving** if a relative died in the last 72 sim hours and the memory still has salience 0.3 or more.
5. **Grateful** at opinion 1.5 or above.
6. **Hungry** if Hunger is below 0.25.
7. **Weary** if Rest is below 0.2 or it is resting.
8. **Warm** at opinion 0.4 or above.
9. Otherwise a **Nod** (35%) or a plain **Friendly** hello.

`EDANpcGreeting` order is part of the network format (None, Nod, Friendly, Warm, Grateful, Weary, Hungry, Grieving, Wary, Fearful, Hostile); new kinds go at the end. Every spoken kind has 3 lines (`NumLines`); None and Nod say nothing. The line is picked from a seed mixed from the NPC ID, the player's person number and the body's greeting count (`MakeSeed`), so the same seed and context give the same greeting. Lines are localizable text in `DANpcGreetingLines.cpp`, for example Friendly "Safe roads, traveller.", Hungry "Wouldn't have a crust to spare?", Wary "Keep your hands where I can see them.", Hostile "Get out of my sight."

### Nameplates and talking (DAUI)

Project Settings > Game > DarkAge UI (`UDAUISettings`):

| Setting | Default | Meaning |
|---|---|---|
| `bShowNpcNameplates` | true | |
| `NameplateRange` | 1500 cm | |
| `NameplateFadeDistance` | 400 cm | Names fade out over this last stretch of the range |
| `MaxNameplates` | 20 | Nearest first |
| `NameplateHeight` | 120 cm | |
| `NameplateFontSize` | 13 | |
| `bNameplatesNeedLineOfSight` | true | Hidden behind walls |
| `bShowNpcGreetings` | true | Greeting words under the nameplate |
| `TalkWalkAwayDistance` | 600 cm | The talk window closes past this |

`UDAUINameplates` floats each nearby body's replicated `Title` over its head. Pressing E on a body sends the talk request (`ServerInteract`, refused when the body cannot talk or is dead); the server fires `ADASimulationNpc::OnTalkNative(Player, NpcId)`, the quest system answers with an `FDADialogueResult`, and `UDAUIDialogueWindow` opens it (offered work, turn-ins, hire quotes, and the Trade section for shopkeepers). It closes on Farewell, Escape, the NPC dying or leaving, or the player walking past `TalkWalkAwayDistance`.

### Performance (`FDANpcBodyPerformance`)

Project Settings > DarkAge Simulation > NPC Bodies > Performance. Read when a body spawns.

| Setting | Default | What it does |
|---|---|---|
| `bUpdateRateOptimizations` | on | Distant bodies animate at a lower rate (URO), with skipped frames interpolated |
| `bOnlyAnimateWhenSeen` | on | No bone updates for bodies no camera sees |
| `BodyDrawDistance` | 6000 cm | Not drawn beyond this (0 = no limit) |
| `OutfitDrawDistance` | 0 (= body's) | Clothes not drawn beyond this |
| `MinLOD` | 0 | Never finer than this detail level; 1 or 2 cuts triangles |
| `bBodiesCastShadows` / `bOutfitsCastShadows` | on / on | Shadow passes per piece |
| `bClothSimulation` | off | Cloth physics on cloaks and robes |
| `bFixedBounds` | on | No per-frame bounds work |
| `FarDistance` | 2500 cm | Bodies with no player this close check errands less often |
| `bThrottleFarMovement` | off | Also move far bodies less often on the server (cheaper, but steppy) |
| `FarTickInterval` | 0.4 s | Tick interval for far bodies |
| `NetUpdateFrequency` | 10 | Network sends per second |
| `NetCullDistance` | 7000 cm | Players further than this are not sent the body |

Clothes follow the body's pose and bounds (leader pose, `bUseBoundsFromLeaderPoseComponent`), so they add draw calls but no animation work.

## How it works

### Pieces

| Type | File | What it is |
|---|---|---|
| `UDASimulationNpcProxySubsystem` | [`DASimulationNpcProxySubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DASimulationNpcProxySubsystem.h) | Server: spawns and removes bodies near players; holds each region's places |
| `ADASimulationNpc` | [`DASimulationNpc.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DASimulationNpc.h) | The body: a character with its own ability system and attribute set |
| `UDANpcAttentionComponent` | [`DANpcAttentionComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DANpcAttentionComponent.h) | Glancing (client) and greeting (server) |
| `FDANpcBodyErrands`, `FDANpcRegionPlaces`, `EDANpcBodyErrand` | [`DANpcBodyErrands.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DANpcBodyErrands.h) | Pure errand rules |
| `FDANpcLooks` and the JSON structs | [`DANpcLooks.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DANpcLooks.h) | Reading `NpcLooks.json`, picking looks and gaits |
| `FDANpcActivities` | [`DANpcActivities.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DANpcActivities.h) | Work loops and props |
| `FDANpcGlance`, `FDANpcGlanceSettings` | [`DANpcGlance.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DANpcGlance.h) | Who to look at |
| `FDANpcGreetingRules`, `FDANpcGreetingTuning`, `FDANpcGreetCooldowns` | [`DANpcGreeting.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/SimulationNpc/DANpcGreeting.h) | How to greet |
| `UDALocomotionAnimInstance` | [`DALocomotionAnimInstance.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Animation/DALocomotionAnimInstance.h) | Native, graph-free animation |
| `FDALookAtLimits`, `FDALookAtMath` | [`DALookAt.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Animation/DALookAt.h) | Look-at maths |
| `FDASmoothBodies` | [`DASmoothBodies.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Animation/DASmoothBodies.h) | Mesh performance, replicated movement smoothing, clip compatibility |
| `UDAUINameplates`, `UDAUIDialogueWindow` | `DAUI` | Nameplates and the talk window |

### Life of a body

```mermaid
sequenceDiagram
    participant P as Proxy subsystem (server)
    participant B as ADASimulationNpc (server)
    participant R as NPC record
    participant C as Clients
    P->>R: GatherAliveNpcsNear(player, 5000 cm)
    P->>B: spawn on the ground at home, InitFromRecord(record, archetype, title)
    B-->>C: replicate id, region, title, look faction/trade/sex
    C->>C: resolve look, gait, clothes from NpcLooks.json
    loop every ErrandCheckInterval
        B->>R: read Action, NextTradeSimTime
        B->>B: choose errand, walk (nav mesh or straight)
        B-->>C: Errand, bAtSpot
        C->>C: activity clips and prop
    end
    B->>C: MulticastGreet(kind, line, player) (unreliable)
    Note over B,R: health reaches 0
    B->>R: KillNpcBy(id, player person, location)
    B-->>C: bDead, linger 10 s, destroy
    P->>B: despawn when every player is past 6000 cm
```

The body never changes the record. Its server-only errand state (spot, retries, wander count, pause and market timers) is not saved; a respawned body picks its errand again from the record.

### Smooth at a distance

Far-off bodies used to look jerky for three reasons, all fixed:

1. The server moved far bodies only every `FarTickInterval`. Now only with `bThrottleFarMovement` (default off); far bodies still check errands less often.
2. Update Rate Optimizations held skipped frames. Now they are interpolated (`FDASmoothBodies::ApplyMeshPerformance`).
3. Clips switched hard as replicated speed flickered. Now speed is smoothed and blended in `UDALocomotionAnimInstance`.

Replicated movement smoothing is stretched to cover the gap between net updates (`FDASmoothBodies::SmoothReplicatedMovement`, from `NetUpdateFrequency`).

## Server authority and replication

| What | Where it runs | Sent to clients |
|---|---|---|
| Spawning, despawning, errands, walking | Server | Movement, `Errand` (`OnRep_Errand`), `bAtSpot` (`OnRep_AtSpot`) |
| Identity and looks | Server picks the NPC; clients resolve the look | `NpcId`, `HomeRegion`, `Title`, `Archetype` (null on clients for code presets, which are not assets), `LookFaction`, `LookRole`, `LookSex`, `bCanTalk`, `bKeepsShop`, `bDead` |
| Activities and props | Every machine that draws, from `bAtSpot` and the errand | nothing extra |
| Glancing | Each client | nothing |
| Greeting choice | Server, from the record and the player's infamy tier | `MulticastGreet(Greeting, Line, Player)`: an unreliable multicast of one byte for the kind, one byte for the line, and the player |
| Greeting words, gesture, gaze | Clients look up the words, show them for `BarkSeconds`, hold the greeted player's gaze for `GreetLookSeconds`, play the gesture clip if one fits the skeleton, fire `OnGreeted` | |
| Talking | Client presses E; server `ServerInteract` checks the body can talk and is alive, then `OnTalkNative` | Dialogue result |
| Death | Server (`HandleOutOfHealth` then `KillNpcBy`) | `bDead` (`OnRep_Dead`, `OnDeathCosmetic`) |

Nothing a client sends feeds the greeting choice. The greeting is chosen from the record's needs, grief and memories (`FDANpcGreetingRules::OpinionOf` with the player's `GetPlayerPerson`) and the infamy tier from `UDAInfamySubsystem`. `UDANpcAttentionComponent::OnChooseWordsNative` lets a listener on each machine change the words just before they show (the first-hour guide uses it for hints).

Bodies send their position 10 times a second by default (minimum 5) and are culled past 7000 cm.

## Data assets, settings and content

| Where | What |
|---|---|
| Project Settings > Game > DarkAge Simulation > NPC Bodies | `bNpcBodiesEnabled` (on: turns every body off without touching the simulation), `DefaultBodyLooks`, `LookRules`, `GroundTraceUp`, `GroundTraceDown`, `HomelessWanderRadius` |
| ... > NPC Bodies > Performance | `BodyPerformance` |
| ... > NPC Bodies > Glance | `Glance` |
| ... > NPC Bodies > Greetings | `Greetings` |
| Project Settings > Game > DarkAge UI | Nameplates and talking |
| `DefaultGame.ini`, `[/Script/DASimulation.DASimulationNpcProxySubsystem]` | `SimulationNpcClass`, `RelevanceRadius`, `DespawnRadius`, `MaxProxies`, `RelevanceCheckInterval` |
| `UDANpcArchetype` | `Mesh`, `AnimClass` (win over the looks data), `DefaultAttributesEffect` (applied to the body's ability system on spawn) |
| `Content/DarkAge/Data/NpcLooks.json` | `FemaleBody`, `MaleBody`, `Body`, `Rules`, `Gaits`, `GaitSpeedJitter`, `Activities` |
| `ADASettlement` > Places | `WorkArea`, `WorkAreaRadius`, `MarketArea`, `MarketAreaRadius` (draggable diamonds in the viewport), `WanderRadiusFraction` |

Third-party packs (git-ignored, copied into `Content` on each machine): ROG Modular Medieval Accessories and Robes (`/Game/ROG_Modular_Assets`), MoCap Online (`/Game/MCO_Mocap_Basics`), Easy Building System (`/Game/EasyBuildingSystem`), Medieval Fantasy Kitchen Accessories (`/Game/Medieval_Kitchen_Accesories_01`).

Blueprint hooks on the body: `OnDeathCosmetic`, `OnErrandChanged(NewErrand, OldErrand)`, `OnActivityChanged(bDoingActivity)`; on the attention component: `OnGreeted(Greeting, Player, Line)`.

## Saving

Bodies save nothing. They are rebuilt from the records, which are saved in the `DANpcSim` world section (see [NPC Simulation](NPC-Simulation)). Greeting cooldowns and glance state are never saved.

## Console and admin commands

There are no body-specific console commands. `UDASimulationNpcProxySubsystem::ForceSpawnProxy(NpcId)` spawns a body whatever the distance (debug; the next check removes it again if nobody is near), and `DespawnProxy` removes one. The admin suite's `da inspect` and the `sim` overlay show NPCs (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

## Tests

| Prefix | Covers |
|---|---|
| `DA.Simulation.NpcBody.SpawnTalkAndDie` | A body spawns for a record, talking reaches the server hook, death kills the record |
| `DA.Simulation.NpcBody.Errands.FollowTheSimulation` | Errand from the record's action and market visits |
| `DA.Simulation.NpcBody.Errands.PointsInDisc` | Seeded spots in a disc |
| `DA.Simulation.NpcBody.Looks.ParseFile`, `.FileBodyAndClips`, `.MostSpecificRuleWins`, `.Gaits` | Reading `NpcLooks.json`, `{Body}` expansion, rule specificity, gait picks |
| `DA.Simulation.NpcBody.Activities.Parse`, `.Resolve` | Activities section, trade over generic, weighted pick from the ID |
| `DA.Simulation.NpcBody.Glance.PicksNearestInView`, `.GlanceThenCooldown`, `.GreetingHoldsTheGaze`, `.RandomRange` | Glance rules |
| `DA.Simulation.NpcBody.Greeting.ChoosesByPriority`, `.OpinionFromMemories`, `.Grief`, `.LinesAndSeeds`, `.Cooldowns`, `.Text` | Greeting rules; `Text` checks every line has words |
| `DA.Gameplay.Animation.LookAt.Angles`, `.SplitHeadAndEyes`, `.EasesAndCapsSpeed` | Look-at maths |

## Known gaps and open work

- **Work clips need skeleton setup.** The activity and gait clips are on UE4 mannequin skeletons; until `UE4_Mannequin_Skeleton` is a Compatible Skeleton on `SKEL_CC_Male` and `SKEL_CC_Female`, NPCs stand with idles and hold nothing. Prop offsets ship at zero.
- **Bodies do not walk to farm work.** `UDAFarmSubsystem::GetCurrentWorkSite` exists but errands do not use it; there is no Farm errand.
- **Greeting gestures are empty** until clips are assigned in `Greetings > Gestures`.
- **Market errands need NPC trading on** (`bNpcTradingEnabled`).
- **Nav mesh** is needed for paths around obstacles; without one, bodies walk straight.
- **Witnessing uses home points**, not where bodies actually stand.
- **Farmers have no look rule** of their own and wear the catch-all clothes.

## Related pages

- [NPC Simulation](NPC-Simulation)
- [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family)
- [Infamy and Bounties](Infamy-and-Bounties) (infamy tiers in greetings)
- [Quests](Quests) (what the talk window shows)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Combat](Combat)
- Source: [`Source/DASimulation/Public/SimulationNpc`](https://github.com/Raio-Core/DA/tree/master/Source/DASimulation/Public/SimulationNpc), [`Source/DAGameplay/Public/Animation`](https://github.com/Raio-Core/DA/tree/master/Source/DAGameplay/Public/Animation), design notes [`Docs/TDD/07-NPC-Simulation.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-NPC-Simulation.md)
