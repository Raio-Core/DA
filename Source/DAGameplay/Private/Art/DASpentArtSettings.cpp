// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Art/DASpentArtSettings.h"

#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

namespace DASpentArtSettingsPrivate
{
	const TCHAR* MadeMeshFolder = TEXT("/Game/DarkAge/Art/Meshes/");

	TSoftObjectPtr<UStaticMesh> MadeMesh(const TCHAR* Name)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("%sSM_DA_%s.SM_DA_%s"), MadeMeshFolder, Name, Name)));
	}

	FDASpentArt& AddNodeRow(TArray<FDASpentArt>& Out, const TCHAR* Kind, const TCHAR* Mesh, EDAPlaceholderFit Fit)
	{
		FDASpentArt& Row = Out.AddDefaulted_GetRef();
		Row.Slot = FName(*FString::Printf(TEXT("Spent%s"), Kind));
		Row.ActorClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Script/DALivelihoods.DAGatherNode")));
		Row.MatchProperty = TEXT("Kind");
		Row.MatchValue = Kind;
		Row.StateProperty = TEXT("ReplicatedCharges");
		Row.Test = EDASpentTest::AtMostZero;
		Row.BlueprintEvent = TEXT("OnChargesChanged");
		Row.Mesh = MadeMesh(Mesh);
		Row.Fit = Fit;
		return Row;
	}

	FDASpentArt& AddTreasureRow(TArray<FDASpentArt>& Out, const TCHAR* Slot, const TCHAR* ClassPath, const TCHAR* Mesh, EDAPlaceholderFit Fit)
	{
		FDASpentArt& Row = Out.AddDefaulted_GetRef();
		Row.Slot = Slot;
		Row.ActorClass = TSoftClassPtr<AActor>(FSoftObjectPath(ClassPath));
		Row.StateProperty = TEXT("State");
		Row.Test = EDASpentTest::TextMatches;
		Row.SpentValue = TEXT("Open|Empty");
		Row.BlueprintEvent = TEXT("OnTreasureStateChanged");
		Row.Mesh = MadeMesh(Mesh);
		Row.Fit = Fit;
		return Row;
	}
}

UDASpentArtSettings::UDASpentArtSettings()
{
	// Config replaces these as soon as DefaultGame.ini lists any rows (dress_spent.py apply).
	Rows = MakeDefaultRows();
}

TArray<FDASpentArt> UDASpentArtSettings::MakeDefaultRows()
{
	using namespace DASpentArtSettingsPrivate;
	TArray<FDASpentArt> Out;
	// Real-size made meshes stand at their own size; rubble and stubble take the footprint of what they replace.
	AddNodeRow(Out, TEXT("Tree"), TEXT("Stump"), EDAPlaceholderFit::None);
	AddNodeRow(Out, TEXT("Rock"), TEXT("Rubble"), EDAPlaceholderFit::Footprint).Scale = FVector(0.85);
	AddNodeRow(Out, TEXT("IronVein"), TEXT("SpentVein"), EDAPlaceholderFit::Footprint).Scale = FVector(0.85);
	AddNodeRow(Out, TEXT("SaltDeposit"), TEXT("Rubble"), EDAPlaceholderFit::Footprint).Scale = FVector(0.8);
	AddNodeRow(Out, TEXT("HerbPatch"), TEXT("Stubble"), EDAPlaceholderFit::Footprint);
	AddTreasureRow(Out, TEXT("OpenBarrowChest"), TEXT("/Script/DAGameplay.DABarrowChest"), TEXT("ChestOpen"), EDAPlaceholderFit::None);
	AddTreasureRow(Out, TEXT("DugBuriedBell"), TEXT("/Script/DAGameplay.DABuriedBell"), TEXT("DugHole"), EDAPlaceholderFit::Footprint);
	return Out;
}
