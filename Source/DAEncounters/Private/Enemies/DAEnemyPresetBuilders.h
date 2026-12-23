// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyDefinition.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

/**
 * Small helpers shared by the code presets (DAEnemyPresets.cpp, DAEnemyLorePresets.cpp). Private to the module: they
 * only exist to keep preset tables short and readable.
 */
namespace DAEnemyPresetBuilders
{
	/**
	 * Where a new preset object called Name should live: Outer (or the transient package) unless an object with that
	 * name is already there, then a fresh transient package. A preset's object name is its ID, so two live presets with
	 * one ID must never share an outer: NewObject would replace the first in place, and asserts if anything still holds
	 * it (the FindPreset cache does). The name, and so the ID, stays the same either way.
	 */
	inline UObject* OuterForPreset(UObject* Outer, FName Name)
	{
		UObject* Wanted = Outer ? Outer : GetTransientPackage();
		if (!FindObjectFast<UObject>(Wanted, Name))
		{
			return Wanted;
		}
		const FName PackageName = MakeUniqueObjectName(nullptr, UPackage::StaticClass(), FName(TEXT("/Temp/DAEnemyPresets")));
		UPackage* Fresh = CreatePackage(*PackageName.ToString());
		Fresh->SetFlags(RF_Transient);
		return Fresh;
	}

	inline FDALootEntry Yield(const TCHAR* ItemId, int32 Min, int32 Max, int32 ChanceBasisPoints = 10000)
	{
		FDALootEntry Entry;
		Entry.Item = FDAItemAmount(FName(ItemId), Min);
		Entry.MaxCount = Max;
		Entry.ChanceBasisPoints = ChanceBasisPoints;
		return Entry;
	}

	/** Makes Def a wild animal: no coin, no ordinary loot, butchery instead. */
	inline void MakeAnimal(UDAEnemyDefinition& Def, EDAAnimalTemperament Temperament, EDAArmourClass Hide, TArray<FDALootEntry> Butchery)
	{
		Def.Animal.bIsAnimal = true;
		Def.Animal.Temperament = Temperament;
		Def.Animal.ButcheryYield.Entries = MoveTemp(Butchery);
		Def.ArmourClass = Hide;
		Def.BodySurface = EDABodySurface::Hide;
		Def.Loot.MinCoins = 0;
		Def.Loot.MaxCoins = 0;
	}

	inline FDAEnemyAttack MakeAttack(FName Name, EDAAttackShapeKind Kind, float Reach, float Damage, float Windup, float Recover, float Cooldown,
		float MaxDistance, float MinDistance = 0.f, float Angle = 90.f, float Width = 200.f)
	{
		FDAEnemyAttack Attack;
		Attack.Name = Name;
		Attack.Shape.Kind = Kind;
		Attack.Shape.Reach = Reach;
		Attack.Shape.ConeAngleDegrees = Angle;
		Attack.Shape.LineWidth = Width;
		Attack.Damage = Damage;
		Attack.WindupSeconds = Windup;
		Attack.RecoverSeconds = Recover;
		Attack.CooldownSeconds = Cooldown;
		Attack.MinTargetDistance = MinDistance;
		Attack.MaxTargetDistance = MaxDistance;
		return Attack;
	}

	inline void Fill(UDAEnemyDefinition& Def, const TCHAR* DisplayName, FName Faction, int32 Level, float Health, float Reduction, float Speed,
		int32 MinCoins, int32 MaxCoins)
	{
		Def.DisplayName = FText::FromString(DisplayName);
		Def.Faction = Faction;
		Def.Level = Level;
		Def.MaxHealth = Health;
		Def.DamageReduction = Reduction;
		Def.ChaseSpeed = Speed;
		Def.Loot.MinCoins = MinCoins;
		Def.Loot.MaxCoins = MaxCoins;
		Def.Attacks.Reset();
	}

	inline FDABossPhase MakePhase(float StartsAt, TArray<int32> Attacks, float Damage = 1.f, float Speed = 1.f, float Cooldown = 1.f)
	{
		FDABossPhase Phase;
		Phase.StartsAtHealthPercent = StartsAt;
		Phase.AttackIndices = MoveTemp(Attacks);
		Phase.DamageMultiplier = Damage;
		Phase.SpeedMultiplier = Speed;
		Phase.CooldownMultiplier = Cooldown;
		return Phase;
	}
}
