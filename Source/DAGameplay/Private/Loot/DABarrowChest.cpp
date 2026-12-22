// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loot/DABarrowChest.h"

#include "Components/StaticMeshComponent.h"
#include "Dice/DADndWorldInteractions.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADABarrowChest::ADABarrowChest()
{
	// An engine shape until a Blueprint or the placing script gives it a real mesh, so the prompt's sweep can find it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
	DifficultyClass = 14;
	SkillId = TEXT("Skill_Lockpicking");
	TrainsActivity = TEXT("Check.Lockpick");
	RefillSeconds = 4.f * 3600.f;
	// Grave goods: things to craft with, trade or keep. Never coin, never a finished weapon.
	Contents = {
		FDATreasureItem(TEXT("Item_CopperIngot"), 1, 3),
		FDATreasureItem(TEXT("Item_StrungAmberBeads"), 1, 1, 0.5f),
		FDATreasureItem(TEXT("Item_CarvedBoneComb"), 1, 1, 0.35f),
		FDATreasureItem(TEXT("Item_SilverMountedHornCup"), 1, 1, 0.15f),
	};
}

FDADiceRollResult ADABarrowChest::RollToOpen(int32 Modifier, FRandomStream& Stream, bool& bOutToolSpent) const
{
	const FDALockpickResult Try = FDADndWorldLogic::TryPickLock(Modifier, FMath::Max(1, DifficultyClass), EDADiceRollMode::Normal, &Stream);
	bOutToolSpent = Try.bConsumedPick || Try.bBrokenPick;
	return Try.Roll;
}

FText ADABarrowChest::GetClosedPrompt() const
{
	return NSLOCTEXT("DarkAge", "BarrowChestPrompt", "Pick the lock");
}

FText ADABarrowChest::GetOpenPrompt() const
{
	return NSLOCTEXT("DarkAge", "BarrowChestOpenPrompt", "Take what is in the chest");
}

FText ADABarrowChest::GetCheckName() const
{
	return NSLOCTEXT("DarkAge", "BarrowChestCheck", "Lockpicking");
}
