# 🔧 Technical Design Document — Performance

<div align="center">

![Version](https://img.shields.io/badge/Version-0.1.0-blue?style=for-the-badge&logo=git)
![Status](https://img.shields.io/badge/Status-In%20Development-orange?style=for-the-badge&logo=trello)

[← Networking](04-Networking.md) | [Back to TDD Overview](00-Overview.md)

</div>

---

## 🩺 What Costs Us, December 2026

Read from the code, the editor scripts and the world data. **Nothing here has been measured yet**: gains are estimates for
the PC the game is played on (i7-10750H, RTX 2080 Super laptop, 1080p) until someone fills in the table at the end.

| # | Finding | Where the cost is | Expected gain | State |
|---|---------|-------------------|---------------|-------|
| 1 | Anti-aliasing was off and everything drew at full resolution with Lumen and Virtual Shadow Maps on Epic | GPU | 25 to 45% less GPU time | Done: TSR at 70% screen percentage |
| 2 | Every enemy and wild animal on the 8 km map, roughly 450 (up to 28 hunting grounds and 30 outlaw camps, counted from their spawn tables), moved, thought five times a second and ticked from the moment the level loaded, however far away | Game thread, server | 4 to 10 ms a frame on a listen server or in PIE | Done: they sleep |
| 3 | `ADAMoodDirector` (10 times a second) and `ADASkyWeatherDriver` (every frame) both turned the same sun, to slightly different angles; each turn redraws the sun's shadow maps | GPU, render thread | 1 to 4 ms, more among trees | Done: one owner, 0.25 degree steps. Brightness, colour and fog have one owner too (`11-World-Time-and-Weather.md`) |
| 4 | Grass cast shadows, and wind in the trees redrew theirs every frame | GPU | 1 to 3 ms in meadows and woods | Done, if the packs' materials sway (not checked) |
| 5 | The minimap rendered the world from above 10 times a second, even standing still | GPU, render thread | 0.5 to 2 ms on average, and steadier frames | Done: only when the view changes |
| 6 | Enemies were offered to the network 100 times a second, to 150 m | Server, bandwidth | Little for one player, a lot for 50 | Done: 20 a second, 120 m |
| 7 | Those 450 characters are all spawned as the level starts | Join stall, not frame rate | Seconds at load | Next: spawn a region when a player nears it |
| 8 | Standing town animals (up to 342 from `place_wildlife.py`) tick their meshes everywhere | Game thread | Under 1 ms | Done: they sleep past 100 m |

Looked at and left alone:

- **HLODs.** They need World Partition, and Sundered Reach is a single level on purpose (`build_sundered_reach.py`: players fell
  through unloaded ground). The scenery is already instanced, one component per mesh and material, so draw calls are low.
  Worth it once the map outgrows memory, not for frame rate now.
- **NPC tiers.** Wired: townsfolk are plain records stepped once a game minute, and only those within 50 m of a player get a
  body, at most 50. Those bodies already have draw distances, slower far ticks and reduced animation.
- **Dungeons and buildings.** No ticks, and dormant on the network.
- **Niagara.** The map's only placed effect is chimney smoke on five houses.
- **Texture streaming.** On. The pool size decides sharpness and memory, not frame rate.

### Finding 7, done: enemy regions fill on approach

`UDASpawnRegionSubsystem` (server) checks once a second which `ADAEnemySpawnRegion`s have a player within 250 m of their
**edge**, and fills those, nearest first, two enemies a frame. 30 seconds after the last player left, the region is emptied.

- Every region still plans its enemies at the start, so quests know what lives where before anyone has been there.
- Killed enemies keep their respawn time while the region is empty: leaving and coming back does not bring a boss back sooner.
- The living come back as the same individuals (look, starting place), but unhurt.
- A region is kept while one of its enemies is still near a player, such as a herd that bolted out of it. Corpses stay their own time.
- New enemies appear beyond the sleep distance (140 m) and the network distance (120 m), so they fall asleep once they stand on the ground
  and wake as the player closes in.
- After fast travel straight into a region, its enemies take up to a second or so to appear.
- `Max Spawned Regions` is 0, no limit. A limit protects the server but leaves the regions over it empty even with players in them.
- One region can be always spawned, or have its own distance and delay: `Spawn > On Approach` in its details.
- Dungeon enemies are not in regions and are not affected.

Settings: `Project Settings > DarkAge Performance > Enemy Regions`. `da.Perf.Report` logs how many regions are spawned. To
measure, time the start of the level with `Spawn On Approach` ticked and unticked.

The decision is `FDASpawnRegionRules`, tested by `DA.Encounters.SpawnRegions`.

### Settings

`Project Settings > DarkAge Performance`: sleep and wake distances (enemies and town animals apart), network rates, scenery draw, detail and wind distances,
grass shadows, sun step, minimap rates. Other knobs stay where they were: townsfolk under `DarkAge Simulation > NPC Bodies >
Performance`, animal drawing and its lowest detail level under `DarkAge Wildlife > Performance`, anti-aliasing and
`Screen Percentage` under `Rendering`. A resolution scale a player has chosen replaces
the default screen percentage.

### How to measure

1. Play Sundered Reach in a standalone window at 1080p, on Epic. Let it settle for a minute.
2. `stat unit` and `stat gpu`. Note Frame, Game, Draw and GPU at the overlook, in the town square and in open woods.
3. `da.Perf.Enabled 0`, wait ten seconds, note them again, then `da.Perf.Enabled 1`. (The network rates and the minimap's
   lighting only change for things spawned afterwards.)
4. For finding 1, compare `r.ScreenPercentage 100` with `r.ScreenPercentage 70`, and `r.AntiAliasingMethod 0` with `4`.
5. `da.Perf.Report` logs how many enemies and town animals are awake; away from camps and towns nearly all should be asleep.

| Place | Frame / Game / Draw / GPU, off | Frame / Game / Draw / GPU, on |
|-------|--------------------------------|-------------------------------|
| Overlook | not measured | not measured |
| Town square | not measured | not measured |
| Woods | not measured | not measured |

The rest of this page is the original design, not a description of the code.

---

## 🎯 Performance Targets

### Frame Budget (60 FPS = 16.67ms)

| Thread | Budget | Target | Critical Path |
|--------|--------|--------|---------------|
| **Game Thread** | 8.0ms | < 6.0ms | Gameplay, AI, Ability, Input |
| **Render Thread** | 8.0ms | < 6.0ms | Draw Calls, Shadows, Post-Process |
| **GPU** | 16.67ms | < 12.0ms | Vertex, Pixel, Compute |
| **RHI** | 1.0ms | < 0.5ms | Command Buffer, Resource Updates |

### Memory Budgets

| Pool | Budget | Target | Notes |
|------|--------|--------|-------|
| **System RAM** | 8 GB | < 6 GB | Includes OS |
| **Video RAM** | 6 GB | < 4 GB | Textures, Meshes, RTs |
| **Texture Streaming** | 2 GB | < 1.5 GB | Priority-based |
| **Static Meshes** | 500 MB | < 300 MB | Nanite where possible |
| **Skeletal Meshes** | 200 MB | < 150 MB | LODs critical |
| **Animations** | 300 MB | < 200 MB | Compression, streaming |
| **Audio** | 200 MB | < 150 MB | Streaming, compression |
| **Gameplay** | 500 MB | < 300 MB | Objects, AI, Effects |

---

## 🎮 Game Thread Optimization

### Tick Architecture

```mermaid
flowchart TD
    GT[Game Thread Frame] --> PreTick[Pre-Tick<br/>~0.1ms]
    PreTick --> Input[Input Processing<br/>~0.2ms]
    Input --> Char[Character Tick<br/>~1.5ms]
    Char --> Move[Movement Component<br/>~0.8ms]
    Char --> Anim[Animation Update<br/>~1.0ms]
    Char --> ASC[Ability System<br/>~0.5ms]
    Char --> ST[StateTree Tick<br/>~0.5ms]
    Char --> Cam[Camera Update<br/>~0.2ms]
    Char --> Net[Network Replication<br/>~0.5ms]
    Char --> AI[AI Controllers<br/>~1.0ms]
    AI --> Nav[Navigation<br/>~0.5ms]
    AI --> BT[Behavior/StateTree<br/>~0.5ms]
    AI --> Per[Perception<br/>~0.3ms]
    Char --> World[World Tick<br/>~1.0ms]
    World --> Phys[Physics Scene<br/>~0.8ms]
    World --> Part[Particles/Niagara<br/>~0.5ms]
    World --> Audio[Audio<br/>~0.3ms]
    World --> GC[Garbage Collection<br/>~0.5ms]
    World --> Post[Post-Tick<br/>~0.2ms]
```

### Optimization Strategies

#### 1. Tick Pruning

```cpp
// Only tick what's needed
ADAPlayerCharacter::ADAPlayerCharacter()
{
    // Disable tick if not needed
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.0f; // Every frame

    // But components can be more selective
    GetCharacterMovement()->SetComponentTickEnabled(true);
    GetMesh()->SetComponentTickEnabled(true); // Anim needs tick

    // Disable on dedicated server for non-local
    if (HasAuthority() && !IsLocallyControlled())
    {
        // Server doesn't need to tick camera
        CameraComponent->SetComponentTickEnabled(false);
    }
}

// Conditional tick for AI
void ADAAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Reduce tick rate for distant AI
    float DistSq = (GetPawn()->GetActorLocation() - PlayerLocation).SizeSquared();
    if (DistSq > 25000000.0f) // 5000cm
    {
        // Skip heavy logic, just update position
        return;
    }
}
```

#### 2. Component Activation

```cpp
// Activate components only when needed
void ADAPlayerCharacter::OnVariantChanged(FName NewVariant)
{
    // Deactivate unused variant components
    CombatComponent->SetComponentTickEnabled(NewVariant == "Combat");
    PlatformingComponent->SetComponentTickEnabled(NewVariant == "Platforming");
    StealthComponent->SetComponentTickEnabled(NewVariant == "SideScrolling");

    // Movement mode changes
    GetCharacterMovement()->SetMovementMode(
        NewVariant == "SideScrolling" ? MOVE_Flying : MOVE_Walking
    );
}
```

#### 3. Async Operations

```cpp
// Offload heavy computation to async tasks
void ADAProgressionSubsystem::CalculateXPRewards()
{
    // Use AsyncTask for heavy math
    AsyncTask(ENamedThreads::AnyThread, [this]()
    {
        // Heavy calculation
        TArray<FXPReward> Rewards = ComputeRewards();

        // Back to game thread for application
        AsyncTask(ENamedThreads::GameThread, [this, Rewards]()
        {
            ApplyRewards(Rewards);
        });
    });
}
```

---

## 🎨 Render Thread Optimization

### Draw Call Budget

| Category | Target Draw Calls | Technique |
|----------|-------------------|-----------|
| **Characters** | < 50 | Instancing, Merged Meshes |
| **Environment** | < 200 | HLOD, Nanite, Imposters |
| **VFX** | < 100 | GPU Sim, Ribbon/Mesh |
| **UI** | < 20 | Atlas, Batching |
| **Shadows** | < 30 | CSM, Virtual Shadow Maps |
| **Total** | **< 400** | |

### Nanite & Virtual Geometry

```cpp
// Enable Nanite for static environment
// In Build.cs or Project Settings
bUseNanite = true;

// Static meshes: Enable Nanite in editor
// Skeletal meshes: Use traditional LODs

// Nanite settings for performance
[/Script/Engine.NaniteSettings]
r.Nanite.MaxPixelsPerEdge=2.0
r.Nanite.ProxyTrianglePercent=10
r.Nanite.Streaming.MaxResources=2048
```

### Material Optimization

```hlsl
// Shader permutation reduction
// Use Material Layers instead of switches

// Bad: Many permutations
#if USE_NORMAL_MAP
    Normal = SampleNormal();
#endif
#if USE_ROUGHNESS_MAP
    Roughness = SampleRoughness();
#endif

// Good: Material Layer Blend
// Base Layer + Normal Layer + Roughness Layer
// Single shader, runtime blend
```

### Texture Streaming

```ini
; Config/DefaultEngine.ini
[TextureStreaming]
r.Streaming.PoolSize=2048
r.Streaming.MaxTempMemoryAllowed=512
r.Streaming.MinTempMemoryAllowed=128
r.Streaming.MaxEffectiveScreenSize=0
r.Streaming.UseFixedPoolSize=1

; Per-platform overrides
[/Script/Engine.TextureLODSettings]
; Mobile: Lower budgets
; Console: Higher budgets
```

---

## 🎭 Animation Optimization

### Evaluation Budget

| Component | Budget | Technique |
|-----------|--------|-----------|
| **State Machine** | 0.3ms | Minimize transitions, use cached poses |
| **Blend Spaces** | 0.2ms | Reduce dimensions, cache samples |
| **Montages** | 0.1ms | Limit concurrent, use slots |
| **IK** | 0.3ms | Two-bone IK, limit bones |
| **Cloth/Physics** | 0.2ms | GPU simulation, distance fields |
| **Total** | **1.0ms** | |

### Animation Blueprint Optimization

```cpp
// In AnimGraph - Use cached poses
// Bad: Multiple state machines evaluating same logic
// Good: Single state machine with layered blend

// Layered approach:
// Base Layer: Locomotion (cached)
// Additive Layer 1: Combat (slot)
// Additive Layer 2: Platforming (slot)
// Additive Layer 3: Hit React (slot)
// Post Process: IK (minimal bones)

// Use "Save Cached Pose" / "Use Cached Pose" nodes
// Avoid re-evaluating same state machine multiple times
```

### Skeletal Mesh LODs

| LOD | Screen Size | Triangles | Bones | Use Case |
|-----|-------------|-----------|-------|----------|
| **LOD 0** | 100% | 15,000 | Full | Close-up, Cinematics |
| **LOD 1** | 50% | 8,000 | Full | Normal gameplay |
| **LOD 2** | 25% | 4,000 | No fingers | Medium distance |
| **LOD 3** | 12% | 2,000 | No fingers, no face | Far distance |
| **LOD 4** | 5% | 500 | Torso only | Very far, crowds |

---

## ⚡ GPU Optimization

### Shader Complexity

```mermaid
flowchart LR
    Pixel[Pixel Shader] --> Base[Base Pass<br/>~4ms]
    Pixel --> Light[Lighting<br/>~3ms]
    Pixel --> Shadow[Shadows<br/>~2ms]
    Pixel --> Post[Post Process<br/>~1.5ms]
    Pixel --> VFX[VFX<br/>~1ms]
    Pixel --> UI[UI<br/>~0.5ms]
    
    Base --> Opt[Optimizations]
    Light --> Opt
    Shadow --> Opt
    Post --> Opt
    VFX --> Opt
    UI --> Opt

    Opt --> Inst[Instancing]
    Opt --> Cull[Frustum/Occlusion Culling]
    Opt --> LOD[LOD/HLOD]
    Opt --> VSM[Virtual Shadow Maps]
    Opt --> RT[Render Target Scaling]
```

### Render Target Scaling

```cpp
// Dynamic resolution scaling
void ADAPlayerController::UpdateDynamicResolution()
{
    static float FrameTimeHistory[60] = {0};
    static int32 FrameIndex = 0;

    FrameTimeHistory[FrameIndex++] = GEngine->GetAverageFrameTime();
    FrameIndex %= 60;

    float AvgFrameTime = 0;
    for (int i = 0; i < 60; i++) AvgFrameTime += FrameTimeHistory[i];
    AvgFrameTime /= 60;

    // Target 16.67ms (60 FPS)
    if (AvgFrameTime > 18.0f) // Over budget
    {
        CurrentResolutionScale = FMath::Max(0.5f, CurrentResolutionScale - 0.05f);
    }
    else if (AvgFrameTime < 14.0f) // Headroom
    {
        CurrentResolutionScale = FMath::Min(1.0f, CurrentResolutionScale + 0.02f);
    }

    GEngine->SetGlobalResolutionScale(CurrentResolutionScale);
}
```

### Post-Process Budget

| Effect | Cost | Optimization |
|--------|------|--------------|
| **Bloom** | 0.3ms | Lower resolution, separable |
| **DOF** | 0.5ms | Bokeh only when needed |
| **Motion Blur** | 0.4ms | Tile-based, lower samples |
| **AA (TSR)** | 1.0ms | Native TSR, history reuse |
| **Color Grading** | 0.1ms | LUT texture |
| **Vignette/Grain** | 0.05ms | Simple math |
| **Total** | **~2.5ms** | |

---

## 🧠 AI Performance

### AI Tick Budget

| System | Budget | Optimization |
|--------|--------|--------------|
| **Perception** | 0.3ms | Team senses, async traces |
| **Navigation** | 0.5ms | Shared paths, hierarchical |
| **StateTree** | 0.5ms | Batch evaluation, caching |
| **Targeting** | 0.2ms | Spatial partitioning |
| **Total** | **1.5ms** | |

### Navigation Optimization

```cpp
// Navigation settings for performance
[/Script/NavigationSystem.NavSystemConfig]
bEnableNavOctree=true
NavOctreeTileSize=4096
TileSize=2048
CellSize=19.2
CellHeight=19.2
AgentRadius=42.0
AgentHeight=192.0
AgentMaxSlope=45.0
AgentMaxStepHeight=40.0

// Use NavMesh tiles for streaming
// Only rebuild dirty tiles
// Share paths between similar AI
```

### AI LOD System

```cpp
// AI LOD based on distance to player
void ADAAIController::UpdateAILOD()
{
    float DistSq = (GetPawn()->GetActorLocation() - PlayerLocation).SizeSquared();

    if (DistSq < 1000000.0f) // < 1000cm
    {
        // LOD 0: Full simulation
        SetTickInterval(0.016f); // 60 Hz
        PerceptionComponent->SetSensesUpdateInterval(0.1f);
        StateTree->SetEvaluationFrequency(ETickRate::Full);
    }
    else if (DistSq < 25000000.0f) // < 5000cm
    {
        // LOD 1: Reduced
        SetTickInterval(0.033f); // 30 Hz
        PerceptionComponent->SetSensesUpdateInterval(0.2f);
        StateTree->SetEvaluationFrequency(ETickRate::Half);
    }
    else
    {
        // LOD 2: Minimal
        SetTickInterval(0.1f); // 10 Hz
        PerceptionComponent->SetSensesUpdateInterval(0.5f);
        StateTree->SetEvaluationFrequency(ETickRate::Quarter);
        // Disable complex behaviors
        DisableComplexTasks();
    }
}
```

---

## 📊 Profiling & Monitoring

### Unreal Insights Markers

```cpp
// Custom profiling scopes
#define DA_SCOPE_CYCLE_COUNTER(Name) \
    SCOPE_CYCLE_COUNTER(STAT_DA_##Name)

#define DA_SCOPE_SECONDS_COUNTER(Name) \
    SCOPE_SECONDS_COUNTER(STAT_DA_##Name)

// Usage
void ADAPlayerCharacter::Move(const FInputActionValue& Value)
{
    DA_SCOPE_CYCLE_COUNTER(Move);
    // ... movement logic
}

void UDAAbilitySystemComponent::ApplyGameplayEffect()
{
    DA_SCOPE_CYCLE_COUNTER(ApplyGE);
    // ... GE logic
}
```

### Stats Groups

```cpp
// In DAModule.cpp
DECLARE_STATS_GROUP(TEXT("DA Framework"), STATGROUP_DA, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("DA Move"), STAT_DA_Move, STATGROUP_DA);
DECLARE_CYCLE_STAT(TEXT("DA Ability Activate"), STAT_DA_AbilityActivate, STATGROUP_DA);
DECLARE_CYCLE_STAT(TEXT("DA StateTree Tick"), STAT_DA_StateTreeTick, STATGROUP_DA);
DECLARE_CYCLE_STAT(TEXT("DA Animation Update"), STAT_DA_AnimUpdate, STATGROUP_DA);
DECLARE_CYCLE_STAT(TEXT("DA Camera Update"), STAT_DA_CameraUpdate, STATGROUP_DA);
DECLARE_CYCLE_STAT(TEXT("DA Variant Switch"), STAT_DA_VariantSwitch, STATGROUP_DA);
DECLARE_DWORD_ACCUMULATOR(TEXT("DA Active Abilities"), STAT_DA_ActiveAbilities, STATGROUP_DA);
DECLARE_DWORD_ACCUMULATOR(TEXT("DA Active Effects"), STAT_DA_ActiveEffects, STATGROUP_DA);
DECLARE_FLOAT_ACCUMULATOR(TEXT("DA Frame Time"), STAT_DA_FrameTime, STATGROUP_DA);
```

### Console Commands for Profiling

```ini
; Config/DefaultEngine.ini
[ConsoleCommands]
; Performance
stat DA              ; Show DA stats group
stat GPU             ; GPU stats
stat Unit            ; Frame time breakdown
stat Game            ; Game thread stats
stat Anim            ; Animation stats
stat AI              ; AI stats
stat Net             ; Network stats

; Debug
ShowDebug AbilitySystem
ShowDebug AI
ShowDebug Animation
ShowDebug Camera
ShowDebug Input

; Visualization
p.VisualizeMovement 1
p.VisualizeNavigation 1
p.VisualizePerception 1
a.DrawNavigation 1
```

---

## 🎯 Platform-Specific Budgets

### PC (Target: RTX 3060 / RX 6600)

| Setting | Value |
|---------|-------|
| **Resolution** | 1920x1080 (Dynamic 70-100%) |
| **Quality Preset** | High |
| **Shadow Quality** | Medium (VSM) |
| **Texture Quality** | High |
| **View Distance** | High |
| **AA** | TSR |
| **VSync** | Off (GSync/FreeSync) |

### Console (PS5 / Xbox Series X)

| Setting | Value |
|---------|-------|
| **Resolution** | 4K (Dynamic 60-100%) |
| **Quality Preset** | High |
| **Ray Tracing** | Shadows only (optional) |
| **Frame Rate** | 60 FPS (120 FPS mode: 1440p) |
| **Fast I/O** | Texture streaming priority |

### Low-End / Steam Deck

| Setting | Value |
|---------|-------|
| **Resolution** | 1280x800 (Dynamic 50-100%) |
| **Quality Preset** | Low |
| **Shadow Quality** | Low (CSM) |
| **Texture Quality** | Medium |
| **View Distance** | Low |
| **AA** | FSR 2.0 |
| **FPS Cap** | 30/40/60 |

---

## 🔗 Related Documents

| Document | Link |
|----------|------|
| **TDD Overview** | [00-Overview.md](00-Overview.md) |
| **Architecture** | [01-Architecture.md](01-Architecture.md) |
| **Module Design** | [02-Module-Design.md](02-Module-Design.md) |
| **Data Flow** | [03-Data-Flow.md](03-Data-Flow.md) |
| **Networking** | [04-Networking.md](04-Networking.md) |
| **GDD Level Design** | [../GDD/05-Level-Design.md](../GDD/05-Level-Design.md) |

---

> **Profiling Workflow**: 1) `stat DA` → identify hotspots → 2) Unreal Insights trace → 3) Optimize hottest path → 4) Verify with `stat Unit`/`stat GPU` → 5) Regression test on target hardware.
