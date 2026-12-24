// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DABodySoundSubsystem.h"
#include "Character/DACharacterComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DAAttributeSet.h"
#include "DAAudio.h"
#include "DAAudioSettings.h"
#include "DAAudioSubsystem.h"
#include "DAAudioVolumes.h"
#include "DACharacterBase.h"
#include "DAPlayerState.h"
#include "DASoundLibrary.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace DABodySoundPrivate
{
	TAutoConsoleVariable<int32> CVarDebugBody(TEXT("da.Audio.DebugBody"), 0,
		TEXT("1 = name every footstep, swing, blow and voice on screen as it plays."), ECVF_Cheat);

	/** Seconds between looks at who is near. */
	constexpr float GatherSeconds = 0.25f;
	/** Slower than this is standing. */
	constexpr float StandingSpeed = 20.f;
	/** A jump in place larger than this in one frame is a teleport, not a step. */
	constexpr double TeleportDistance = 500.0;
	/** Shorter falls than this are bumps in the ground. */
	constexpr float LandingAirSeconds = 0.2f;
	/** Going up faster than this when leaving the ground is a jump. */
	constexpr float JumpSpeed = 100.f;
	/** A sound still loading this long after its moment is dropped: late is worse than silent. */
	constexpr double LateSeconds = 0.2;

	bool IsDead(const ACharacter& Character)
	{
		if (const ADACharacterBase* Player = Cast<ADACharacterBase>(&Character))
		{
			return Player->IsDead();
		}
		if (const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(&Character))
		{
			return Enemy->IsDead();
		}
		const ADASimulationNpc* Npc = Cast<ADASimulationNpc>(&Character);
		return Npc && Npc->IsDead();
	}

	bool IsOffBalance(const ACharacter& Character)
	{
		const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(&Character);
		return Enemy && (Enemy->IsStaggered() || Enemy->IsParryStaggered());
	}

	bool IsMine(const ACharacter& Character)
	{
		return Character.IsLocallyControlled() && Character.IsPlayerControlled();
	}

	/** The heaviest armour other players can see on Player. What is in the hands doesn't clatter. */
	EDAArmourClass WornArmour(const ADAPlayerState& Player)
	{
		const UDAEquipmentComponent* Gear = Player.GetEquipmentComponent();
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(&Player);
		EDAArmourClass Heaviest = EDAArmourClass::None;
		for (int32 Slot = 0; Gear && Catalog && Slot < Gear->NumSlots(); ++Slot)
		{
			const FName ItemId = Gear->GetAppearanceItem(Slot);
			const UDAItemDefinition* Item = ItemId.IsNone() ? nullptr : Catalog->FindItemDefinition(ItemId);
			if (Item && !Item->bIsWeapon && !Item->EquipSlot.MatchesTag(DAEquipmentTags::Equip_Slot_OffHand)
				&& static_cast<uint8>(Item->ArmourClass) > static_cast<uint8>(Heaviest))
			{
				Heaviest = Item->ArmourClass;
			}
		}
		return Heaviest;
	}
}

bool UDABodySoundSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	return Super::ShouldCreateSubsystem(Outer);
}

TStatId UDABodySoundSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDABodySoundSubsystem, STATGROUP_Tickables);
}

void UDABodySoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Random.Initialize(static_cast<int32>(FPlatformTime::Cycles()));
	CueHandle = UDACombatCueComponent::OnCueNative.AddUObject(this, &UDABodySoundSubsystem::OnCue);
}

void UDABodySoundSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	if (Settings->bEffectsEnabled && Settings->bPreloadEffects && GEngine && GEngine->UseSound() && InWorld.GetNetMode() != NM_DedicatedServer)
	{
		for (const TPair<FName, FDAEffectSet>& Effect : FDASoundLibrary::Get().Effects)
		{
			for (const FSoftObjectPath& Path : Effect.Value.Sounds)
			{
				Load(Path);
			}
		}
	}
}

void UDABodySoundSubsystem::Deinitialize()
{
	UDACombatCueComponent::OnCueNative.Remove(CueHandle);
	Bodies.Reset();
	PendingSounds.Reset();
	Loaded.Reset();
	Super::Deinitialize();
}

void UDABodySoundSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController() || !GEngine || !GEngine->UseSound() || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!GetDefault<UDAAudioSettings>()->bEffectsEnabled)
	{
		Bodies.Reset();
		PendingSounds.Reset();
		return;
	}

	SecondsSinceGather += DeltaTime;
	if (SecondsSinceGather >= DABodySoundPrivate::GatherSeconds)
	{
		SecondsSinceGather = 0.f;
		FVector Listener;
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(Listener, ViewRotation);
		GatherBodies(Listener);
	}
	for (FBody& Body : Bodies)
	{
		TickBody(Body, DeltaTime);
	}
	TickBreath(DeltaTime);
	TickPending();
}

void UDABodySoundSubsystem::GatherBodies(const FVector& Listener)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const double Reach = FMath::Max(Settings->EffectsDistance, Settings->FootstepDistance);
	const auto IsNear = [&Listener](const ACharacter& Character, double Distance)
	{
		return DABodySoundPrivate::IsMine(Character) || FVector::DistSquared(Character.GetActorLocation(), Listener) <= FMath::Square(Distance);
	};

	Bodies.RemoveAll([&IsNear, Reach](const FBody& Body)
	{
		const ACharacter* Character = Body.Character.Get();
		return !Character || !IsNear(*Character, Reach);
	});
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (IsNear(**It, Reach) && !FindBody(*It))
		{
			// As it is now: someone found lying dead doesn't die again, and an attack under way was missed.
			FBody& Body = Bodies.AddDefaulted_GetRef();
			Body.Character = *It;
			Body.LastLocation = It->GetActorLocation();
			Body.bDead = DABodySoundPrivate::IsDead(**It);
			const UCharacterMovementComponent* Movement = It->GetCharacterMovement();
			Body.bGrounded = !Movement || Movement->IsMovingOnGround();
			if (const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(*It))
			{
				Body.TelegraphSerial = Enemy->GetTelegraph().Serial;
			}
		}
	}

	Bodies.Sort([&Listener](const FBody& A, const FBody& B)
	{
		return FVector::DistSquared(A.Character->GetActorLocation(), Listener) < FVector::DistSquared(B.Character->GetActorLocation(), Listener);
	});
	int32 Walkers = 0;
	for (FBody& Body : Bodies)
	{
		Describe(Body);
		Body.bWalks = !Body.bAnimal && !Body.bDead
			&& (Body.bMine || (Walkers < Settings->MaxWalkers && IsNear(*Body.Character, Settings->FootstepDistance)));
		Walkers += Body.bWalks && !Body.bMine ? 1 : 0;
	}
}

void UDABodySoundSubsystem::Describe(FBody& Body) const
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const ACharacter& Character = *Body.Character;
	Body.bMine = DABodySoundPrivate::IsMine(Character);
	Body.bAnimal = false;
	Body.Armour = EDAArmourClass::None;

	const TArray<FName>* Voices = &Settings->MaleVoices;
	uint32 Seed = Character.GetUniqueID();
	if (const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(&Character))
	{
		const UDAEnemyDefinition* Definition = Enemy->GetDefinition();
		// Not known yet: quiet until it is, rather than a wolf in boots.
		Body.bAnimal = !Definition || Definition->IsAnimal();
		if (Body.bAnimal)
		{
			Voices = nullptr;
		}
		else
		{
			// Roots wear no harness, however hard their bark.
			Body.Armour = Definition->bRootrotTouched ? EDAArmourClass::None : Definition->ArmourClass;
			Voices = Definition->bRootrotTouched ? &Settings->MonsterVoices : &Settings->MaleVoices;
		}
	}
	else if (const ADASimulationNpc* Npc = Cast<ADASimulationNpc>(&Character))
	{
		Body.Armour = Settings->NpcArmourByRole.FindRef(Npc->GetLookRole());
		Voices = Npc->GetLookSex() == EDANpcSex::Male ? &Settings->MaleVoices : &Settings->FemaleVoices;
	}
	else if (const ADAPlayerState* Player = Character.GetPlayerState<ADAPlayerState>())
	{
		Body.Armour = DABodySoundPrivate::WornArmour(*Player);
		Seed = static_cast<uint32>(Player->GetPlayerId());
		const UDACharacterComponent* Profile = Player->GetCharacterComponent();
		if (Profile && Profile->HasCharacter() && Profile->GetProfile().Look.Sex == EDACharacterSex::Female)
		{
			Voices = &Settings->FemaleVoices;
		}
	}
	Body.Voices = Voices ? FDABodySoundRules::VoiceOrder(*Voices, Seed) : TArray<FName>();
}

UDABodySoundSubsystem::FBody* UDABodySoundSubsystem::FindBody(const AActor* Actor)
{
	return Bodies.FindByPredicate([Actor](const FBody& Body) { return Body.Character.Get() == Actor; });
}

void UDABodySoundSubsystem::TickBody(FBody& Body, float DeltaTime)
{
	using namespace DABodySoundPrivate;
	ACharacter* Character = Body.Character.Get();
	if (!Character)
	{
		return;
	}
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const FVector Location = Character->GetActorLocation();
	const double Moved = FVector::Dist2D(Location, Body.LastLocation);
	Body.LastLocation = Location;

	const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(Character);
	const bool bDead = IsDead(*Character);
	if (bDead != Body.bDead)
	{
		Body.bDead = bDead;
		if (bDead && Settings->bDeathSounds)
		{
			const UDAEnemyDefinition* Definition = Enemy ? Enemy->GetDefinition() : nullptr;
			if (Definition && !Definition->DeathSounds.IsEmpty())
			{
				FPending Pending;
				Pending.Pick.Path = Definition->DeathSounds[Random.RandHelper(Definition->DeathSounds.Num())].ToSoftObjectPath();
				Pending.Pick.Pitch = Random.FRandRange(0.95f, 1.05f);
				Pending.Location = Location;
				Queue(MoveTemp(Pending), Settings->VoiceVolume * FDAAudioVolumes::Get(EDAAudioCategory::Voice));
			}
			else if (!Enemy || !Enemy->HasOwnDeathSound())
			{
				PlayVoice(Body, EDAVoiceLine::Death, 1.f);
			}
		}
	}
	if (bDead)
	{
		return;
	}

	if (Enemy && Enemy->GetTelegraph().Serial != Body.TelegraphSerial)
	{
		const FDAAttackTelegraph& Telegraph = Enemy->GetTelegraph();
		Body.TelegraphSerial = Telegraph.Serial;
		const UDAEnemyDefinition* Definition = Enemy->GetDefinition();
		if (Settings->bEnemySwings && !Body.bAnimal && Definition)
		{
			const FDAEnemyAttack* Attack = Definition->Attacks.FindByPredicate(
				[&Telegraph](const FDAEnemyAttack& Entry) { return Entry.Name == Telegraph.AttackName; });
			FDACombatCue Cue;
			Cue.Weapon = EDAWeaponKind::Sword;
			Cue.bHeavy = Attack && Attack->bHeavy;
			Cue.Delay = Telegraph.WindupSeconds;
			PlaySwing(*Character, Cue, false);
		}
	}

	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement || !Body.bWalks || Moved > TeleportDistance)
	{
		Body.Travelled = 0.f;
		Body.bGrounded = !Movement || Movement->IsMovingOnGround();
		return;
	}

	const FVector Velocity = Character->GetVelocity();
	const bool bGrounded = Movement->IsMovingOnGround();
	if (!bGrounded)
	{
		// Swimming, flying and climbing are not falling.
		if (Movement->IsFalling())
		{
			if (Body.bGrounded && Velocity.Z > JumpSpeed)
			{
				PlayStep(Body, EDAStepKind::Jump, 1.f);
				PlayArmour(Body, 1.f);
			}
			Body.AirSeconds += DeltaTime;
			Body.FallSpeed = FMath::Max(Body.FallSpeed, static_cast<float>(-Velocity.Z));
		}
		Body.bGrounded = false;
		Body.Travelled = 0.f;
		return;
	}
	if (!Body.bGrounded)
	{
		if (Body.AirSeconds >= LandingAirSeconds)
		{
			// A hop is a tap, a drop off a wall is a thump.
			const float Scale = FMath::GetMappedRangeValueClamped(FVector2f(200.f, 1000.f), FVector2f(0.6f, 1.4f), Body.FallSpeed);
			PlayStep(Body, EDAStepKind::Land, Scale);
			PlayArmour(Body, Scale * 1.5f);
		}
		Body.bGrounded = true;
		Body.AirSeconds = 0.f;
		Body.FallSpeed = 0.f;
	}

	const float Speed = static_cast<float>(Velocity.Size2D());
	const EDAStepKind Gait = FDABodySoundRules::Gait(Speed, Settings->JogSpeed, Settings->RunSpeed);
	const float Stride = FMath::Max(10.f, Gait == EDAStepKind::Run ? Settings->RunStride
		: (Gait == EDAStepKind::Jog ? Settings->JogStride : Settings->WalkStride));
	if (Speed < StandingSpeed)
	{
		// The first step after standing comes sooner than a whole stride.
		Body.Travelled = Stride * 0.5f;
		return;
	}
	Body.Travelled += static_cast<float>(Moved);
	if (Body.Travelled >= Stride)
	{
		Body.Travelled = FMath::Fmod(Body.Travelled, Stride);
		PlayStep(Body, Gait, 1.f);
		PlayArmour(Body, Gait == EDAStepKind::Walk ? 0.6f : 1.f);
	}
}

void UDABodySoundSubsystem::TickBreath(float DeltaTime)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const FBody* Mine = Bodies.FindByPredicate([](const FBody& Body) { return Body.bMine; });
	const ADACharacterBase* Character = Mine ? Cast<ADACharacterBase>(Mine->Character.Get()) : nullptr;
	const UDAAttributeSet* Attributes = Character ? Character->GetAttributeSet() : nullptr;
	if (!Settings->bBreathEnabled || !Attributes || Attributes->GetMaxStamina() <= 0.f || Character->IsDead())
	{
		Breath = FDABreath();
		return;
	}
	const float Stamina = FMath::Clamp(Attributes->GetStamina() / Attributes->GetMaxStamina(), 0.f, 1.f);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Breath.Update(Stamina, Settings->BreathThreshold, Settings->BreathRecovered) || Now < NextBreath)
	{
		return;
	}
	// Tried again after a moment if nothing came of it. Start() moves this on by the length of the sound.
	NextBreath = Now + 1.0 + Settings->BreathPauseSeconds;
	const float Top = FMath::Max(0.01f, FMath::Max(Settings->BreathThreshold, Settings->BreathRecovered));
	PlayVoice(*Mine, EDAVoiceLine::Breath, Settings->BreathVolume * FMath::Lerp(1.f, 0.4f, FMath::Clamp(Stamina / Top, 0.f, 1.f)));
}

void UDABodySoundSubsystem::OnCue(AActor& Actor, const FDACombatCue& Cue)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	ACharacter* Character = Cast<ACharacter>(&Actor);
	if (!Character || Actor.GetWorld() != GetWorld() || !Settings->bEffectsEnabled || !GEngine || !GEngine->UseSound())
	{
		return;
	}
	FBody* Body = FindBody(&Actor);
	if (!Body)
	{
		return; // Too far to hear, or came into view this very moment.
	}
	switch (Cue.Kind)
	{
	case EDACombatCueKind::Swing:
		PlaySwing(*Character, Cue, Body->bMine);
		break;

	case EDACombatCueKind::Dodge:
		if (Settings->bDodgeGrunts)
		{
			PlayVoice(*Body, EDAVoiceLine::Dodge, 1.f);
		}
		PlayArmour(*Body, 1.5f);
		break;

	case EDACombatCueKind::Impact:
	{
		PlayImpact(Cue.Material, Cue.bParried, Cue.bHeavy, Cue.Location, Body->bMine);
		const double Now = GetWorld()->GetTimeSeconds();
		if (!Cue.bGuarded && Now >= Body->NextHurt && !DABodySoundPrivate::IsDead(*Character) && Random.FRand() < Settings->HurtChance)
		{
			Body->NextHurt = Now + Settings->HurtCooldownSeconds;
			PlayVoice(*Body, EDAVoiceLine::Hurt, 1.f);
		}
		break;
	}

	case EDACombatCueKind::WorldImpact:
	{
		// Only the place was sent. What it is made of is on this machine too.
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAImpactSurface), false, &Actor);
		Params.bReturnPhysicalMaterial = true;
		const FVector Out = FVector(Cue.Normal) * 20.0;
		const bool bFound = GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Cue.Location) + Out, FVector(Cue.Location) - Out,
			FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		const EDAFootSurface Surface = bFound ? SurfaceOf(Hit) : Settings->DefaultMesh;
		PlayImpact(FDABodySoundRules::ImpactOn(Surface), false, Cue.bHeavy, Cue.Location, Body->bMine);
		break;
	}
	}
}

void UDABodySoundSubsystem::PlaySwing(ACharacter& Character, const FDACombatCue& Cue, bool bMine)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	if (!Settings->bSwingsEnabled)
	{
		return;
	}
	const EDASwingWeight Weight = FDABodySoundRules::SwingWeight(Cue.Weapon, Cue.bHeavy, Settings->SwingWeights, Settings->bHeavyAttackStepsUp);
	const auto HasSounds = [](const FDASoundSlot* Slot) { return Slot && Slot->Sounds.Num() > 0; };
	const FDASoundSlot* Slot = Cue.WeaponItem.IsNone() ? nullptr : Settings->SwingByWeaponItem.Find(Cue.WeaponItem);
	// An enemy's weapon kind isn't known, so only the weight speaks for it.
	if (!HasSounds(Slot) && Character.IsPlayerControlled())
	{
		Slot = Settings->SwingByWeaponKind.Find(Cue.Weapon);
	}
	if (!HasSounds(Slot))
	{
		Slot = Settings->SwingByWeight.Find(Weight);
	}
	FPending Pending;
	if (!PickSound(Slot, FDABodySoundRules::SwingId(Weight), Pending.Pick))
	{
		return;
	}
	// The string is heard when it is let go, not before.
	const float Lead = Weight == EDASwingWeight::Shot ? 0.f : Settings->SwingLeadSeconds;
	Pending.Follow = &Character;
	Pending.bNeedsAlive = true;
	Pending.bMine = bMine;
	Pending.PlayAt = GetWorld()->GetTimeSeconds() + FMath::Max(0.f, Cue.Delay - Lead);
	Queue(MoveTemp(Pending), Settings->SwingVolume * FDAAudioVolumes::Get(EDAAudioCategory::Effects));
}

void UDABodySoundSubsystem::PlayImpact(EDAImpactMaterial Material, bool bParried, bool bHeavy, const FVector& Location, bool bMine)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	if (!Settings->bImpactsEnabled)
	{
		return;
	}
	const FDASoundSlot* Slot = Settings->ImpactByMaterial.Find(Material);
	FPending Pending;
	if (!(bParried && PickSound(&Settings->Parry, FDABodySoundRules::ParryId(), Pending.Pick))
		&& !PickSound(Slot, FDABodySoundRules::ImpactId(Material), Pending.Pick))
	{
		return;
	}
	Pending.Location = Location;
	Pending.bMine = bMine;
	Queue(MoveTemp(Pending), Settings->ImpactVolume * (bHeavy ? Settings->HeavyImpactScale : 1.f) * FDAAudioVolumes::Get(EDAAudioCategory::Effects));
}

void UDABodySoundSubsystem::PlayStep(const FBody& Body, EDAStepKind Kind, float Scale)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const ACharacter* Character = Body.Character.Get();
	if (!Settings->bFootstepsEnabled || !Character)
	{
		return;
	}
	FPending Pending;
	EDAFootSurface Surface = SurfaceBelow(*Character);
	for (;;)
	{
		const FDAFootstepSounds* Own = Settings->FootstepsBySurface.Find(Surface);
		if (PickSound(Own ? &Own->Get(Kind) : nullptr, FDABodySoundRules::StepId(Surface, Kind), Pending.Pick))
		{
			break;
		}
		const EDAFootSurface Next = FDABodySoundRules::StandIn(Surface);
		if (Next == Surface)
		{
			return;
		}
		Surface = Next;
	}
	Pending.Location = Character->GetActorLocation() - FVector(0.0, 0.0, Character->GetSimpleCollisionHalfHeight());
	Pending.bMine = Body.bMine;
	Pending.Falloff = EFalloff::Near;
	Queue(MoveTemp(Pending), Settings->FootstepVolume * Scale * (Body.bMine ? Settings->OwnFootstepScale : 1.f)
		* FDAAudioVolumes::Get(EDAAudioCategory::Effects));
}

void UDABodySoundSubsystem::PlayArmour(const FBody& Body, float Scale)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const ACharacter* Character = Body.Character.Get();
	if (!Settings->bArmourClatterEnabled || !Character || Body.Armour == EDAArmourClass::None)
	{
		return;
	}
	FPending Pending;
	if (!PickSound(Settings->ArmourClatter.Find(Body.Armour), FDABodySoundRules::ArmourId(Body.Armour), Pending.Pick))
	{
		return;
	}
	const float* ClassVolume = Settings->ArmourClassVolume.Find(Body.Armour);
	Pending.Location = Character->GetActorLocation();
	Pending.bMine = Body.bMine;
	Pending.Falloff = EFalloff::Near;
	Queue(MoveTemp(Pending), Settings->ArmourClatterVolume * (ClassVolume ? *ClassVolume : 1.f) * Scale
		* FDAAudioVolumes::Get(EDAAudioCategory::Effects));
}

bool UDABodySoundSubsystem::PlayVoice(const FBody& Body, EDAVoiceLine Line, float Scale)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	for (const FName Voice : Body.Voices)
	{
		const FDAVoiceSounds* Own = Settings->VoiceSounds.Find(Voice);
		FPending Pending;
		if (PickSound(Own ? &Own->Get(Line) : nullptr, FDABodySoundRules::VoiceId(Voice, Line), Pending.Pick))
		{
			Pending.Follow = Body.Character;
			Pending.bBreath = Line == EDAVoiceLine::Breath;
			Pending.bMine = Body.bMine;
			Queue(MoveTemp(Pending), Settings->VoiceVolume * Scale * FDAAudioVolumes::Get(EDAAudioCategory::Voice));
			return true;
		}
	}
	return false;
}

EDAFootSurface UDABodySoundSubsystem::SurfaceBelow(const ACharacter& Character) const
{
	const FVector From = Character.GetActorLocation();
	const FVector To = From - FVector(0.0, 0.0, Character.GetSimpleCollisionHalfHeight() + 60.0);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DAFootstep), false, &Character);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params)
		&& !GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return GetDefault<UDAAudioSettings>()->DefaultGround;
	}
	return SurfaceOf(Hit);
}

EDAFootSurface UDABodySoundSubsystem::SurfaceOf(const FHitResult& Hit) const
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const UPrimitiveComponent* Component = Hit.GetComponent();
	// By name, to leave the Landscape module out of this one.
	const bool bLandscape = Component && Component->GetClass()->GetName().Contains(TEXT("Landscape"));
	EDAFootSurface Surface = bLandscape ? Settings->DefaultGround : Settings->DefaultMesh;

	const UPhysicalMaterial* Physical = Hit.PhysMaterial.Get();
	const EDAFootSurface* Mapped = Physical ? Settings->PhysicalSurfaces.Find(TEnumAsByte<EPhysicalSurface>(Physical->SurfaceType)) : nullptr;
	if (Mapped)
	{
		Surface = *Mapped;
	}
	else
	{
		TArray<FString, TInlineAllocator<3>> Names;
		if (Physical)
		{
			Names.Add(Physical->GetName());
		}
		if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component))
		{
			if (Mesh->GetStaticMesh())
			{
				Names.Add(Mesh->GetStaticMesh()->GetName());
			}
			if (const UMaterialInterface* Material = Mesh->GetMaterial(0))
			{
				Names.Add(Material->GetName());
			}
		}
		Surface = FDABodySoundRules::SurfaceFromNames(Names, Settings->SurfaceNames).Get(Surface);
	}

	const UDAAudioSubsystem* Ambience = bLandscape ? GetWorld()->GetSubsystem<UDAAudioSubsystem>() : nullptr;
	if (Ambience)
	{
		const FDASoundscapeInput& Around = Ambience->GetSurroundings();
		Surface = FDABodySoundRules::InWeather(Surface, Around.Rain, Around.Snow, Settings->MudFromRain, Settings->SnowFromSnowfall);
	}
	return Surface;
}

bool UDABodySoundSubsystem::PickSound(const FDASoundSlot* Slot, FName EffectId, FPick& Out)
{
	if (Slot && Slot->Sounds.Num() > 0)
	{
		Out.Path = Slot->Sounds[Random.RandHelper(Slot->Sounds.Num())].ToSoftObjectPath();
		Out.Volume = Slot->Volume;
		Out.Pitch = Random.FRandRange(Slot->PitchMin, FMath::Max(Slot->PitchMin, Slot->PitchMax));
	}
	else if (const FDAEffectSet* Set = FDASoundLibrary::Get().Effects.Find(EffectId))
	{
		Out.Path = Set->Sounds[Random.RandHelper(Set->Sounds.Num())];
		Out.Volume = Set->Volume;
		Out.Pitch = Random.FRandRange(Set->PitchMin, Set->PitchMax);
	}
	else
	{
		return false;
	}
	return Out.Path.IsValid();
}

TSharedPtr<FStreamableHandle> UDABodySoundSubsystem::Load(const FSoftObjectPath& Path)
{
	TSharedPtr<FStreamableHandle>& Handle = Loaded.FindOrAdd(Path);
	if (!Handle.IsValid())
	{
		Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Path);
	}
	return Handle;
}

void UDABodySoundSubsystem::Queue(FPending&& Pending, float Volume)
{
	Pending.Pick.Volume *= Volume * GetDefault<UDAAudioSettings>()->EffectsVolume;
	if (Pending.Pick.Volume <= 0.f)
	{
		return;
	}
	Pending.PlayAt = FMath::Max(Pending.PlayAt, GetWorld()->GetTimeSeconds());
	Pending.Handle = Load(Pending.Pick.Path);
	PendingSounds.Add(MoveTemp(Pending));
}

void UDABodySoundSubsystem::TickPending()
{
	const double Now = GetWorld()->GetTimeSeconds();
	PlayingUntil.RemoveAllSwap([Now](double Until) { return Until <= Now; });
	for (int32 Index = PendingSounds.Num() - 1; Index >= 0; --Index)
	{
		if (PendingSounds[Index].PlayAt > Now)
		{
			continue;
		}
		const FPending& Pending = PendingSounds[Index];
		const bool bLoading = Pending.Handle.IsValid() && !Pending.Handle->WasCanceled() && !Pending.Handle->HasLoadCompleted();
		if (bLoading && Now - Pending.PlayAt < DABodySoundPrivate::LateSeconds)
		{
			continue;
		}
		if (!bLoading)
		{
			if (USoundBase* Sound = Pending.Handle.IsValid() ? Cast<USoundBase>(Pending.Handle->GetLoadedAsset()) : nullptr)
			{
				Start(Pending, *Sound);
			}
		}
		PendingSounds.RemoveAtSwap(Index);
	}
}

void UDABodySoundSubsystem::Start(const FPending& Pending, USoundBase& Sound)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const ACharacter* Follow = Pending.Follow.Get();
	if (Pending.bNeedsAlive && (!Follow || DABodySoundPrivate::IsDead(*Follow) || DABodySoundPrivate::IsOffBalance(*Follow)))
	{
		return;
	}
	if (!Pending.bMine && PlayingUntil.Num() >= Settings->MaxEffects)
	{
		return;
	}
	const FVector Location = Follow ? Follow->GetActorLocation() : Pending.Location;
	if (!Follow && Location.IsZero())
	{
		return; // Whoever made the sound is gone.
	}
	const float Pitch = FMath::Max(0.1f, Pending.Pick.Pitch);
	UGameplayStatics::PlaySoundAtLocation(this, &Sound, Location, FRotator::ZeroRotator, Pending.Pick.Volume, Pitch, 0.f, GetAttenuation(Pending.Falloff));

	// The recording's own length: a file marked as looping has none.
	const double Length = FMath::Clamp(Sound.Duration, 0.f, 10.f) / Pitch;
	if (Pending.bBreath)
	{
		NextBreath = GetWorld()->GetTimeSeconds() + Length + Settings->BreathPauseSeconds;
	}
	if (!Pending.bMine)
	{
		PlayingUntil.Add(GetWorld()->GetTimeSeconds() + Length);
	}
	if (DABodySoundPrivate::CVarDebugBody.GetValueOnGameThread() != 0)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.f, FColor::Green, FString::Printf(TEXT("%s  vol %.2f  pitch %.2f%s"),
			*Sound.GetName(), Pending.Pick.Volume, Pitch, Pending.bMine ? TEXT("  (own)") : TEXT("")));
	}
}

USoundAttenuation* UDABodySoundSubsystem::GetAttenuation(EFalloff Falloff)
{
	const UDAAudioSettings* Settings = GetDefault<UDAAudioSettings>();
	const bool bNear = Falloff == EFalloff::Near;
	TObjectPtr<USoundAttenuation>& Attenuation = bNear ? NearAttenuation : FarAttenuation;
	if (!Attenuation)
	{
		Attenuation = NewObject<USoundAttenuation>(this);
	}
	FSoundAttenuationSettings& Shape = Attenuation->Attenuation;
	Shape.bAttenuate = true;
	Shape.bSpatialize = true;
	Shape.AttenuationShape = EAttenuationShape::Sphere;
	Shape.AttenuationShapeExtents = FVector(bNear ? 200.0 : 400.0);
	Shape.FalloffDistance = bNear ? Settings->FootstepDistance : Settings->EffectsDistance;
	return Attenuation;
}
