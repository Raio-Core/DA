// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DAEnemyCharacter.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "AIController.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimMontage.h"
#include "Combat/DACombatFeedback.h"
#include "Combat/DACombatCues.h"
#include "Combat/DACombatHit.h"
#include "Combat/DACombatTuning.h"
#include "Components/CapsuleComponent.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAEncounters.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Dungeon/DADungeon.h"
#include "Economy/DAWalletComponent.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"
#include "Enemies/DAHerdSubsystem.h"
#include "Enemies/DASpawnRegionSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAWeaponTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Loot/DALootContainer.h"
#include "Misc/ScopeExit.h"
#include "Navigation/PathFollowingComponent.h"
#include "Sound/SoundBase.h"
#include "Net/UnrealNetwork.h"
#include "Parties/DAPartySubsystem.h"
#include "Performance/DAPerformanceSettings.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Weather/DAEnvironmentSenses.h"
#include "Wildlife/DACreatureBodyComponent.h"
#include "Wildlife/DAStandingAnimal.h"
#include "Zones/DAZoneRiskSubsystem.h"

#if !UE_BUILD_SHIPPING
#include "DrawDebugHelpers.h"
#endif

FDAEnemyKilledNative ADAEnemyCharacter::OnEnemyKilledNative;

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld CmdDAPerfReport(
	TEXT("da.Perf.Report"),
	TEXT("Logs how many enemies, wild animals and town animals are awake and asleep. Run it on the server; town animals also sleep on each client."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (const UDASpawnRegionSubsystem* Regions = UDASpawnRegionSubsystem::Get(World))
		{
			UE_LOG(LogDAEncounters, Display, TEXT("Enemy regions: %d of %d spawned"), Regions->NumSpawned(), Regions->NumRegions());
		}
		int32 Awake = 0;
		int32 Asleep = 0;
		for (TActorIterator<ADAEnemyCharacter> It(World); It; ++It)
		{
			++(It->IsAsleep() ? Asleep : Awake);
		}
		UE_LOG(LogDAEncounters, Display, TEXT("Enemies and animals: %d awake, %d asleep (da.Perf.Enabled %d)"),
			Awake, Asleep, FDAPerformanceRules::IsEnabled() ? 1 : 0);

		int32 TownAwake = 0;
		int32 TownAsleep = 0;
		for (TActorIterator<ADAStandingAnimal> It(World); It; ++It)
		{
			++(It->IsAsleep() ? TownAsleep : TownAwake);
		}
		UE_LOG(LogDAEncounters, Display, TEXT("Town animals: %d awake, %d asleep"), TownAwake, TownAsleep);
	}));
#endif

ADAEnemyCharacter::ADAEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	AbilitySystemComponent = CreateDefaultSubobject<UDAAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Enemies have no owning client, so the owner-only detail of Mixed would never be sent anywhere.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	AttributeSet = CreateDefaultSubobject<UDAAttributeSet>(TEXT("AttributeSet"));
	CreatureBody = CreateDefaultSubobject<UDACreatureBodyComponent>(TEXT("CreatureBody"));
	CombatCues = CreateDefaultSubobject<UDACombatCueComponent>(TEXT("CombatCues"));

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 360.f, 0.f);

	LootContainerClass = ADALootContainer::StaticClass();
}

UAbilitySystemComponent* ADAEnemyCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ADAEnemyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAEnemyCharacter, DefinitionId);
	DOREPLIFETIME(ADAEnemyCharacter, Region);
	DOREPLIFETIME(ADAEnemyCharacter, Telegraph);
	DOREPLIFETIME(ADAEnemyCharacter, bStaggered);
	DOREPLIFETIME(ADAEnemyCharacter, bEngaged);
	DOREPLIFETIME(ADAEnemyCharacter, bButchered);
	DOREPLIFETIME(ADAEnemyCharacter, LookSeed);
}

double ADAEnemyCharacter::GetServerNow() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

// ---- Setup ----

void ADAEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	AbilitySystemComponent->RegisterGameplayTagEvent(DAGameplayTags::State_Staggered, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &ADAEnemyCharacter::OnStaggerTagChanged);
	if (FDAPerformanceRules::IsEnabled())
	{
		// Every machine, before the look: movement smoothing on clients is timed from the update frequency.
		const FDAEnemyPerformance& Perf = GetDefault<UDAPerformanceSettings>()->Enemies;
		SetNetUpdateFrequency(Perf.NetUpdateFrequency);
		SetMinNetUpdateFrequency(FMath::Min(Perf.MinNetUpdateFrequency, Perf.NetUpdateFrequency));
		SetNetCullDistanceSquared(FMath::Square(Perf.NetCullDistance));
	}
	ApplyCreatureLook();

	if (HasAuthority())
	{
		DamageHandle = UDAAttributeSet::OnAnyDamageTakenNative.AddUObject(this, &ADAEnemyCharacter::HandleDamageTaken);
		AttributeSet->OnOutOfHealth.AddUObject(this, &ADAEnemyCharacter::HandleOutOfHealth);
		AttributeSet->OnPostureBroken.AddUObject(this, &ADAEnemyCharacter::HandlePostureBroken);
		if (bInitialized)
		{
			ApplyStats();
			GetWorldTimerManager().SetTimer(ThinkTimer, this, &ADAEnemyCharacter::Think, ThinkIntervalSeconds, true,
				FMath::FRandRange(0.f, ThinkIntervalSeconds));
		}
	}
}

void ADAEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UDAHerdSubsystem* Herds = UDAHerdSubsystem::Get(this))
		{
			Herds->Unregister(this);
		}
		UDAAttributeSet::OnAnyDamageTakenNative.Remove(DamageHandle);
		AttributeSet->OnOutOfHealth.RemoveAll(this);
		AttributeSet->OnPostureBroken.RemoveAll(this);
		GetWorldTimerManager().ClearAllTimersForObject(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ADAEnemyCharacter::InitFromDefinition(const UDAEnemyDefinition* Definition, FName InRegion, const FVector& InHome, uint64 Seed)
{
	if (!HasAuthority() || !Definition)
	{
		return;
	}
	CachedDefinition = Definition;
	DefinitionId = Definition->GetFName();
	Region = InRegion;
	HomeLocation = InHome;
	SpawnSeed = Seed;
	LookSeed = static_cast<int32>(static_cast<uint32>(Seed ^ (Seed >> 32)));
	Random = FDADropRandom(Seed);
	AttackReadyAt.Init(-1.0e9, Definition->Attacks.Num());
	bInitialized = true;
	if (Definition->IsAnimal())
	{
		if (UDAHerdSubsystem* Herds = UDAHerdSubsystem::Get(this))
		{
			Herds->Register(this);
		}
	}

	if (HasActorBegunPlay())
	{
		ApplyCreatureLook();
		ApplyStats();
		GetWorldTimerManager().SetTimer(ThinkTimer, this, &ADAEnemyCharacter::Think, ThinkIntervalSeconds, true);
	}
}

void ADAEnemyCharacter::SetDungeon(const ADADungeon* InDungeon)
{
	Dungeon = InDungeon;
}

void ADAEnemyCharacter::ApplyStats()
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	if (!Definition)
	{
		return;
	}
	if (Definition->bOverrideHitMaterial)
	{
		CombatCues->SetBodyMaterial(Definition->HitMaterial);
	}
	else if (Definition->IsAnimal())
	{
		CombatCues->SetBodyMaterial(EDAImpactMaterial::Flesh); // A bear counts as Mail, but it doesn't clang.
	}
	// Init* sets base and current value directly. Max values first, so the starting Health is never clamped to an old max.
	AttributeSet->InitMaxHealth(Definition->MaxHealth);
	AttributeSet->InitHealth(Definition->MaxHealth);
	AttributeSet->InitMaxShield(0.f);
	AttributeSet->InitShield(0.f);
	AttributeSet->InitMaxPosture(Definition->MaxPosture);
	AttributeSet->InitPosture(Definition->MaxPosture);
	AbilitySystemComponent->SetParryStaggerScale(Definition->MaxPosture > 0.f ? Definition->ParryStaggerScale : 0.f);
	AbilitySystemComponent->SetBodySurface(Definition->BodySurface);
	AttributeSet->InitDamageReduction(Definition->DamageReduction);
	AttributeSet->InitCritChance(0.f);
	AttributeSet->InitCritDamage(0.f);
	GetCharacterMovement()->MaxWalkSpeed = Definition->ChaseSpeed;
	// Hide, coat or harness, and what it is by nature: decide how each damage type lands.
	AbilitySystemComponent->SetDamageResistances(Definition->GetTotalResistances());
	if (const FGameplayTag ArmourTag = FDAWeaponRules::ArmourClassTag(Definition->ArmourClass); ArmourTag.IsValid())
	{
		AbilitySystemComponent->SetLooseGameplayTagCount(ArmourTag, 1, EGameplayTagReplicationState::TagOnly);
	}
}

const UDAEnemyDefinition* ADAEnemyCharacter::GetDefinition() const
{
	if (!CachedDefinition && !DefinitionId.IsNone())
	{
		CachedDefinition = DAEnemyPresets::FindDefinition(DefinitionId);
	}
	return CachedDefinition;
}

void ADAEnemyCharacter::OnRep_DefinitionId()
{
	CachedDefinition = nullptr;
	ApplyCreatureLook();
}

void ADAEnemyCharacter::ApplyCreatureLook()
{
	if (CreatureBody && !DefinitionId.IsNone())
	{
		CreatureBody->ApplyLook(DefinitionId, static_cast<uint32>(LookSeed));
	}
}

bool ADAEnemyCharacter::IsDead() const
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
}

bool ADAEnemyCharacter::IsParryStaggered() const
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(DAGameplayTags::State_Staggered);
}

float ADAEnemyCharacter::GetHealthFraction() const
{
	const float Max = AttributeSet->GetMaxHealth();
	return Max > 0.f ? FMath::Clamp(AttributeSet->GetHealth() / Max, 0.f, 1.f) : 0.f;
}

// ---- Thinking (server) ----

bool ADAEnemyCharacter::IsLivePlayerPawn(const APawn* Pawn)
{
	if (!Pawn || !Pawn->GetPlayerState())
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	// Downed players are out of the fight: enemies turn to whoever is still standing.
	return ASC && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead) && !ASC->HasMatchingGameplayTag(DAGameplayTags::State_Downed);
}

bool ADAEnemyCharacter::IsWithinReach(const APawn& Pawn) const
{
	if (const ADADungeon* Ground = Dungeon.Get())
	{
		return Ground->IsInside(Pawn.GetActorLocation());
	}
	// Distances are measured flat, and a party's dungeon hangs in the sky right above its gate.
	constexpr double MaxHeight = 5000.0;
	return FMath::Abs(Pawn.GetActorLocation().Z - GetActorLocation().Z) <= MaxHeight;
}

bool ADAEnemyCharacter::IsWalledOff(const FVector& From, const FVector& To) const
{
	const UWorld* World = GetWorld();
	return World && Dungeon.IsValid()
		&& World->LineTraceTestByObjectType(From, To, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(DAEnemyWall), false, this));
}

APawn* ADAEnemyCharacter::FindTarget(const FVector& Origin, float MaxDistance) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const ADADungeon* Ground = Dungeon.Get();
	APawn* Best = nullptr;
	double BestDistance = MaxDistance;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (!IsLivePlayerPawn(Pawn) || !CanTargetPlayer(Pawn) || !IsWithinReach(*Pawn))
		{
			continue;
		}
		double Distance = FVector::Dist2D(Origin, Pawn->GetActorLocation());
		if (Ground && Distance <= BestDistance)
		{
			FDADungeonStep Way;
			if (!Ground->FindWay(Origin, Pawn->GetActorLocation(), Way))
			{
				continue;
			}
			Distance = Way.Length;
		}
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = Pawn;
		}
	}
	return Best;
}

void ADAEnemyCharacter::Think()
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	if (bDead || !bInitialized || !Definition || Definition->Attacks.IsEmpty())
	{
		return;
	}

	if (bAsleep)
	{
		if (WantsSleep())
		{
			return;
		}
		WakeUp();
	}

	// However this think ends.
	ON_SCOPE_EXIT { bEngaged = CurrentTarget.IsValid(); };

	OnThink();
	GetCharacterMovement()->MaxWalkSpeed = Definition->ChaseSpeed * GetSpeedMultiplier();

	// Enemies have no stamina timer, so posture recovers with their thinking.
	AbilitySystemComponent->StepPostureRegen(ThinkIntervalSeconds);

	if (WantsSleep())
	{
		FallAsleep();
		return;
	}

	if (bStaggered || IsBusy() || AbilitySystemComponent->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Attack))
	{
		StopMoving();
		return;
	}

	const double Now = GetServerNow();
	const FVector Self = GetActorLocation();

	if (ThinkAsAnimal(*Definition, Now))
	{
		return;
	}

	APawn* Target = CurrentTarget.Get();
	if (!IsLivePlayerPawn(Target) || !CanTargetPlayer(Target) || !IsWithinReach(*Target))
	{
		Target = nullptr;
	}
	if (!Target && Brain.GetState() != EDAEnemyBrainState::Returning)
	{
		APawn* Provoker = ProvokedBy.Get();
		// Fog, rain and snow let players slip by closer. Only noticing: once it has seen someone the usual radius holds.
		Target = IsLivePlayerPawn(Provoker) && CanTargetPlayer(Provoker) ? Provoker
			: FindTarget(Self, Definition->Aggro.AggroRadius * UDAEnvironmentSensesSubsystem::GetSenses(this, Self).Notice);
		Target = IsLivePlayerPawn(Provoker) && CanTargetPlayer(Provoker) && IsWithinReach(*Provoker) ? Provoker : FindTarget(Self, Definition->Aggro.AggroRadius);
	}

	FDAEnemyBrainInput Input;
	Input.Now = Now;
	Input.Self = Self;
	Input.Home = HomeLocation;
	Input.LastHurtTime = LastHurtTime;
	if (Target)
	{
		Input.bHasTarget = true;
		Input.Target = Target->GetActorLocation();

		if (!IsWalledOff(Self, Input.Target))
		{
			TArray<int32> Allowed;
			GetAllowedAttackIndices(Allowed);
			Input.StartableAttack = FDAEnemyAttackSelector::Pick(Definition->Attacks, Allowed, AttackReadyAt, Now,
				FVector::Dist2D(Self, Input.Target), LastAttackIndex, static_cast<uint32>(Random.Next()));
		}
	}

	const FDAEnemyBrainDecision Decision = Brain.Think(Definition->Aggro, Input);

	if (Decision.bDropTarget)
	{
		CurrentTarget.Reset();
		ProvokedBy.Reset();
		Target = nullptr;
	}
	else if (Decision.State == EDAEnemyBrainState::Chasing || Decision.State == EDAEnemyBrainState::Attacking)
	{
		CurrentTarget = Target;
	}

	if (Decision.bStartAttack && Target)
	{
		StartAttack(Decision.AttackIndex, Target);
	}
	else if (Decision.bMoveToTarget && Target)
	{
		float Closest = Definition->Attacks[0].MaxTargetDistance;
		for (const FDAEnemyAttack& Attack : Definition->Attacks)
		{
			Closest = FMath::Min(Closest, Attack.MaxTargetDistance);
		}
		MoveTowards(Target->GetActorLocation(), FMath::Max(50.f, Closest * 0.7f));
	}
	else if (Decision.bMoveHome)
	{
		MoveTowards(HomeLocation, 80.f);
	}

	if (Decision.bResetCompleted)
	{
		CompleteReset();
	}
}

bool ADAEnemyCharacter::WantsSleep() const
{
	const FDAEnemyPerformance& Rules = GetDefault<UDAPerformanceSettings>()->Enemies;
	if (!Rules.bSleepWhenFar || !FDAPerformanceRules::IsEnabled() || !CanSleep())
	{
		return false;
	}
	// Finish what it is doing first: a chase, the walk home, an attack, a stagger, a fall.
	if (!bAsleep && (CurrentTarget.IsValid() || Brain.GetState() != EDAEnemyBrainState::Idle || ActiveAttackIndex != INDEX_NONE
		|| bStaggered || IsBusy() || !GetCharacterMovement()->IsMovingOnGround()
		|| GetServerNow() - LastHurtTime < Rules.AwakeAfterHurtSeconds))
	{
		return false;
	}
	double NearestSq = TNumericLimits<double>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			NearestSq = FMath::Min(NearestSq, FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()));
		}
	}
	return FDAPerformanceRules::FarEnoughToSleep(Rules, bAsleep, NearestSq);
}

void ADAEnemyCharacter::FallAsleep()
{
	bAsleep = true;
	AsleepSince = GetServerNow();
	StopMoving();
	GetCharacterMovement()->StopMovementImmediately();
	SetBodyTicking(false);
	SetNetDormancy(DORM_DormantAll);
	const float Check = FMath::Max(0.1f, GetDefault<UDAPerformanceSettings>()->Enemies.SleepCheckSeconds);
	// Spread out, so a whole map of sleepers does not check on the same frame.
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &ADAEnemyCharacter::Think, Check, true, FMath::FRandRange(0.5f, 1.f) * Check);
}

void ADAEnemyCharacter::WakeUp()
{
	if (!bAsleep)
	{
		return;
	}
	bAsleep = false;
	SetNetDormancy(DORM_Awake);
	SetBodyTicking(true);
	AbilitySystemComponent->StepPostureRegen(static_cast<float>(GetServerNow() - AsleepSince));
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &ADAEnemyCharacter::Think, ThinkIntervalSeconds, true);
}

void ADAEnemyCharacter::SetBodyTicking(bool bTick)
{
	SetActorTickEnabled(bTick);
	GetCharacterMovement()->SetComponentTickEnabled(bTick);
	GetMesh()->SetComponentTickEnabled(bTick);
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->SetActorTickEnabled(bTick);
		if (UPathFollowingComponent* Paths = AI->GetPathFollowingComponent())
		{
			Paths->SetComponentTickEnabled(bTick);
		}
	}
}

void ADAEnemyCharacter::MoveTowards(const FVector& Destination, float AcceptRadius)
{
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Destination, AcceptRadius, true, true, true, false);
		if (Result != EPathFollowingRequestResult::Failed)
		{
			DirectMoveUntil = -1.0;
			return;
		}
	}
	// No navigation (no nav mesh in this level yet, or off it): walk straight at the point, or in a dungeon at the next doorway.
	DirectMoveGoal = Destination;
	DirectMoveAcceptRadius = AcceptRadius;
	if (const ADADungeon* Ground = Dungeon.Get())
	{
		const FVector Self = GetActorLocation();
		// Narrower than the body, and off the floor.
		const FCollisionShape Body = FCollisionShape::MakeCapsule(30.f, 60.f);
		const bool bInTheWay = GetWorld()->SweepTestByObjectType(Self, Destination, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), Body,
			FCollisionQueryParams(SCENE_QUERY_STAT(DAEnemyWay), false, this));
		FDADungeonStep Way;
		if (bInTheWay && Ground->FindWay(Self, Destination, Way) && !Way.Next.Equals(Destination, 1.0))
		{
			DirectMoveGoal = Way.Next;
			DirectMoveAcceptRadius = 0.f;
		}
	}
	// A little longer than until the next think, so the walk does not stutter.
	DirectMoveUntil = GetServerNow() + ThinkIntervalSeconds * 1.5;
}

void ADAEnemyCharacter::StepDirectMove()
{
	if (GetServerNow() >= DirectMoveUntil)
	{
		return;
	}
	const FVector Ahead = DirectMoveGoal - GetActorLocation();
	if (Ahead.SizeSquared2D() > FMath::Square(FMath::Max(10.f, DirectMoveAcceptRadius)))
	{
		AddMovementInput(Ahead.GetSafeNormal2D());
	}
}

void ADAEnemyCharacter::StopMoving()
{
	DirectMoveUntil = -1.0;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
}

void ADAEnemyCharacter::CompleteReset()
{
	StopMoving();
	CurrentTarget.Reset();
	ProvokedBy.Reset();
	Contribution.Reset();
	Contributors.Reset();
	const UDAEnemyDefinition* Definition = GetDefinition();
	if (Definition && Definition->Aggro.bHealFullOnReset)
	{
		AttributeSet->SetHealth(AttributeSet->GetMaxHealth());
		AttributeSet->SetPosture(AttributeSet->GetMaxPosture());
	}
}

// ---- Attacks (server) ----

void ADAEnemyCharacter::StartAttack(int32 AttackIndex, const APawn* Target)
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	if (!Definition || !Definition->Attacks.IsValidIndex(AttackIndex) || !Target)
	{
		Brain.NotifyAttackFinished();
		return;
	}
	const FDAEnemyAttack& Attack = Definition->Attacks[AttackIndex];
	StopMoving();

	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.0;
	if (!ToTarget.Normalize())
	{
		ToTarget = GetActorForwardVector().GetSafeNormal2D();
	}
	SetActorRotation(ToTarget.Rotation());

	// The shape is fixed here and never follows the target, which is what makes the attack dodgeable.
	TelegraphOrigin = GetActorLocation();
	TelegraphForward = ToTarget;

	FDAAttackTelegraph NewTelegraph;
	NewTelegraph.Serial = Telegraph.Serial + 1;
	NewTelegraph.AttackName = Attack.Name;
	NewTelegraph.Shape = Attack.Shape;
	NewTelegraph.Origin = TelegraphOrigin;
	NewTelegraph.Forward = TelegraphForward;
	NewTelegraph.WindupSeconds = Attack.WindupSeconds;
	NewTelegraph.Montage = Attack.Montage;
	Telegraph = NewTelegraph;
	ForceNetUpdate();
	if (GetNetMode() != NM_DedicatedServer)
	{
		OnRep_Telegraph(); // A listen server host is a client too.
	}

	ActiveAttackIndex = AttackIndex;
	LastAttackIndex = AttackIndex;
	if (AttackReadyAt.IsValidIndex(AttackIndex))
	{
		AttackReadyAt[AttackIndex] = GetServerNow() + Attack.CooldownSeconds * GetCooldownMultiplier();
	}
	AbilitySystemComponent->AddLooseGameplayTag(DAGameplayTags::State_Attacking);

	GetWorldTimerManager().SetTimer(HitTimer, this, &ADAEnemyCharacter::ResolveAttackHit, Attack.WindupSeconds, false);
	GetWorldTimerManager().SetTimer(FinishTimer, this, &ADAEnemyCharacter::FinishAttack, Attack.GetDurationSeconds(), false);
}

void ADAEnemyCharacter::ResolveAttackHit()
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	if (bDead || !Definition || !Definition->Attacks.IsValidIndex(ActiveAttackIndex))
	{
		return;
	}
	const FDAEnemyAttack& Attack = Definition->Attacks[ActiveAttackIndex];
	const float Damage = Attack.Damage * GetDamageMultiplier();
	const UWorld* World = GetWorld();
	if (!World || Damage <= 0.f)
	{
		return;
	}

	int32 NumHit = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (!IsLivePlayerPawn(Pawn) || !CanTargetPlayer(Pawn) || !IsWithinReach(*Pawn) || IsWalledOff(TelegraphOrigin, Pawn->GetActorLocation()))
		{
			continue;
		}

		// Test where the player is now against where the telegraph was. Nudge the point towards the origin by the body
		// radius so a player whose body overlaps the edge is hit, as the drawn shape suggests.
		FVector Point = Pawn->GetActorLocation();
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			const FVector Inward = (TelegraphOrigin - Point).GetSafeNormal2D();
			Point += Inward * Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
		}
		if (!Attack.Shape.Contains(TelegraphOrigin, TelegraphForward, Point))
		{
			continue;
		}

		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
		if (!TargetASC)
		{
			continue;
		}
		// The same path as a player's swing: dodge, parry and block all answer it. A parry can stagger this enemy.
		FDACombatHit Blow;
		Blow.Damage = Damage;
		if (FDADamageTypeSettings::Get().bEnemyAttacksHaveTypes)
		{
			Blow.DamageType = Attack.DamageType;
			Blow.MinorDamageType = Attack.MinorDamageType;
			Blow.MinorDamageShare = Attack.MinorDamageShare;
		}
		Blow.bHeavy = Attack.bHeavy;
		Blow.Origin = TelegraphOrigin;
		Blow.SourceObject = this;
		Blow.AttackerName = Definition->DisplayName;
		Blow.AttackName = FText::FromString(FName::NameToDisplayString(Attack.Name.ToString(), false));
		if (FDACombatHits::Landed(FDACombatHits::ServerApply(*AbilitySystemComponent, *TargetASC, Blow)))
		{
			++NumHit;
		}
	}
	if (Attack.bHeavy && FDACombatFeedbackSettings::Get().bEnemyHeavyHitsGround)
	{
		const FVector Centre = Attack.Shape.Kind == EDAAttackShapeKind::Circle ? TelegraphOrigin
			: TelegraphOrigin + TelegraphForward.GetSafeNormal2D() * (Attack.Shape.Reach * 0.5f);
		FDACombatFeedback::ServerSendGroundBelow(this, Centre, TOptional<EDAWeaponKind>(), /*bHeavy*/ true, /*bMelee*/ true);
	}
	UE_LOG(LogDAEncounters, Verbose, TEXT("%s: %s landed, %d player(s) in the shape"), *GetName(), *Attack.Name.ToString(), NumHit);
}

void ADAEnemyCharacter::FinishAttack()
{
	AbilitySystemComponent->RemoveLooseGameplayTag(DAGameplayTags::State_Attacking);
	ActiveAttackIndex = INDEX_NONE;
	Brain.NotifyAttackFinished();
}

void ADAEnemyCharacter::CutAttackShort()
{
	GetWorldTimerManager().ClearTimer(HitTimer);
	GetWorldTimerManager().ClearTimer(FinishTimer);
	if (ActiveAttackIndex != INDEX_NONE)
	{
		FinishAttack();
	}
	StopMoving();
}

void ADAEnemyCharacter::HandlePostureBroken(AActor* PostureInstigator)
{
	if (!HasAuthority() || bDead || bStaggered)
	{
		return;
	}
	WakeUp();
	CutAttackShort();
	SetStaggered(true);
	GetWorldTimerManager().SetTimer(StaggerTimer, this, &ADAEnemyCharacter::EndStagger,
		FMath::Max(0.2f, FDACombatTuningSettings::Get().PostureBreakDurationSeconds), false);
}

void ADAEnemyCharacter::EndStagger()
{
	SetStaggered(false);
	AttributeSet->SetPosture(AttributeSet->GetMaxPosture());
}

void ADAEnemyCharacter::SetStaggered(bool bNewStaggered)
{
	AbilitySystemComponent->SetLooseGameplayTagCount(DAGameplayTags::State_PostureBroken, bNewStaggered ? 1 : 0, EGameplayTagReplicationState::TagOnly);
	if (bStaggered == bNewStaggered)
	{
		return;
	}
	bStaggered = bNewStaggered;
	ForceNetUpdate();
	if (GetNetMode() != NM_DedicatedServer)
	{
		OnRep_Staggered(); // A listen server host is a client too.
	}
}

// ---- Damage, death and loot (server) ----

void ADAEnemyCharacter::HandleDamageTaken(AActor* Victim, AActor* InstigatorActor, float Damage)
{
	// The hook is shared by every world and every actor: only hits on this enemy count.
	if (Victim != this || bDead)
	{
		return;
	}
	WakeUp();
	LastHurtTime = GetServerNow();
	if (ADAPlayerState* Player = UDAZoneRiskSubsystem::ResolvePlayerState(InstigatorActor))
	{
		Contribution.AddDamage(Player->GetPlayerId(), Damage);
		Contributors.Add(Player->GetPlayerId(), Player);
		if (APawn* Pawn = Player->GetPawn())
		{
			ProvokedBy = Pawn;
		}
	}
}

void ADAEnemyCharacter::HandleOutOfHealth(AActor* DamageInstigator, float DamageTaken)
{
	if (!HasAuthority() || bDead)
	{
		return;
	}
	WakeUp(); // Clients need to be sent the death.
	bDead = true;
	DeathTime = GetServerNow();
	Brain.NotifyDied();
	if (UDAHerdSubsystem* Herds = UDAHerdSubsystem::Get(this))
	{
		Herds->Unregister(this);
	}
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	GetWorldTimerManager().ClearTimer(HitTimer);
	GetWorldTimerManager().ClearTimer(FinishTimer);
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	SetStaggered(false);
	AbilitySystemComponent->ServerClearStagger();
	StopMoving();
	AbilitySystemComponent->SetLooseGameplayTagCount(DAGameplayTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	AbilitySystemComponent->CancelAllAbilities();

	const UDAEnemyDefinition* Definition = GetDefinition();
	ADAPlayerState* Killer = UDAZoneRiskSubsystem::ResolvePlayerState(DamageInstigator);

	TArray<TWeakObjectPtr<ADAPlayerState>> Participants;
	if (Definition)
	{
		for (const int32 PlayerId : Contribution.GetParticipants(Definition->MinContributionShare))
		{
			if (const TWeakObjectPtr<ADAPlayerState>* Found = Contributors.Find(PlayerId); Found && Found->IsValid())
			{
				Participants.Add(*Found);
			}
		}
	}
	if (Killer && !Participants.ContainsByPredicate([Killer](const TWeakObjectPtr<ADAPlayerState>& Other) { return Other.Get() == Killer; }))
	{
		Participants.Add(Killer);
	}
	// Partymates close by share the kill (quest credit, the coin split and carcass rights), even if they never landed a hit.
	if (const UDAPartySubsystem* Parties = UDAPartySubsystem::Get(this))
	{
		Parties->AddSharedKillCredit(Participants, GetActorLocation());
	}

	if (Definition)
	{
		PayOutLoot(Participants, Killer);
	}

	FDAEnemyKillEvent Event;
	Event.Enemy = this;
	Event.EnemyId = DefinitionId;
	Event.Faction = Definition ? Definition->Faction : NAME_None;
	Event.OriginFaction = Definition ? Definition->OriginFaction : NAME_None;
	Event.bRootrotTouched = Definition && Definition->bRootrotTouched;
	Event.Region = Region;
	Event.Level = Definition ? Definition->Level : 1;
	Event.Location = GetActorLocation();
	Event.Killer = Killer;
	Event.Participants = Participants;

	UE_LOG(LogDAEncounters, Log, TEXT("%s (%s) died; %d participant(s)"), *GetName(), *DefinitionId.ToString(), Participants.Num());
	OnEnemyKilledNative.Broadcast(Event);
	OnDiedNative.Broadcast(this);

	CarcassOwners = Participants;
	MulticastOnDeath();
	// An animal's carcass waits to be butchered; anything else is gone after CorpseSeconds.
	const bool bCarcass = Definition && Definition->IsAnimal();
	SetLifeSpan(bCarcass ? Definition->Animal.CarcassSeconds : (Definition ? Definition->CorpseSeconds : 8.f));
}

void ADAEnemyCharacter::PayOutLoot(const TArray<TWeakObjectPtr<ADAPlayerState>>& Participants, ADAPlayerState* Killer)
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	UWorld* World = GetWorld();
	if (!Definition || !World)
	{
		return;
	}
	// Seeded like a player death drop: unpredictable to players, but logged so a disputed kill can be replayed.
	const uint64 Seed = (SpawnSeed * 0x9E3779B97F4A7C15ull) ^ (static_cast<uint64>(GFrameCounter) << 17) ^ GetTypeHash(DefinitionId);
	const FDALootRollResult Roll = FDALootRoll::Roll(LootOverride.IsSet() ? LootOverride.GetValue() : Definition->Loot, Seed);
	UE_LOG(LogDAEncounters, Log, TEXT("%s loot: %d stack(s), %lld coin (seed %llu)"), *GetName(), Roll.Items.Num(), Roll.Coins, Seed);

	// Coin goes straight to everyone who helped, split so nothing is lost or created.
	if (Roll.Coins > 0)
	{
		// Coin a creature drops is new coin: a named faucet, both sides in the journal.
		FDAEconomyReasonScope Why(DAEconomyReasons::CreatureLoot);
		UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(this);
		for (int32 Index = 0; Index < Participants.Num(); ++Index)
		{
			const ADAPlayerState* Player = Participants[Index].Get();
			UDAWalletComponent* Wallet = Player ? Player->GetWalletComponent() : nullptr;
			const int64 Share = FDAEnemyContribution::SplitCoins(Roll.Coins, Participants.Num(), Index);
			if (Wallet && Share > 0 && !Wallet->AddCoins(Share))
			{
				UE_LOG(LogDAEncounters, Warning, TEXT("%s: could not pay %lld coin to %s (purse full?)"), *GetName(), Share, *GetNameSafe(Player));
			}
			else if (Wallet && Share > 0 && Economy)
			{
				Economy->PostCoin(DAEconomyHolders::World, -Share);
			}
		}
	}

	// Items go into a loot container the killer may open first.
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	TArray<FDADroppedStack> Drops;
	for (const FDAItemAmount& Item : Roll.Items)
	{
		if (Catalog && Catalog->FindItemDefinition(Item.GetItemId()))
		{
			Drops.Emplace(false, INDEX_NONE, Item.GetItemId(), Item.Count);
		}
		else
		{
			UE_LOG(LogDAEncounters, Warning, TEXT("%s: loot item '%s' is not a known item and was skipped"), *GetName(), *Item.GetItemId().ToString());
		}
	}
	if (Drops.IsEmpty())
	{
		return;
	}

	const FTransform SpawnTransform(FRotator::ZeroRotator, GetActorLocation());
	UClass* ContainerClass = LootContainerClass ? LootContainerClass.Get() : ADALootContainer::StaticClass();
	ADALootContainer* Container = World->SpawnActorDeferred<ADALootContainer>(ContainerClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Container)
	{
		UE_LOG(LogDAEncounters, Error, TEXT("%s: could not spawn a loot container; the drops are lost"), *GetName());
		return;
	}
	FDADeathDropRules Rules;
	Rules.ExclusiveLootSeconds = Definition->LootExclusiveSeconds;
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	const EDAZoneRiskTier Tier = Zones ? Zones->GetZoneAt(GetActorLocation()).Tier : EDAZoneRiskTier::Safe;
	Container->InitializeLoot(Drops, nullptr, Killer, Tier, Rules);
	Container->FinishSpawning(SpawnTransform);
}

void ADAEnemyCharacter::MulticastOnDeath_Implementation()
{
	GetCharacterMovement()->DisableMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (DeathSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DeathSound, GetActorLocation());
		}
		// A creature look with a death clip falls over by animation; everything else goes limp.
		if (!CreatureBody || !CreatureBody->PlayDeath())
		{
			GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
			GetMesh()->SetSimulatePhysics(true);
		}
		OnDeathCosmetic();
	}
}

// ---- Client cosmetics ----

void ADAEnemyCharacter::OnRep_Telegraph()
{
	if (!Telegraph.IsActive() || Telegraph.Serial == LastSeenTelegraphSerial)
	{
		return;
	}
	LastSeenTelegraphSerial = Telegraph.Serial;
	TelegraphReceivedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0;

	if (GetNetMode() != NM_DedicatedServer && TelegraphSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, TelegraphSound, GetActorLocation());
	}

	if (UAnimMontage* Montage = Telegraph.Montage.LoadSynchronous())
	{
		PlayAnimMontage(Montage);
	}
	else if (CreatureBody)
	{
		CreatureBody->PlayAttack(Telegraph.AttackName);
	}
	OnTelegraphStarted(Telegraph);
}

void ADAEnemyCharacter::OnRep_Staggered()
{
	if (bStaggered)
	{
		StopAnimMontage(); // The swing it was winding up.
		TelegraphReceivedTime = -1.0; // Stops the debug drawing.
		OnStaggered();
	}
}

void ADAEnemyCharacter::OnStaggerTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	const bool bParryStaggered = NewCount > 0;
	if (HasAuthority() && bParryStaggered && !bDead
		&& AbilitySystemComponent->HasMatchingGameplayTag(DAGameplayTags::State_Lockout_Attack))
	{
		CutAttackShort();
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const UDAEnemyDefinition* Definition = GetDefinition();
	UAnimMontage* Montage = Definition ? Definition->ParryStaggerMontage.LoadSynchronous() : nullptr;
	if (bParryStaggered)
	{
		TelegraphReceivedTime = -1.0; // Stops the debug drawing.
		if (Montage)
		{
			PlayAnimMontage(Montage);
		}
		else
		{
			StopAnimMontage(); // The swing that was parried.
		}
		USoundBase* Sound = Definition ? Definition->ParryStaggerSound.LoadSynchronous() : nullptr;
		if (!Sound)
		{
			Sound = FDACombatTuningSettings::Get().ParryStaggerSound.LoadSynchronous();
		}
		if (Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
		}
	}
	else if (Montage)
	{
		StopAnimMontage(Montage);
	}
	OnParryStaggerChanged(bParryStaggered);
}

void ADAEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !bDead)
	{
		StepDirectMove();
	}

#if !UE_BUILD_SHIPPING
	if (!bDrawDebugTelegraph || GetNetMode() == NM_DedicatedServer || !Telegraph.IsActive() || TelegraphReceivedTime < 0.0 || !GetWorld())
	{
		return;
	}
	const double Elapsed = GetWorld()->GetTimeSeconds() - TelegraphReceivedTime;
	if (Elapsed > Telegraph.WindupSeconds)
	{
		return;
	}
	// Yellow to red as the hit gets closer, so players can read when to dodge.
	const float Alpha = FMath::Clamp(static_cast<float>(Elapsed / FMath::Max(0.01f, Telegraph.WindupSeconds)), 0.f, 1.f);
	const FColor Color = FLinearColor::LerpUsingHSV(FLinearColor::Yellow, FLinearColor::Red, Alpha).ToFColor(true);
	const FVector Base = Telegraph.Origin - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.0);
	const FDAAttackShape& Shape = Telegraph.Shape;
	UWorld* World = GetWorld();

	switch (Shape.Kind)
	{
	case EDAAttackShapeKind::Circle:
		DrawDebugCircle(World, Base, Shape.Reach, 48, Color, false, -1.f, 0, 4.f, FVector(0, 1, 0), FVector(1, 0, 0), false);
		break;
	case EDAAttackShapeKind::Cone:
	{
		const float Half = Shape.ConeAngleDegrees * 0.5f;
		const FVector Left = Telegraph.Forward.RotateAngleAxis(-Half, FVector::UpVector);
		const FVector Right = Telegraph.Forward.RotateAngleAxis(Half, FVector::UpVector);
		DrawDebugLine(World, Base, Base + Left * Shape.Reach, Color, false, -1.f, 0, 4.f);
		DrawDebugLine(World, Base, Base + Right * Shape.Reach, Color, false, -1.f, 0, 4.f);
		constexpr int32 ArcSegments = 12;
		FVector Previous = Base + Left * Shape.Reach;
		for (int32 Step = 1; Step <= ArcSegments; ++Step)
		{
			const float Angle = -Half + (Shape.ConeAngleDegrees * Step / ArcSegments);
			const FVector Next = Base + Telegraph.Forward.RotateAngleAxis(Angle, FVector::UpVector) * Shape.Reach;
			DrawDebugLine(World, Previous, Next, Color, false, -1.f, 0, 4.f);
			Previous = Next;
		}
		break;
	}
	case EDAAttackShapeKind::Line:
	{
		const FVector Centre = Base + Telegraph.Forward * (Shape.Reach * 0.5f);
		DrawDebugBox(World, Centre, FVector(Shape.Reach * 0.5f, Shape.LineWidth * 0.5f, 5.f),
			FRotationMatrix::MakeFromX(Telegraph.Forward).ToQuat(), Color, false, -1.f, 0, 4.f);
		break;
	}
	}
#endif
}

// ---- Wild animals (server) ----

void ADAEnemyCharacter::ReceiveHerdAlarm(const FVector& Threat, double Now)
{
	if (!bDead)
	{
		HerdAlarmTime = Now;
		HerdThreat = Threat;
		WakeUp();
	}
}

bool ADAEnemyCharacter::ThinkAsAnimal(const UDAEnemyDefinition& Definition, double Now)
{
	const FDAWildAnimalRules& Rules = Definition.Animal;
	if (!Rules.bIsAnimal || Rules.Temperament == EDAAnimalTemperament::Aggressive)
	{
		return false;
	}

	FDAAnimalInput Input;
	Input.Now = Now;
	Input.Self = GetActorLocation();
	Input.Home = HomeLocation;

	// Whoever hurt it is the threat even from beyond startle range (an archer); otherwise the nearest player.
	APawn* Threat = nullptr;
	APawn* Provoker = ProvokedBy.Get();
	if (IsLivePlayerPawn(Provoker) && Now - LastHurtTime < FDAAnimalBrain::AngerSeconds)
	{
		Threat = Provoker;
	}
	else
	{
		Threat = FindTarget(Input.Self, Rules.StartleRadius);
	}
	if (Threat)
	{
		Input.bThreatNear = true;
		Input.Threat = Threat->GetActorLocation();
	}
	Input.HerdAlarmTime = HerdAlarmTime;
	Input.HerdThreat = HerdThreat;
	Input.LastHurtTime = LastHurtTime;
	Input.HealthFraction = GetHealthFraction();
	UDAHerdSubsystem* Herds = UDAHerdSubsystem::Get(this);
	if (Herds && Rules.HerdRadius > 0.f)
	{
		Input.bHasHerd = Herds->GetHerdCentre(*this, Rules.HerdRadius, Input.HerdCentre);
	}
	Input.Roll = static_cast<uint32>(Random.Next());

	const FDAAnimalDecision Decision = AnimalBrain.Think(Rules, Input);
	if (Decision.Mood == EDAAnimalMood::Fighting)
	{
		return false;
	}

	// Not fighting: forget any target, so the enemy brain starts clean if it is provoked again.
	CurrentTarget.Reset();
	GetCharacterMovement()->MaxWalkSpeed = Decision.Mood == EDAAnimalMood::Fleeing ? Rules.FleeSpeed : Definition.ChaseSpeed * 0.35f;
	if (Decision.bRaiseAlarm && Herds)
	{
		Herds->RaiseAlarm(*this, Decision.AlarmThreat, Now, Rules.HerdRadius);
	}
	if (Decision.bMove)
	{
		MoveTowards(Decision.Destination, 100.f);
	}
	return true;
}

bool ADAEnemyCharacter::IsButcherable() const
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	return Definition && Definition->IsAnimal() && IsDead() && !bButchered;
}

FText ADAEnemyCharacter::GetInteractionPrompt(const APawn* Interactor) const
{
	if (!IsButcherable())
	{
		return FText::GetEmpty();
	}
	return FText::Format(NSLOCTEXT("DAEncounters", "ButcherPrompt", "Butcher {0}"), GetDefinition()->DisplayName);
}

void ADAEnemyCharacter::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADAEnemyCharacter::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	const UDAEnemyDefinition* Definition = GetDefinition();
	if (!HasAuthority() || !Definition || !Definition->IsAnimal())
	{
		return EDAInteractResult::InvalidTarget;
	}
	if (!bDead || bButchered)
	{
		return EDAInteractResult::NotAvailable;
	}

	// Same courtesy as loot: during the exclusive window only those who helped kill it may butcher it.
	const bool bExclusive = GetServerNow() - DeathTime < Definition->LootExclusiveSeconds;
	if (bExclusive && !CarcassOwners.IsEmpty()
		&& !CarcassOwners.ContainsByPredicate([&Player](const TWeakObjectPtr<ADAPlayerState>& CarcassOwner) { return CarcassOwner.Get() == &Player; }))
	{
		return EDAInteractResult::NotAvailable;
	}

	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	if (!Inventory || !Catalog)
	{
		return EDAInteractResult::InvalidTarget;
	}

	const uint64 Seed = (SpawnSeed * 0xD1B54A32D192ED03ull) ^ (static_cast<uint64>(GFrameCounter) << 21) ^ GetTypeHash(DefinitionId);
	const FDALootRollResult Roll = FDALootRoll::Roll(Definition->Animal.ButcheryYield, Seed);
	TArray<FDAItemAmount> Yield;
	for (const FDAItemAmount& Item : Roll.Items)
	{
		if (Catalog->FindItemDefinition(Item.GetItemId()))
		{
			Yield.Add(Item);
		}
		else
		{
			UE_LOG(LogDAEncounters, Warning, TEXT("%s: butchery item '%s' is not a known item and was skipped"), *GetName(), *Item.GetItemId().ToString());
		}
	}

	// All or nothing: if it does not fit, the carcass stays for the player to make room.
	if (!Yield.IsEmpty())
	{
		FDAInventory Updated = Inventory->GetInventory();
		if (Updated.Exchange(*Catalog, TArray<FDAItemAmount>(), Yield) != EDAInventoryResult::Success
			|| Inventory->CommitServerInventory(Updated) != EDAInventoryResult::Success)
		{
			return EDAInteractResult::NoRoom;
		}
	}

	bButchered = true;
	SetLifeSpan(5.f);
	UE_LOG(LogDAEncounters, Log, TEXT("%s butchered by %s: %d stack(s) (seed %llu)"), *GetName(), *Player.GetPlayerName(), Yield.Num(), Seed);
	return EDAInteractResult::Ok;
}
