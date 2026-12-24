// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DASimulationNpc.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Animation/DASmoothBodies.h"
#include "Components/CapsuleComponent.h"
#include "Character/DAPeopleLooks.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DANpcArchetype.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulation.h"
#include "DASimulationSettings.h"
#include "DAPlayerState.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Net/UnrealNetwork.h"
#include "SimulationNpc/DANpcAttentionComponent.h"
#include "SimulationNpc/DANpcActivities.h"
#include "SimulationNpc/DANpcLooks.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "DANpcArchetypePresets.h"
#include "Zones/DAZoneRiskSubsystem.h"

FDAOnNpcTalkNative ADASimulationNpc::OnTalkNative;
FDAOnNpcMurderedNative ADASimulationNpc::OnMurderedNative;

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

	// Glances at players (client side) and greets them (chosen on the server).
	Attention = CreateDefaultSubobject<UDANpcAttentionComponent>(TEXT("Attention"));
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
	DOREPLIFETIME(ADASimulationNpc, bKeepsShop);
	DOREPLIFETIME(ADASimulationNpc, EscortedBy);
	DOREPLIFETIME(ADASimulationNpc, Errand);
	DOREPLIFETIME(ADASimulationNpc, bAtSpot);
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
	bKeepsShop = InArchetype && InArchetype->Shop.bKeepsShop;
}

void ADASimulationNpc::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	NearTickInterval = PrimaryActorTick.TickInterval;
	// Spread distance checks so bodies spawned together don't all check on the same frame.
	SecondsSinceDistanceCheck = FMath::FRand() * DistanceCheckInterval;
	ApplyVisuals();
	// Everyone else sees this body through replicated movement: glide between updates instead of stepping.
	FDASmoothBodies::SmoothReplicatedMovement(*GetCharacterMovement(), GetDefault<UDASimulationSettings>()->BodyPerformance.NetUpdateFrequency);
	if (HasAuthority())
	{
		const FDANpcBodyPerformance& Perf = GetDefault<UDASimulationSettings>()->BodyPerformance;
		SetNetUpdateFrequency(Perf.NetUpdateFrequency);
		SetMinNetUpdateFrequency(FMath::Min(5.f, Perf.NetUpdateFrequency));
		SetNetCullDistanceSquared(FMath::Square(Perf.NetCullDistance));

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
	if (bDead)
	{
		return;
	}
	SecondsSinceDistanceCheck += DeltaSeconds;
	if (SecondsSinceDistanceCheck >= DistanceCheckInterval)
	{
		SecondsSinceDistanceCheck = 0.f;
		UpdateTickRate();
	}
	if (!HasAuthority() || !NpcId.IsValid())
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
	if (bEscorted || GetWorld()->GetTimeSeconds() < ErrandsHeldUntil)
	{
		return; // The escort leads (or the visitor stands at the door); errands wait until it ends.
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

EDANpcBodyErrand Wanted = FDANpcBodyErrands::Choose(Record.Action, Record.Activity, Now < MarketUntil);
	const UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this);
	if (const FDANpcGathering* Call = Bodies ? Bodies->FindGathering(HomeRegion) : nullptr)
	{
		Wanted = FDANpcBodyErrands::AnswerCall(Wanted, *Call, static_cast<uint64>(NpcId.Value));
	}
	if (Wanted != Errand || bResumeErrand)
	{
		bResumeErrand = false;
		// Leave the old spot first, so the new errand's work loop never starts on the way there.
		SetArrived(false);
		SetErrand(Wanted);
		WanderCount = 0;
		ErrandSpot = PickErrandSpot();
		MoveRetries = 0;
		WalkToErrandSpot();
		return;
	}

	if (!bArrived && FVector::DistSquared2D(GetActorLocation(), ErrandSpot) <= FMath::Square(ArriveRadius))
	{
		SetArrived(true);
		PauseUntil = Now + FMath::FRandRange(WanderPauseMin, FMath::Max(WanderPauseMin, WanderPauseMax));
	}

	if (bArrived)
	{
		// Strollers move on after a pause; everyone else stays put until the simulation changes what they do.
		if (Errand == EDANpcBodyErrand::Wander && Now >= PauseUntil)
		{
			ErrandSpot = PickErrandSpot();
			SetArrived(false);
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
			SetArrived(true);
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
	case EDANpcBodyErrand::Tavern:
	case EDANpcBodyErrand::Pray:
	case EDANpcBodyErrand::Festival:
	{
		FVector Centre = HomeLocation;
		float GatherRadius = 0.f;
		Places.GetGathering(Errand, Centre, GatherRadius);
		Spot = FDANpcBodyErrands::PointInDisc(Centre, GatherRadius, Seed, 1000 + static_cast<uint64>(++WanderCount));
		break;
	}
	case EDANpcBodyErrand::Wander:
		Spot = FDANpcBodyErrands::PointInDisc(Places.WanderCentre, Places.WanderRadius, Seed,
			2000 + static_cast<uint64>(++WanderCount) + static_cast<uint64>(GetWorld()->GetTimeSeconds()));
		break;
	case EDANpcBodyErrand::Gather:
		if (const FDANpcGathering* Call = Bodies->FindGathering(HomeRegion))
		{
			GatherCentre = Call->Centre;
			Spot = FDANpcBodyErrands::PointInRing(Call->Centre, Call->InnerRadius, Call->OuterRadius, Seed, 4000 + static_cast<uint64>(Call->Serial));
		}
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
		SetArrived(true);
	}
}

void ADASimulationNpc::SetEscortedBy(APlayerState* Leader)
{
	if (!HasAuthority() || bDead)
	{
		return;
	}
	const bool bWasEscorted = bEscorted;
	EscortedBy = Leader;
	bEscorted = Leader != nullptr;
	if (bEscorted == bWasEscorted)
	{
		return;
	}
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	if (bEscorted)
	{
		SetArrived(false); // Put the work down before setting off.
		EscortTarget = GetActorLocation();
	}
	else
	{
		GetCharacterMovement()->MaxWalkSpeed = WalkSpeed * GaitSpeedScale;
		bResumeErrand = true;
		SecondsSinceErrandCheck = ErrandCheckInterval; // Pick the errand up on the next tick.
	}
}

void ADASimulationNpc::EscortWalkTo(const FVector& Target, float Speed)
{
	if (!HasAuthority() || bDead || !bEscorted)
	{
		return;
	}
	GetCharacterMovement()->MaxWalkSpeed = FMath::Max(50.f, Speed);
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return;
	}
	// Asking again every step would restart the path each time: only when the target has moved on or the last walk ended.
	const bool bWalking = AI->GetMoveStatus() != EPathFollowingStatus::Idle;
	if (bWalking && FVector::DistSquared2D(Target, EscortTarget) < FMath::Square(50.0))
	{
		return;
	}
	EscortTarget = Target;
	const float Acceptance = 50.f;
	EPathFollowingRequestResult::Type Result = EPathFollowingRequestResult::Failed;
	if (bUseNavMesh)
	{
		Result = AI->MoveToLocation(Target, Acceptance, false, /*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true,
			/*bCanStrafe*/ false, nullptr, /*bAllowPartialPath*/ true);
	}
	if (Result == EPathFollowingRequestResult::Failed)
	{
		// No nav mesh here: the target is a point on the player's own path, so a straight walk follows them round walls.
		AI->MoveToLocation(Target, Acceptance, false, /*bUsePathfinding*/ false, /*bProjectDestinationToNavigation*/ false,
			/*bCanStrafe*/ false, nullptr, true);
	}
}

void ADASimulationNpc::HoldErrands(float Seconds)
{
	if (HasAuthority())
	{
		ErrandsHeldUntil = GetWorld()->GetTimeSeconds() + FMath::Max(0.f, Seconds);
	}
}

void ADASimulationNpc::RefreshHome(const FDANpcRecord& Record)
{
	if (HasAuthority() && Record.Id == NpcId)
	{
		HomeRegion = Record.HomeRegion;
		HomeLocation = Record.HomeLocation;
	}
}

void ADASimulationNpc::EscortStand()
{
	if (!HasAuthority() || !bEscorted)
	{
		return;
	}
	AAIController* AI = Cast<AAIController>(GetController());
	if (AI && AI->GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		AI->StopMovement();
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
	UpdateActivity();
}

void ADASimulationNpc::SetArrived(bool bInArrived)
{
	bArrived = bInArrived;
	if (bInArrived && HasAuthority())
	{
		// People who gather face the middle of it.
		if (const UDASimulationNpcProxySubsystem* Bodies = UDASimulationNpcProxySubsystem::Get(this))
		{
			const FDANpcRegionPlaces Places = Bodies->GetRegionPlaces(HomeRegion, HomeLocation);
			FVector Centre = FVector::ZeroVector;
			float GatherRadius = 0.f;
			const bool bGathering = Places.GetGathering(Errand, Centre, GatherRadius);
			const FVector ToCentre = Centre - GetActorLocation();
			if (bGathering && ToCentre.SizeSquared2D() > 1.f)
			{
				SetActorRotation(FRotator(0.f, ToCentre.Rotation().Yaw, 0.f));
			}
		}
	}
	if (bInArrived && HasAuthority() && Errand == EDANpcBodyErrand::Gather)
	{
		// Everyone who came looks at what called them.
		SetActorRotation(FRotator(0.f, (GatherCentre - GetActorLocation()).Rotation().Yaw, 0.f));
	}
	if (bAtSpot != bInArrived)
	{
		bAtSpot = bInArrived;
		OnRep_AtSpot();
	}
}

void ADASimulationNpc::OnRep_AtSpot()
{
	UpdateActivity();
}

void ADASimulationNpc::UpdateActivity(bool bForce)
{
	const FDANpcActivity* Activity = (bPlayActivities && bAtSpot && !bDead)
		? FDANpcActivities::Resolve(FDANpcActivities::Get(), NpcId.Value, Errand, LookRole)
		: nullptr;
	if (!bForce && Activity == CurrentActivity && (Activity != nullptr) == bActivityShown)
	{
		return;
	}
	CurrentActivity = Activity;
	const bool bWasShown = bActivityShown;
	bActivityShown = Activity != nullptr;

	// A dedicated server draws nothing: only the state above matters there (for Blueprints asking IsAtErrandSpot).
	if (GetNetMode() != NM_DedicatedServer)
	{
		USkeletalMeshComponent* Body = GetMesh();
		ActivityClips.Reset();
		TArray<UAnimSequenceBase*> Clips;
		if (Activity)
		{
			for (const TSoftObjectPtr<UAnimSequenceBase>& Ref : Activity->Clips)
			{
				UAnimSequenceBase* Clip = Ref.LoadSynchronous();
				// Clips on another skeleton play only once it is marked compatible in the editor; until then, skip them.
				if (Clip && FDASmoothBodies::CanPlayOn(Clip, Body->GetSkeletalMeshAsset()))
				{
					Clips.Add(Clip);
					ActivityClips.Add(Clip);
				}
				else if (!Clip && !Ref.IsNull())
				{
					UE_LOG(LogDASimulation, Verbose, TEXT("NPC body %s: activity clip %s did not load."), *GetName(), *Ref.ToString());
				}
			}
		}
		UDALocomotionAnimInstance* Anim = Cast<UDALocomotionAnimInstance>(Body->GetAnimInstance());
		if (Anim)
		{
			Anim->SetStandingClips(Clips);
		}

		// The prop shows only while the work loop really plays: a tool in a hand that isn't swinging it looks wrong.
		const bool bLoopPlays = Anim && Clips.Num() > 0;
		UStaticMesh* PropMesh = (Activity && bLoopPlays && !Activity->Prop.IsNull()) ? Activity->Prop.LoadSynchronous() : nullptr;
		if (PropMesh)
		{
			if (!WorkProp)
			{
				WorkProp = NewObject<UStaticMeshComponent>(this, TEXT("WorkProp"), RF_Transient);
				WorkProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				WorkProp->SetGenerateOverlapEvents(false);
				WorkProp->SetCanEverAffectNavigation(false);
				const FDANpcBodyPerformance& Perf = GetDefault<UDASimulationSettings>()->BodyPerformance;
				WorkProp->SetCastShadow(Perf.bOutfitsCastShadows);
				const float DrawDistance = Perf.OutfitDrawDistance > 0.f ? Perf.OutfitDrawDistance : Perf.BodyDrawDistance;
				if (DrawDistance > 0.f)
				{
					WorkProp->SetCachedMaxDrawDistance(DrawDistance);
				}
				WorkProp->RegisterComponent();
			}
			WorkProp->SetStaticMesh(PropMesh);
			WorkProp->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Activity->Socket);
			WorkProp->SetRelativeTransform(Activity->PropTransform);
			WorkProp->SetVisibility(true);
		}
		else if (WorkProp)
		{
			WorkProp->SetVisibility(false);
		}
	}

	if (bWasShown != bActivityShown)
	{
		OnActivityChanged(bActivityShown);
	}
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
		if (Sim->KillNpcBy(NpcId, Sim->GetPlayerPerson(Killer), GetActorLocation()) && Killer)
		{
			OnMurderedNative.Broadcast(*Killer, NpcId, GetActorLocation());
		}
	}
	BeginDeath();
}

void ADASimulationNpc::BeginDeath()
{
	bEscorted = false;
	EscortedBy = nullptr;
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
	// Drop the work loop and the tool.
	UpdateActivity();
	OnDeathCosmetic();
}

void ADASimulationNpc::OnRep_Archetype()
{
	ApplyVisuals();
}

void ADASimulationNpc::ApplyVisuals()
{
	const UDASimulationSettings* Settings = GetDefault<UDASimulationSettings>();
	USkeletalMeshComponent* Body = GetMesh();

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
		Look = FDANpcLooks::Resolve(FDANpcLooks::GetRules(), Settings->DefaultBodyLooks, NpcId.Value, LookFaction, LookRole, LookSex);
	}

	USkeletalMesh* MeshAsset = Look.Mesh.LoadSynchronous();
	if (!MeshAsset && !Look.Mesh.IsNull())
	{
		// The pack is not in this copy of the project (it is never committed): show a default body, unclothed, since
		// the pack's clothes only fit the pack's body.
		UE_LOG(LogDASimulation, Warning, TEXT("NPC body %s: mesh %s did not load; using a default body."), *GetName(), *Look.Mesh.ToString());
		Look = FDANpcLooks::DefaultBody(Settings->DefaultBodyLooks, NpcId.Value, LookSex);
		MeshAsset = Look.Mesh.LoadSynchronous();
	}
	if (MeshAsset)
	{
		Body->SetSkeletalMesh(MeshAsset);
		FDAPeopleLooks::DressBody(*Body, static_cast<uint32>(NpcId.Value));
	}
	if (Look.bSetMeshPlacement)
	{
		Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Look.MeshHeight), FRotator(0.f, Look.MeshYaw, 0.f));
	}

	// Gait: pace, cadence, posture and maybe its own clips, picked per NPC (same on every machine). The pace matters on
	// the server, which moves the body.
	const FDANpcResolvedGait Gait = FDANpcLooks::ResolveGait(FDANpcLooks::GetGaits(), NpcId.Value, LookSex);
	GaitSpeedScale = Gait.SpeedScale;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed * GaitSpeedScale;

	// Animation: a Blueprint if the look has one, else clips blended from C++ (UDALocomotionAnimInstance).
	LocomotionClips.Reset();
	if (UClass* AnimClass = Look.AnimClass.LoadSynchronous())
	{
		Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Body->SetAnimInstanceClass(AnimClass);
	}
	else if (GetNetMode() != NM_DedicatedServer) // A dedicated server draws nothing, so it never needs the clips.
	{
		const USkeletalMesh* PlayedOn = Body->GetSkeletalMeshAsset();
		// A gait's own clip wins when it can play on this body; otherwise the body's own.
		auto Pick = [PlayedOn](const TSoftObjectPtr<UAnimSequenceBase>& GaitClip, const TSoftObjectPtr<UAnimSequenceBase>& BodyClip, bool& bFromGait) -> UAnimSequenceBase*
		{
			bFromGait = false;
			if (UAnimSequenceBase* Clip = GaitClip.IsNull() ? nullptr : GaitClip.LoadSynchronous())
			{
				if (FDASmoothBodies::CanPlayOn(Clip, PlayedOn))
				{
					bFromGait = true;
					return Clip;
				}
			}
			return BodyClip.LoadSynchronous();
		};
		static const TSoftObjectPtr<UAnimSequenceBase> NoClip;
		const FDANpcGait* G = Gait.Gait;
		FDALocomotionSet Set;
		bool bGaitWalk = false;
		bool bGaitRun = false;
		Set.Walk = Pick(G ? G->WalkAnim : NoClip, Look.WalkAnim, bGaitWalk);
		Set.Run = Pick(G ? G->RunAnim : NoClip, Look.RunAnim, bGaitRun);
		Set.WalkSpeed = (bGaitWalk && G->WalkAnimSpeed > 0.f) ? G->WalkAnimSpeed : Look.WalkAnimSpeed;
		Set.RunSpeed = (bGaitRun && G->RunAnimSpeed > 0.f) ? G->RunAnimSpeed : Look.RunAnimSpeed;
		if (G)
		{
			for (const TSoftObjectPtr<UAnimSequenceBase>& Idle : G->IdleAnims)
			{
				UAnimSequenceBase* Clip = Idle.LoadSynchronous();
				if (Clip && FDASmoothBodies::CanPlayOn(Clip, PlayedOn))
				{
					Set.Idles.Add(Clip);
				}
			}
			Set.Posture = G->Posture;
		}
		if (Set.Idles.Num() == 0)
		{
			if (UAnimSequenceBase* Idle = Look.IdleAnim.LoadSynchronous())
			{
				Set.Idles.Add(Idle);
			}
		}
		Set.CadenceScale = Gait.CadenceScale;
		if (Set.Idles.Num() > 0 || Set.Walk)
		{
			LocomotionClips.Append(Set.Idles);
			LocomotionClips.Add(Set.Walk);
			LocomotionClips.Add(Set.Run);
			Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			Body->SetAnimInstanceClass(UDALocomotionAnimInstance::StaticClass());
			if (UDALocomotionAnimInstance* Anim = Cast<UDALocomotionAnimInstance>(Body->GetAnimInstance()))
			{
				Anim->BlendTime = AnimBlendTime;
				Anim->SpeedSmoothing = AnimSpeedSmoothing;
				Anim->IdleSpeedThreshold = IdleSpeedThreshold;
				Anim->MinPlayRate = MinAnimPlayRate;
				Anim->MaxPlayRate = MaxAnimPlayRate;
				Anim->SetLocomotion(Set, static_cast<uint32>(NpcId.Value));
			}
		}
	}
	ApplyPerformance(*Body, false);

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
		Worn->SetupAttachment(Body);
		Worn->SetSkeletalMesh(Piece);
		Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// Follows the body's pose and bounds: no animation or bounds work of its own.
		Worn->SetLeaderPoseComponent(Body);
		Worn->bUseBoundsFromLeaderPoseComponent = true;
		ApplyPerformance(*Worn, true);
		Worn->RegisterComponent();
		OutfitComponents.Add(Worn);
	}

	// The animation may have been rebuilt: put the work loop (if any) back on it.
	UpdateActivity(/*bForce*/ true);
}

void ADASimulationNpc::ApplyPerformance(USkeletalMeshComponent& Component, bool bOutfit) const
{
	const FDANpcBodyPerformance& Perf = GetDefault<UDASimulationSettings>()->BodyPerformance;
	const float DrawDistance = (bOutfit && Perf.OutfitDrawDistance > 0.f) ? Perf.OutfitDrawDistance : Perf.BodyDrawDistance;
	// Clothes follow the body's pose (leader pose), so URO on them would do nothing; the body's is interpolated.
	FDASmoothBodies::ApplyMeshPerformance(Component, Perf.bUpdateRateOptimizations && !bOutfit, Perf.bOnlyAnimateWhenSeen,
		DrawDistance, Perf.MinLOD, bOutfit ? Perf.bOutfitsCastShadows : Perf.bBodiesCastShadows, Perf.bFixedBounds);
	Component.bDisableClothSimulation = !Perf.bClothSimulation;
	if (!Perf.bClothSimulation && Component.IsRegistered())
	{
		Component.SuspendClothingSimulation();
	}
}

void ADASimulationNpc::UpdateTickRate()
{
	const FDANpcBodyPerformance& Perf = GetDefault<UDASimulationSettings>()->BodyPerformance;
	bool bNowFar = false;
	if (Perf.FarDistance > 0.f && Perf.FarTickInterval > NearTickInterval)
	{
		// The server knows every player; a client only its own, which is the one that matters for its screen.
		double NearestSq = TNumericLimits<double>::Max();
		bool bAnyPlayer = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (Pawn)
			{
				bAnyPlayer = true;
				NearestSq = FMath::Min(NearestSq, FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()));
			}
		}
		bNowFar = bAnyPlayer && NearestSq > FMath::Square(static_cast<double>(Perf.FarDistance));
	}
	if (bNowFar == bFar)
	{
		return;
	}
	bFar = bNowFar;
	SetActorTickInterval(bFar ? Perf.FarTickInterval : NearTickInterval);
	// Movement itself is only throttled if asked: a body that moves in steps on the server reaches everyone in steps.
	if (HasAuthority() && Perf.bThrottleFarMovement)
	{
		GetCharacterMovement()->SetComponentTickInterval(bFar ? Perf.FarTickInterval : 0.f);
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
	if (bKeepsShop)
	{
		return FText::Format(NSLOCTEXT("DASimulation", "NpcTradePrompt", "Talk and trade with {0}"), Title);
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
	// A villager who believes this player is a killer won't talk or trade with them.
	if (UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this); Sim && Sim->IsSimulationRunning())
	{
		const FDANpcRecord* Record = Sim->GetSimulation().FindNpc(NpcId);
		const FDANpcGreetingTuning& Tuning = GetDefault<UDASimulationSettings>()->Greetings;
		if (Record && FDANpcGreetingRules::RefusesToTalk(FDANpcGreetingRules::OpinionOf(*Record, Sim->GetPlayerPerson(&Player), Tuning), Tuning))
		{
			if (UDAInteractionComponent* Interaction = Player.FindComponentByClass<UDAInteractionComponent>())
			{
				Interaction->ServerNotify(FDANpcGreetingRules::GetLine(EDANpcGreeting::Shunning, 0), true);
			}
			return EDAInteractResult::NotAvailable;
		}
	}
	OnTalkNative.Broadcast(Player, NpcId);
	return EDAInteractResult::Ok;
}

EDAInteractResult ADASimulationNpc::ServerSteal(ADAPlayerState& Player, APawn& Pawn)
{
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (bDead || !Sim)
	{
		return EDAInteractResult::NotAvailable;
	}
	// What this body sees, measured here on the server: who stands where, how fast, and who else is about.
	const FDAPickpocketRules& Rules = GetDefault<UDASimulationSettings>()->Justice.Pickpocket;
	FDAPickpocketScene Scene;
	Scene.MarkLocation = GetActorLocation();
	Scene.MarkForward = GetActorForwardVector();
	Scene.MarkSpeed = static_cast<float>(GetVelocity().Size2D());
	Scene.ThiefLocation = Pawn.GetActorLocation();
	Scene.ThiefSpeed = static_cast<float>(Pawn.GetVelocity().Size2D());
	if (const ACharacter* Thief = Cast<ACharacter>(&Pawn))
	{
		Scene.bThiefCrouched = Thief->bIsCrouched;
	}
	const double CrowdRadiusSq = FMath::Square(static_cast<double>(Rules.CrowdRadius));
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			const APawn* Other = *It;
			if (Other == this || Other == &Pawn || FVector::DistSquared(Other->GetActorLocation(), Scene.MarkLocation) > CrowdRadiusSq)
			{
				continue;
			}
			if (const ADASimulationNpc* Villager = Cast<ADASimulationNpc>(Other))
			{
				if (Villager->IsDead())
				{
					continue;
				}
				const UDANpcArchetype* Kind = Villager->GetArchetype();
				if (Kind && Kind->Vigilance >= Rules.WatcherVigilance)
				{
					++Scene.Watchers;
				}
			}
			++Scene.Bystanders;
		}
	}
	return Sim->TryPickpocket(Player, NpcId, Scene);
}
