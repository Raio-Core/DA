// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DABuriedBell.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADABuriedBell::ADABuriedBell()
{
	// A low mound until a Blueprint or the placing script gives it a real mesh.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
	DifficultyClass = 11;
	SkillId = TEXT("Skill_Mining");
	TrainsActivity = TEXT("Gather.Rock");
	PerPlayerCooldownSeconds = 4.f;
	// Bell metal is copper and tin.
	Contents = {
		FDATreasureItem(TEXT("Item_CopperIngot"), 4, 6),
		FDATreasureItem(TEXT("Item_TinIngot"), 1, 2),
		FDATreasureItem(TEXT("Item_CarvedPrayerBeads"), 1, 1, 0.5f),
	};
}

FText ADABuriedBell::GetClosedPrompt() const
{
	return FText::Format(NSLOCTEXT("DarkAge", "ExcavateBellPrompt", "Dig up {0}"), BellName);
}

FText ADABuriedBell::GetOpenPrompt() const
{
	return FText::Format(NSLOCTEXT("DarkAge", "OpenBellPrompt", "Take the metal of {0}"), BellName);
}

FText ADABuriedBell::GetCheckName() const
{
	return NSLOCTEXT("DarkAge", "BellCheck", "Digging");
}
