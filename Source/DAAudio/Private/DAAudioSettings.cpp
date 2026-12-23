// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAAudioSettings.h"

UDAAudioSettings::UDAAudioSettings()
{
	SwingWeights = {
		{ EDAWeaponKind::Unarmed, EDASwingWeight::Light },
		{ EDAWeaponKind::Dagger, EDASwingWeight::Light },
		{ EDAWeaponKind::Sword, EDASwingWeight::Medium },
		{ EDAWeaponKind::Axe, EDASwingWeight::Heavy },
		{ EDAWeaponKind::Spear, EDASwingWeight::Medium },
		{ EDAWeaponKind::Bow, EDASwingWeight::Shot },
		{ EDAWeaponKind::Staff, EDASwingWeight::Medium },
	};

	// Same order as the names in Config/DefaultEngine.ini, [/Script/Engine.PhysicsSettings].
	PhysicalSurfaces.Add(SurfaceType1, EDAFootSurface::Grass);
	PhysicalSurfaces.Add(SurfaceType2, EDAFootSurface::Dirt);
	PhysicalSurfaces.Add(SurfaceType3, EDAFootSurface::Stone);
	PhysicalSurfaces.Add(SurfaceType4, EDAFootSurface::Wood);
	PhysicalSurfaces.Add(SurfaceType5, EDAFootSurface::Mud);
	PhysicalSurfaces.Add(SurfaceType6, EDAFootSurface::Snow);
	PhysicalSurfaces.Add(SurfaceType7, EDAFootSurface::Gravel);
	PhysicalSurfaces.Add(SurfaceType8, EDAFootSurface::Sand);
	PhysicalSurfaces.Add(SurfaceType9, EDAFootSurface::Metal);
	PhysicalSurfaces.Add(SurfaceType10, EDAFootSurface::Leaves);

	const auto Rule = [this](const TCHAR* Text, EDAFootSurface Surface)
	{
		FDASurfaceNameRule& Added = SurfaceNames.AddDefaulted_GetRef();
		Added.NameContains = Text;
		Added.Surface = Surface;
	};
	// No short words that hide in others: "Iron" is in every "Environment".
	Rule(TEXT("Snow"), EDAFootSurface::Snow);
	Rule(TEXT("Mud"), EDAFootSurface::Mud);
	Rule(TEXT("Plank"), EDAFootSurface::Wood);
	Rule(TEXT("Wood"), EDAFootSurface::Wood);
	Rule(TEXT("Timber"), EDAFootSurface::Wood);
	Rule(TEXT("Dock"), EDAFootSurface::Wood);
	Rule(TEXT("Bridge"), EDAFootSurface::Wood);
	Rule(TEXT("Gravel"), EDAFootSurface::Gravel);
	Rule(TEXT("Cobble"), EDAFootSurface::Stone);
	Rule(TEXT("Stone"), EDAFootSurface::Stone);
	Rule(TEXT("Rock"), EDAFootSurface::Stone);
	Rule(TEXT("Brick"), EDAFootSurface::Stone);
	Rule(TEXT("Cliff"), EDAFootSurface::Stone);
	Rule(TEXT("Dungeon"), EDAFootSurface::Stone);
	Rule(TEXT("Crypt"), EDAFootSurface::Stone);
	Rule(TEXT("Cave"), EDAFootSurface::Stone);
	Rule(TEXT("Sand"), EDAFootSurface::Sand);
	Rule(TEXT("Leaves"), EDAFootSurface::Leaves);
	Rule(TEXT("Dirt"), EDAFootSurface::Dirt);
	Rule(TEXT("Soil"), EDAFootSurface::Dirt);
	Rule(TEXT("Road"), EDAFootSurface::Dirt);
	Rule(TEXT("Grass"), EDAFootSurface::Grass);
	Rule(TEXT("Meadow"), EDAFootSurface::Grass);
	Rule(TEXT("Metal"), EDAFootSurface::Metal);

	ArmourClassVolume = {
		{ EDAArmourClass::Cloth, 0.3f },
		{ EDAArmourClass::Leather, 0.5f },
		{ EDAArmourClass::Mail, 0.8f },
		{ EDAArmourClass::Plate, 1.f },
	};
	NpcArmourByRole.Add(FName(TEXT("Soldier")), EDAArmourClass::Mail);

	MaleVoices = { FName(TEXT("MaleB")), FName(TEXT("MaleC")) };
	FemaleVoices = { FName(TEXT("FemaleA")), FName(TEXT("FemaleB")) };
	MonsterVoices = { FName(TEXT("Monster")) };
}
