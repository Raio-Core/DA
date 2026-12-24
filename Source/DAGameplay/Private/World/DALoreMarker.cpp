// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DALoreMarker.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogDALoreMarker, Log, All);

ADALoreMarker::ADALoreMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	// An engine shape until a pack mesh is drawn over it (DarkAge Placeholder Art). The interaction prompt is a visibility
	// sweep, so without a shape nobody could use this at all.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
	MarkerTitle = NSLOCTEXT("DarkAge", "DefaultWaystoneTitle", "Weathered Waystone");
	InscriptionText = NSLOCTEXT("DarkAge", "DefaultWaystoneText", "Keep to the king's road after dusk; salt the well if the roots creep near.");
}

FText ADALoreMarker::FormatInscription() const
{
	if (RegionName.IsNone())
	{
		return FText::Format(NSLOCTEXT("DarkAge", "LoreFmtNoRegion", "{0}: {1}"), MarkerTitle, InscriptionText);
	}
	return FText::Format(
		NSLOCTEXT("DarkAge", "LoreFmtRegion", "{0} ({1}): {2}"),
		MarkerTitle,
		FText::FromName(RegionName),
		InscriptionText);
}

FText ADALoreMarker::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(NSLOCTEXT("DarkAge", "ReadLorePrompt", "[E] Read {0}"), MarkerTitle);
}

void ADALoreMarker::OnInteractLocal(APawn* Interactor)
{
	UE_LOG(LogDALoreMarker, Log, TEXT("%s"), *FormatInscription().ToString());
}
