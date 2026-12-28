// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAInstancedScatter.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Performance/DAPerformanceSettings.h"

ADAInstancedScatter::ADAInstancedScatter()
{
	// Ground traces for villagers look past anything with this tag (see DASimulationNpcProxySubsystem).
	Tags.Add(TEXT("DA.Scenery"));

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	SetRootComponent(Root);
}

void ADAInstancedScatter::AddInstances(UStaticMesh* Mesh, const TArray<UMaterialInterface*>& Materials,
	const TArray<FTransform>& Transforms, bool bCollision, float CullEnd)
{
	if (!Mesh || Transforms.IsEmpty())
	{
		return;
	}

	UHierarchicalInstancedStaticMeshComponent* Component = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transactional);
	Component->CreationMethod = EComponentCreationMethod::Instance;
	Component->SetMobility(EComponentMobility::Static);
	Component->SetStaticMesh(Mesh);
	for (int32 Index = 0; Index < Materials.Num(); ++Index)
	{
		Component->SetMaterial(Index, Materials[Index]);
	}
	Component->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Component->SetCanEverAffectNavigation(bCollision);
	// Grass, flowers and bushes are what goes without collision: hundreds of thousands of them, too small to bounce light.
	Component->bAffectDistanceFieldLighting = bCollision;
	// Scatter components span up to 8 km, so the player is always inside their combined bounds (distance 0 to the texture streamer).
	// Scale down their streaming distance factor so map-wide scatter never pins max mips across all packs simultaneously.
	Component->StreamingDistanceMultiplier = bCollision ? 0.35f : 0.18f;
	if (CullEnd > 0.f)
	{
		Component->SetCullDistances(FMath::TruncToInt(CullEnd * 0.8f), FMath::TruncToInt(CullEnd));
	}
	Component->SetupAttachment(GetRootComponent());
	AddInstanceComponent(Component);
	Component->RegisterComponent();
	Component->AddInstances(Transforms, false, true);
}

void ADAInstancedScatter::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return; // Draws nothing.
	}
	ForEachComponent<UInstancedStaticMeshComponent>(false, [this](UInstancedStaticMeshComponent* Component)
	{
		FAuthored& Entry = Authored.AddDefaulted_GetRef();
		Entry.Component = Component;
		Entry.CullStart = Component->InstanceStartCullDistance;
		Entry.CullEnd = Component->InstanceEndCullDistance;
		Entry.LodScale = Component->InstanceLODDistanceScale;
		Entry.StreamingMultiplier = Component->StreamingDistanceMultiplier;
		Entry.WindDistance = Component->WorldPositionOffsetDisableDistance;
		Entry.ShadowCache = Component->ShadowCacheInvalidationBehavior;
		Entry.bCastShadow = Component->CastShadow;
	});
	PerformanceHandle = FDAPerformanceRules::OnEnabledChanged().AddUObject(this, &ADAInstancedScatter::ApplyPerformance);
	ApplyPerformance();
}

void ADAInstancedScatter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FDAPerformanceRules::OnEnabledChanged().Remove(PerformanceHandle);
	Super::EndPlay(EndPlayReason);
}

void ADAInstancedScatter::ApplyPerformance()
{
	const bool bEnabled = FDAPerformanceRules::IsEnabled();
	const FDASceneryPerformance& Rules = GetDefault<UDAPerformanceSettings>()->Scenery;
	for (const FAuthored& Entry : Authored)
	{
		UInstancedStaticMeshComponent* Component = Entry.Component.Get();
		if (!Component)
		{
			continue;
		}
		int32 CullStart = Entry.CullStart;
		int32 CullEnd = Entry.CullEnd;
		float LodScale = Entry.LodScale;
		float StreamingMultiplier = Entry.StreamingMultiplier;
		int32 WindDistance = Entry.WindDistance;
		EShadowCacheInvalidationBehavior ShadowCache = Entry.ShadowCache;
		bool bCastShadow = Entry.bCastShadow;
		if (bEnabled)
		{
			CullStart = FMath::TruncToInt(CullStart * Rules.DrawDistanceScale);
			CullEnd = FMath::TruncToInt(CullEnd * Rules.DrawDistanceScale);
			LodScale *= Rules.LodDistanceScale;
			const bool bCollision = Component->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
			// Map-wide HISM bounds trick the texture streamer into thinking distant instances are at distance 0.
			StreamingMultiplier = FMath::Min(Entry.StreamingMultiplier, bCollision ? 0.35f : 0.18f);
			// Scenery that is neither solid nor ever hidden by distance is the town's water: leave its waves alone.
			if (bCollision || Entry.CullEnd > 0)
			{
				if (Rules.WindDistance > 0.f)
				{
					WindDistance = FMath::TruncToInt(Rules.WindDistance);
				}
				if (Rules.bStillShadows)
				{
					ShadowCache = EShadowCacheInvalidationBehavior::Static;
				}
			}
			if (FDAPerformanceRules::IsGroundCover(Rules, bCollision, static_cast<float>(Entry.CullEnd)))
			{
				bCastShadow &= Rules.bGroundCoverCastsShadows;
			}
		}

		// Rebuilding a component with tens of thousands of copies is slow, so touch only what differs.
		if (Component->InstanceStartCullDistance != CullStart || Component->InstanceEndCullDistance != CullEnd)
		{
			Component->SetCullDistances(CullStart, CullEnd);
		}
		if (!FMath::IsNearlyEqual(Component->InstanceLODDistanceScale, LodScale))
		{
			Component->SetLODDistanceScale(LodScale);
		}
		if (!FMath::IsNearlyEqual(Component->StreamingDistanceMultiplier, StreamingMultiplier))
		{
			Component->StreamingDistanceMultiplier = StreamingMultiplier;
			Component->MarkRenderStateDirty();
		}
		if (static_cast<bool>(Component->CastShadow) != bCastShadow)
		{
			Component->SetCastShadow(bCastShadow);
		}
		if (Component->WorldPositionOffsetDisableDistance != WindDistance || Component->ShadowCacheInvalidationBehavior != ShadowCache)
		{
			Component->WorldPositionOffsetDisableDistance = WindDistance;
			Component->ShadowCacheInvalidationBehavior = ShadowCache;
			Component->MarkRenderStateDirty();
		}
	}
}
