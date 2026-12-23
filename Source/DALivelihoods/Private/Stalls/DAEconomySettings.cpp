// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Stalls/DAEconomySettings.h"
#include "Engine/StaticMesh.h"
#include "Stalls/DAMarketStall.h"

UDAEconomySettings::UDAEconomySettings()
{
	// The Medieval Castle pack's market stalls, the ones the starting town is dressed with.
	StallMeshes = {
		TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Medieval_Environment/Asset/Meshes/sm_wood_market_A.sm_wood_market_A"))),
		TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Medieval_Environment/Asset/Meshes/sm_wood_market_B.sm_wood_market_B"))),
	};
}
