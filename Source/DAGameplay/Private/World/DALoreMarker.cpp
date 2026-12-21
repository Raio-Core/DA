// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DALoreMarker.h"
#include "Components/StaticMeshComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogDALoreMarker, Log, All);

ADALoreMarker::ADALoreMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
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
