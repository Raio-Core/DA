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
and keep the plain capsule.

`bNeedsMaterials` on a look means "don't wear this unless every entry in `Materials` loads".

## Horses

The Dark Medieval Megapack's two horses (plain, saddled) each have one clip, and it only moves the head, ears and tail:
the legs never step. So horses come in two kinds:

- **Wild horses** (`Animal_Horse`) walk, graze and gallop. They wear the African Animals zebra body, the only owned
  horse-shaped mesh with walk, gallop and death clips, under a plain coat: dun 3, bay 2, grey 1. The coats are made by
  `scripts/editor/build_horse_coats.py`; until they exist `bNeedsMaterials` keeps the look off, so no zebra ever shows.
  `WalkAnimSpeed` 102 and `RunAnimSpeed` 1235 are measured from the pack's root-motion clips.
- **Town horses** (`Stand_Horse`, `Stand_SaddledHorse`) are the Megapack's own, standing still.

Skittish, herds of 5 to 8, startle at 22 m, gallop at 12 m/s. Hunting one yields meat, hide, bone and sinew. Riding is a
separate feature. It needs the Megapack horse to walk, either from a horse animation pack or by retargeting the zebra
clips onto its skeleton (the bone names differ, so that needs an IK Retargeter in the editor).

## Town animals

`ADAStandingAnimal` (place it at ground level, set `CreatureId`) is scenery: it wears a look from the JSON, plays its idle
clips and blocks pawns with a capsule. No health, no AI, nothing replicated. Shipped looks: `Stand_Horse`,
`Stand_SaddledHorse`, `Stand_Pig` (Animal Variety Pack) and `Stand_Rat` (Megapack, half size: the mesh is 25 cm tall).
It isn't tied to the farm simulation's pens: their pigs are still only numbers.

More than 100 m from every player a town animal sleeps: its body stops animating and people no longer bump into it. It wakes
at 95 m, before it is drawn (`DrawDistance` below), in the pose it fell asleep in. Distances and switches are in
`Project Settings > DarkAge Performance > Town Animals`. The capsule stays in the navigation mesh, so paths don't change.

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
on gentle slopes, upland (top 30% of height) or lowland, with every fourth lowland ground a `WildHerds` region
(`CreateWildHerdsTable`: wild horses, hares, the odd fox); labels `WL_*`, region name = the nearest settlement's region.

## Tests

`DA.Encounters.Wildlife.LooksParse`, `.LooksPick`, `.LooksOutfitAndProps`, `.EveryPresetHasALook`, `.HuntingTables`, `.ShippedLooks` (the real JSON; needs no pack);
`DA.Encounters.Animals.PresetsAreHuntable` now includes the fox and the horse.

## To verify on the PC

1. Copy the packs. From `D:\Work Station\Projects\UE\PreMade` into the project's `Content`, `/XC /XN /XO` leaving files that
   are already there alone (PowerShell):

   ```powershell
   $pre = "D:\Work Station\Projects\UE\PreMade"
   $dst = "D:\Work Station\Projects\UE\DA\Content"
   $dm  = "$pre\Dark Medieval Environment Megapack ( Dark Medieval Village Dark Medieval Dark )-ac4b8c18\Content\DarkMedieval"
   robocopy "$pre\ANIMAL VARIETY PACK-2dd7964c\Content\AnimalVarietyPack" "$dst\AnimalVarietyPack" /E /XC /XN /XO
   robocopy "$pre\AFRICAN ANIMALS PACK-9d73ed2e\Content\AfricanAnimalsPack\Zebra" "$dst\AfricanAnimalsPack\Zebra" /E /XD Maps /XC /XN /XO
   robocopy "$dm\Meshes" "$dst\DarkMedieval\Meshes" SK_Horse*.uasset PA_Horse*.uasset SK_Rat*.uasset PA_Rat*.uasset /XC /XN /XO
   robocopy "$dm\Materials" "$dst\DarkMedieval\Materials" MI_Horse.uasset MI_HorseEye.uasset MI_HorseHair.uasset MI_HorseSaddle.uasset MI_Rat.uasset MM_LeartesHair.uasset MM_MasterMaterialLeartes_Blended.uasset MM_MasterMaterialLeartesStudios.uasset MF_GroundMud.uasset /XC /XN /XO
   robocopy "$dm\Textures" "$dst\DarkMedieval\Textures" T_Horse_*.uasset T_HorseSaddle_*.uasset T_Rat_*.uasset T_Mud*.uasset T_ForestGroundwithMud_*.uasset T_Fill_*.uasset T_Default_White.uasset T_DirtMap.uasset T_Glass_Grunge.uasset /XC /XN /XO
   ```

   The zebra must sit at `Content\AfricanAnimalsPack`: the copy under `Content\DarkAge\Characters` can't be used, because
   its files refer to each other by the first path.
2. Compile, run `DA.Encounters`.
3. Editor closed: run `scripts/editor/build_horse_coats.py` (its header has the command). It makes `M_HorseCoat` and three
   colours in `Content/DarkAge/Materials/Horses`. Commit those four files; they are ours and hold no pack textures.
4. Run `place_wildlife.py` (editor closed), after the settlements are placed.
5. In play: animals stand on the ground facing their walk direction (else edit `MeshHeight`/`MeshYaw` in the JSON), feet
   don't slide (`WalkAnimSpeed`/`RunAnimSpeed`), crows fly in, land and scatter. `da spawn Animal_Horse 5` for a herd: no
   stripes beyond faint ones, no zebra. Town horses face forward and don't stand inside walls.

## Gaps

- No hare or bear in the owned packs (searched by file name, Dec 2026). The African Animals pack has crocodile, elephant,
  hippo, lion, rhino and zebra; only the zebra is used.
- Wild horses have the zebra's short upright mane and tufted tail.
- The boar wears the pack's farm pig; its dirty material variant could be set through `Materials` once slot order is
  checked in the editor.
- Birds don't avoid water or roofs, and ignore time of day.
