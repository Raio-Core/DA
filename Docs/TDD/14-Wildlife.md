# 14. Wildlife: animal bodies, ambient birds, hunting grounds

Module `DAEncounters`, folder `Wildlife/`. Builds on the wild animals in `Enemies/` (temperaments, herds, butchery).

## Animal bodies

Every `ADAEnemyCharacter` has a `UDACreatureBodyComponent`. When the enemy's definition ID is known (server at spawn,
clients when the ID replicates), the component looks the ID up in `Content/DarkAge/Data/CreatureLooks.json` and, if the
character's mesh is still empty (a Blueprint subclass with its own look always wins), sets:

- mesh, per-slot materials, placement (`MeshHeight`, `MeshYaw`, `Scale`) and capsule size, on every machine;
- clips, only where there is a screen: a random idle from `IdleAnims` while still (a new one each time one ends),
  `WalkAnim`/`RunAnim` above `IdleSpeedThreshold`, played at speed / `WalkAnimSpeed` (or `RunAnimSpeed`), clamped to
  `MinAnimPlayRate`..`MaxAnimPlayRate`, with a random start so herds don't move in step;
- an attack clip when an attack's telegraph starts (by attack name, `"*"` = any), unless the attack has a montage;
- the death clip on death instead of the ragdoll (no clip = ragdoll as before).
- clothes and weapons for people (`Outfit`, `Props`): see [14-Lore-Enemies](14-Lore-Enemies.md#bodies).

Clips are blended by `UDALocomotionAnimInstance` (shared with NPCs): idles cross-fade, walk and run blend by smoothed
speed and stay in step, attacks and death fade in over the top. Each look also sets `Acceleration`, `Braking` and
`TurnRate` on the character's movement, so animals ease into a run, slow to a stop and curve round instead of
snapping. Replicated movement smoothing covers the gap between network updates.

Several looks per animal are picked by weight from a replicated `LookSeed` (from the spawn seed), so a deer is a stag
or a doe on every machine alike.

Shipped data: Animal Variety Pack at `/Game/AnimalVarietyPack` (git-ignored; copy the pack's `Content/AnimalVarietyPack`
into the project's `Content` on each machine): red deer (stag 1 : doe 2), wolf (`Enemy_Wolf`), fox (new preset
`Animal_Fox`), and the pack's pig for `Animal_Boar`. `Animal_Hare` and `Animal_Bear` have no mesh in the owned packs
yet and keep the plain capsule.

### Performance (Project Settings > DarkAge Wildlife > Animal Bodies)

URO, animate only when seen, `DrawDistance` 9000, `MinLOD`, shadows, fixed bounds. AI cost is the enemy brain's
(`ThinkIntervalSeconds`).

## Ambient birds

`UDAAmbientWildlifeSubsystem` (a tickable world subsystem, never on a dedicated server) keeps flocks of `ADAAmbientBird`
around the local player. Birds are local scenery: not replicated, no collision, moved along an arc without physics.
A flock flies in from one side and lands 15-45 m away, pecks, preens and struts about, scatters when the player comes
within `ScareRadius` (half the time landing again further off, otherwise leaving), moves on by itself after
`GroundedSecondsMin..Max`, and is removed beyond `DespawnDistance`. Sitting birds tick five times a second.
All tuning is under Project Settings > DarkAge Wildlife > Ambient Birds; bird kinds are the `Birds` list in the JSON
(shipped: the pack's crow).

## Hunting grounds

`ADAEnemySpawnRegion` gained `StarterTable` (Wilds, HuntingGrounds, Uplands) for regions with no table asset. New
`DAEnemyPresets::CreateUplandsTable`: wolf packs, a few deer, foxes, the odd bear. The hunting grounds table now has
foxes too. `scripts/editor/place_wildlife.py` places 28 regions in Lvl_SunderedReach at least 500 m from any settlement,
on gentle slopes, upland (top 30% of height) or lowland; labels `WL_*`, region name = the nearest settlement's region.

## Tests

`DA.Encounters.Wildlife.LooksParse`, `.LooksPick`, `.LooksOutfitAndProps`, `.EveryPresetHasALook`, `.HuntingTables`; `DA.Encounters.Animals.PresetsAreHuntable` now
includes the fox.

## To verify on the PC

1. Copy the pack: `robocopy "D:\Work Station\Projects\UE\PreMade\ANIMAL VARIETY PACK-2dd7964c\Content\AnimalVarietyPack" "D:\Work Station\Projects\UE\DA\Content\AnimalVarietyPack" /E`
2. Compile, run `DA.Encounters`.
3. Run `place_wildlife.py` (editor closed).
4. In play: animals stand on the ground facing their walk direction (else edit `MeshHeight`/`MeshYaw` in the JSON),
   feet don't slide (`WalkAnimSpeed`/`RunAnimSpeed`), crows fly in, land and scatter.

## Gaps

- No horse, hare or bear mesh in the owned packs (the Stable pack is buildings only); the African Animals pack was not
  checked.
- The boar wears the pack's farm pig; its dirty material variant could be set through `Materials` once slot order is
  checked in the editor.
- Birds don't avoid water or roofs, and ignore time of day.
