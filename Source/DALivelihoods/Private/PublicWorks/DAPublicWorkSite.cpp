// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorkSite.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "DALivelihoods.h"
#include "Net/UnrealNetwork.h"
#include "PublicWorks/DAPublicWorksSubsystem.h"

ADAPublicWorkSite::ADAPublicWorkSite(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bReplicates = true;
	bAlwaysRelevant = false;
	SetNetCullDistanceSquared(FMath::Square(30000.0));
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	CrossingBlocker = CreateDefaultSubobject<UBoxComponent>(TEXT("CrossingBlocker"));
	CrossingBlocker->SetupAttachment(Root);
	CrossingBlocker->SetBoxExtent(FVector(100.f, 400.f, 200.f));
	CrossingBlocker->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CrossingBlocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CrossingBlocker->SetCanEverAffectNavigation(true);
	CrossingBlocker->SetHiddenInGame(true);
}

FName ADAPublicWorkSite::GetWorkId() const
{
	return Definition.WorkId;
}

FDAPublicWorkDefinitionData ADAPublicWorkSite::GetEffectiveDefinition() const
{
	FDAPublicWorkDefinitionData Effective = Definition;
	if (DefinitionAsset)
	{
		Effective = DefinitionAsset->Definition;
		Effective.WorkId = Definition.WorkId;
		Effective.DisplayName = Definition.DisplayName;
		Effective.RegionId = Definition.RegionId;
		Effective.TerritoryId = Definition.TerritoryId;
	}
	Effective.FillFromPresetIfEmpty();
	return Effective;
}

void ADAPublicWorkSite::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UDAPublicWorksSubsystem* Works = UDAPublicWorksSubsystem::Get(this))
		{
			Works->RegisterSite(this);
		}
	}
	ApplyCrossing();
}

void ADAPublicWorkSite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UDAPublicWorksSubsystem* Works = UDAPublicWorksSubsystem::Get(this))
		{
			Works->UnregisterSite(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ADAPublicWorkSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAPublicWorkSite, View);
	DOREPLIFETIME(ADAPublicWorkSite, bCrossingOpen);
}

bool ADAPublicWorkSite::IsWithinReach(const FVector& Location, float MinRangeCm) const
{
	const float Range = FMath::Max(ContributeRadius, MinRangeCm);
	return FVector::DistSquared(Location, GetActorLocation()) <= FMath::Square(static_cast<double>(Range));
}

void ADAPublicWorkSite::SetServerView(const FDAPublicWorkView& NewView, bool bNewCrossingOpen)
{
	if (!HasAuthority())
	{
		return;
	}
	View = NewView;
	bCrossingOpen = bNewCrossingOpen;
	OnRep_View(); // Server and listen host; clients get it through replication.
}

void ADAPublicWorkSite::OnRep_View()
{
	ApplyCrossing();
	if (!bHasShownCondition || LastShownCondition != View.Condition)
	{
		const EDAPublicWorkCondition Old = LastShownCondition;
		LastShownCondition = View.Condition;
		const bool bFirst = !bHasShownCondition;
		bHasShownCondition = true;
		ReceiveConditionChanged(bFirst ? View.Condition : Old, View.Condition);
	}
	OnWorkChanged.Broadcast(this);
}

void ADAPublicWorkSite::ApplyCrossing()
{
	const EDAPublicWorkKind Kind = DefinitionAsset ? DefinitionAsset->Definition.Kind : Definition.Kind;
	const bool bCrossing = Kind == EDAPublicWorkKind::Bridge || Kind == EDAPublicWorkKind::Ford;
	CrossingBlocker->SetCollisionEnabled(bCrossing && !bCrossingOpen ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}
