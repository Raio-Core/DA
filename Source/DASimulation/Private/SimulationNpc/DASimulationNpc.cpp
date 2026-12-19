// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DASimulationNpc.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DANpcArchetype.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulation.h"
#include "DASimulationSettings.h"
#include "DAPlayerState.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Net/UnrealNetwork.h"
#include "SimulationNpc/DANpcLooks.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "DANpcArchetypePresets.h"
#include "Zones/DAZoneRiskSubsystem.h"

FDAOnNpcTalkNative ADASimulationNpc::OnTalkNative;

ADASimulationNpc::ADASimulationNpc()
{
	bReplicates = true;
	SetNetUpdateFrequency(10.f);
	SetMinNetUpdateFrequency(5.f);

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	// Same proportions as the template characters, so mannequin-sized meshes stand on the floor facing forward.
	// A Blueprint subclass can move these for a pack whose meshes are built differently.
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
	// Far-off bodies skip bone updates when nobody can see them.
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	// A plain AI controller walks the body on errands (server only). Without one it still falls and stands.
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);

	AbilitySystemComponent = CreateDefaultSubobject<UDAAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// No owning client, so the owner-only detail of Mixed would never be sent anywhere.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	AttributeSet = CreateDefaultSubobject<UDAAttributeSet>(TEXT("AttributeSet"));
}

void ADASimulationNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADASimulationNpc, NpcId);
	DOREPLIFETIME(ADASimulationNpc, HomeRegion);
	DOREPLIFETIME(ADASimulationNpc, Title);
	DOREPLIFETIME(ADASimulationNpc, Archetype);
	DOREPLIFETIME(ADASimulationNpc, LookFaction);
	DOREPLIFETIME(ADASimulationNpc, LookRole);
	DOREPLIFETIME(ADASimulationNpc, LookSex);
	DOREPLIFETIME(ADASimulationNpc, bCanTalk);
	DOREPLIFETIME(ADASimulationNpc, Errand);
	DOREPLIFETIME(ADASimulationNpc, bDead);
}

UAbilitySystemComponent* ADASimulationNpc::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ADASimulationNpc::InitFromRecord(const FDANpcRecord& Record, const UDANpcArchetype* InArchetype, const FText& InTitle)
{
	NpcId = Record.Id;
	HomeRegion = Record.HomeRegion;
	HomeLocation = Record.HomeLocation;
	LookFaction = Record.FactionId;
	// Preset archetypes look up by trade (Smith); asset archetypes by their own name.
	const FName PresetRole = DANpcArchetypePresets::GetRole(Record.ArchetypeId);
	LookRole = PresetRole.IsNone() ? Record.ArchetypeId : PresetRole;
	LookSex = Record.Sex;
	Archetype = InArchetype;
	Title = InTitle;
}

void ADASimulationNpc::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	ApplyVisuals();
	if (HasAuthority())
	{
		if (Archetype && Archetype->DefaultAttributesEffect)
		{
			AbilitySystemComponent->ApplyDefaultAttributes(Archetype->DefaultAttributesEffect);
		}
		AttributeSet->OnOutOfHealth.AddUObject(this, &ADASimulationNpc::HandleOutOfHealth);
	}
}

void ADASimulationNpc::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AttributeSet->OnOutOfHealth.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

void ADASimulationNpc::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || bDead || !NpcId.IsValid())
	{
		return;
	}
	// The NPC can die in the simulation (hunger, old age) while this body stands here.
	const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	const FDANpcRecord* Record = Sim ? Sim->GetSimulation().FindNpc(NpcId) : nullptr;
	if (!Record || !Record->IsAlive())
	{
		BeginDeath();
		return;
	}
	SecondsSinceErrandCheck += DeltaSeconds;
	if (SecondsSinceErrandCheck >= ErrandCheckInterval)
	{
		SecondsSinceErrandCheck = 0.f;
		UpdateErrand(*Record);
	}
}

void ADASimulationNpc::UpdateErrand(const FDANpcRecord& Record)
{
	const double Now = GetWorld()->GetTimeSeconds();

	// The simulation moves NextTradeSimTime on each time the NPC visits its region's market.
	if (LastNextTradeSimTime >= 0.0 && Record.NextTradeSimTime > LastNextTradeSimTime)
	{
		MarketUntil = Now + MarketVisitSeconds;
	}
	LastNextTradeSimTime = Record.NextTradeSimTime;

	const EDANpcBodyErrand Wanted = FDANpcBodyErrands::Choose(Record.Action, Now < MarketUntil);
	if (Wanted != Errand)
	{
		SetErrand(Wanted);
		WanderCount = 0;
		ErrandSpot = PickErrandSpot();
		bArrived = false;
		MoveRetries = 0;
		WalkToErrandSpot();
		return;
	}

	if (!bArrived && FVector::DistSquared2D(GetActorLocation(), ErrandSpot) <= FMath::Square(ArriveRadius))
	{
		bArrived = true;
		PauseUntil = Now + FMath::FRandRange(WanderPauseMin, FMath::Max(WanderPauseMin, WanderPauseMax));
	}

	if (bArrived)
	{
		// Strollers move on after a pause; everyone else stays put until the simulation changes what they do.
		if (Errand == EDANpcBodyErrand::Wander && Now >= PauseUntil)
		{
			ErrandSpot = PickErrandSpot();
			bArrived = false;
			MoveRetries = 0;
			WalkToErrandSpot();
		}
		return;
	}

	// Still on the way. If the walk stopped short (blocked, lost its path), try again a few times, then give up here.
	const AAIController* AI = Cast<AAIController>(GetController());
	if (AI && AI->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		if (MoveRetries < MaxMoveRetries)
		{
			++MoveRetries;
			WalkToErrandSpot();
		}
		else
		{
			bArrived = true;
			PauseUntil = Now + WanderPauseMax;
		}
	}
}

FVector ADASimulationNpc::PickErrandSpot()
{
	const UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this);
	if (!Bodies)
	{
		return HomeLocation;
	}
	const FDANpcRegionPlaces Places = Bodies->GetRegionPlaces(HomeRegion, HomeLocation);
	const uint64 Seed = static_cast<uint64>(NpcId.Value);
	FVector Spot = HomeLocation;
	switch (Errand)
	{
	case EDANpcBodyErrand::Work:
		// The same spot every shift, so each worker has "their" place in the yard.
		Spot = FDANpcBodyErrands::PointInDisc(Places.WorkCentre, Places.WorkRadius, Seed, 1);
		break;
	case EDANpcBodyErrand::Market:
		Spot = FDANpcBodyErrands::PointInDisc(Places.MarketCentre, Places.MarketRadius, Seed, 1000 + static_cast<uint64>(++WanderCount));
		break;
	case EDANpcBodyErrand::Wander:
		Spot = FDANpcBodyErrands::PointInDisc(Places.WanderCentre, Places.WanderRadius, Seed,
			2000 + static_cast<uint64>(++WanderCount) + static_cast<uint64>(GetWorld()->GetTimeSeconds()));
		break;
	case EDANpcBodyErrand::Home:
	default:
		break;
	}
	return Bodies->FindGroundPoint(Spot);
}

void ADASimulationNpc::WalkToErrandSpot()
{
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return;
	}
	const float Acceptance = ArriveRadius * 0.5f;
	EPathFollowingRequestResult::Type Result = EPathFollowingRequestResult::Failed;
	if (bUseNavMesh)
	{
		Result = AI->MoveToLocation(ErrandSpot, Acceptance, false, /*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true,
			/*bCanStrafe*/ false, nullptr, /*bAllowPartialPath*/ true);
	}
	if (Result == EPathFollowingRequestResult::Failed)
	{
		// No nav mesh here (or no path): walk straight at it over the terrain.
		Result = AI->MoveToLocation(ErrandSpot, Acceptance, false, /*bUsePathfinding*/ false, /*bProjectDestinationToNavigation*/ false,
			/*bCanStrafe*/ false, nullptr, true);
	}
	if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
	{
		bArrived = true;
	}
}

void ADASimulationNpc::SetErrand(EDANpcBodyErrand NewErrand)
{
	const EDANpcBodyErrand Old = Errand;
	Errand = NewErrand;
	OnRep_Errand(Old);
}

void ADASimulationNpc::OnRep_Errand(EDANpcBodyErrand OldErrand)
{
	OnErrandChanged(Errand, OldErrand);
}

void ADASimulationNpc::HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken)
{
	if (bDead)
	{
		return;
	}
	// The record dies too, for good, and the neighbours remember who did it.
	if (UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this))
	{
		const ADAPlayerState* Killer = UDAZoneRiskSubsystem::ResolvePlayerState(DamageInstigator);
		Sim->KillNpcBy(NpcId, Sim->GetPlayerPerson(Killer), GetActorLocation());
	}
	BeginDeath();
}

void ADASimulationNpc::BeginDeath()
{
	bDead = true;
	OnRep_Dead();
	SetLifeSpan(DeathLingerSeconds);
}

void ADASimulationNpc::OnRep_Dead()
{
	if (!bDead)
	{
		return;
	}
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	// The body stops blocking but keeps its floor: movement is off, so it stays where it fell.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OnDeathCosmetic();
}

void ADASimulationNpc::OnRep_Archetype()
{
	ApplyVisuals();
}

void ADASimulationNpc::ApplyVisuals()
{
	// The archetype asset's own look wins. Everyone else (every code preset; on clients the archetype is null for those
	// anyway) gets a look from the NPC looks data by faction, trade and sex, picked from the replicated ID: the same
	// look on the server and every client.
	FDANpcResolvedLook Look;
	if (Archetype && !Archetype->Mesh.IsNull())
	{
		Look.Mesh = Archetype->Mesh;
		Look.AnimClass = Archetype->AnimClass;
	}
	else
	{
		Look = FDANpcLooks::Resolve(FDANpcLooks::GetRules(), GetDefault<UDASimulationSettings>()->DefaultBodyLooks,
			NpcId.Value, LookFaction, LookRole, LookSex);
	}
	if (USkeletalMesh* MeshAsset = Look.Mesh.LoadSynchronous())
	{
		GetMesh()->SetSkeletalMesh(MeshAsset);
	}
	if (UClass* AnimClass = Look.AnimClass.LoadSynchronous())
	{
		GetMesh()->SetAnimInstanceClass(AnimClass);
	}

	for (USkeletalMeshComponent* Old : OutfitComponents)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	OutfitComponents.Reset();
	for (const TSoftObjectPtr<USkeletalMesh>& PieceRef : Look.Outfit)
	{
		USkeletalMesh* Piece = PieceRef.LoadSynchronous();
		if (!Piece)
		{
			UE_LOG(LogDASimulation, Warning, TEXT("NPC body %s: outfit piece %s did not load."), *GetName(), *PieceRef.ToString());
			continue;
		}
		USkeletalMeshComponent* Worn = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
		Worn->SetupAttachment(GetMesh());
		Worn->SetSkeletalMesh(Piece);
		Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Worn->SetLeaderPoseComponent(GetMesh());
		Worn->VisibilityBasedAnimTickOption = GetMesh()->VisibilityBasedAnimTickOption;
		Worn->RegisterComponent();
		OutfitComponents.Add(Worn);
	}
}

float ADASimulationNpc::GetHealthFraction() const
{
	const float MaxHealth = AttributeSet->GetMaxHealth();
	return MaxHealth > 0.f ? AttributeSet->GetHealth() / MaxHealth : 0.f;
}

FText ADASimulationNpc::GetInteractionPrompt(const APawn* Interactor) const
{
	if (!bCanTalk || bDead || Title.IsEmpty())
	{
		return FText::GetEmpty();
	}
	return FText::Format(NSLOCTEXT("DASimulation", "NpcTalkPrompt", "Talk to {0}"), Title);
}

void ADASimulationNpc::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADASimulationNpc::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	if (!bCanTalk || bDead)
	{
		return EDAInteractResult::NotAvailable;
	}
	OnTalkNative.Broadcast(Player, NpcId);
	return EDAInteractResult::Ok;
}
