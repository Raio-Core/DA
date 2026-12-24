// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcAttentionComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Animation/DASmoothBodies.h"
#include "Components/SkeletalMeshComponent.h"
#include "DANpcSimulationSubsystem.h"
#include "DASimulationSettings.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Infamy/DAInfamySubsystem.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "Weather/DAEnvironmentSenses.h"

namespace DANpcAttentionPrivate
{
	/** Above this speed the body counts as walking (smaller head turns). */
	constexpr float WalkingSpeed = 20.f;
}

FDANpcChooseWordsNative UDANpcAttentionComponent::OnChooseWordsNative;

UDANpcAttentionComponent::UDANpcAttentionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = 0.25f;
	// Only for the greeting multicast: there are no replicated properties.
	SetIsReplicatedByDefault(true);
}

ADASimulationNpc* UDANpcAttentionComponent::GetNpc() const
{
	return Cast<ADASimulationNpc>(GetOwner());
}

void UDANpcAttentionComponent::BeginPlay()
{
	Super::BeginPlay();
	const UDASimulationSettings* Settings = GetDefault<UDASimulationSettings>();
	const ADASimulationNpc* Npc = GetNpc();
	bCosmetic = GetNetMode() != NM_DedicatedServer;
	const bool bGreets = GetOwner() && GetOwner()->HasAuthority() && Settings->Greetings.bEnabled;
	const bool bGlances = bCosmetic && Settings->Glance.bEnabled;
	if (!Npc || (!bGreets && !bGlances))
	{
		SetComponentTickEnabled(false);
		return;
	}

	// Each body its own rolls, and checks spread over the interval so bodies spawned together don't all run at once.
	const uint64 IdBits = Npc->GetNpcId().IsValid() ? static_cast<uint64>(Npc->GetNpcId().Value) : static_cast<uint64>(GetUniqueID());
	Glance.Roll = static_cast<uint32>(IdBits * 2654435761ull) | 1u;
	const double Now = GetWorld()->GetTimeSeconds();
	NextGlanceTime = Now + FMath::FRand() * Settings->Glance.ThinkInterval;
	NextGreetTime = Now + FMath::FRand() * Settings->Greetings.CheckInterval;
	const float Interval = bGlances ? Settings->Glance.ThinkInterval : Settings->Greetings.CheckInterval;
	SetComponentTickInterval(FMath::Max(0.05f, FMath::Min(Interval, Settings->Greetings.CheckInterval)));
}

void UDANpcAttentionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ADASimulationNpc* Npc = GetNpc();
	UWorld* World = GetWorld();
	if (!Npc || !World)
	{
		return;
	}
	if (Npc->IsDead())
	{
		if (LookTarget.IsValid())
		{
			ApplyLookTarget(nullptr);
		}
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (bCosmetic && Now >= NextGlanceTime)
	{
		ThinkGlance(Now);
	}
	if (GetOwner()->HasAuthority() && Now >= NextGreetTime)
	{
		ThinkGreet(Now);
	}
}

// ---- Glance (client) ----

void UDANpcAttentionComponent::ThinkGlance(double Now)
{
	using namespace DANpcAttentionPrivate;
	FDANpcGlanceSettings Settings = GetDefault<UDASimulationSettings>()->Glance;
	NextGlanceTime = Now + Settings.ThinkInterval;
	if (!Settings.bEnabled)
	{
		if (LookTarget.IsValid())
		{
			ApplyLookTarget(nullptr);
		}
		return;
	}
	const ADASimulationNpc* Npc = GetNpc();
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!Npc || !GameState)
	{
		return;
	}

	const FVector Eye = Npc->GetPawnViewLocation();
	const FVector Here = Npc->GetActorLocation();
	const float Facing = static_cast<float>(Npc->GetActorRotation().Yaw);
	const float YawScale = Npc->GetVelocity().SizeSquared2D() > FMath::Square(WalkingSpeed) ? Settings.Look.WalkingYawScale : 1.f;
	Settings.NoticeRange *= UDAEnvironmentSensesSubsystem::GetSenses(this, Here).Sight;
	const double KeepRange = Settings.NoticeRange * 1.25;

	// Every player this machine knows of (the server knows all; a client those relevant to it). A handful at most.
	TArray<FDANpcGlanceCandidate, TInlineAllocator<8>> Candidates;
	TArray<APawn*, TInlineAllocator<8>> Pawns;
	double NearestLocal = TNumericLimits<double>::Max();
	for (APlayerState* Player : GameState->PlayerArray)
	{
		APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const double Distance = FVector::Dist(Pawn->GetActorLocation(), Here);
		if (Pawn->IsLocallyControlled())
		{
			NearestLocal = FMath::Min(NearestLocal, Distance);
		}
		if (Distance > KeepRange)
		{
			continue;
		}
		Candidates.Emplace(Player->GetPlayerId(), static_cast<float>(Distance), FDALookAtMath::AnglesTo(Eye, Facing, Pawn->GetPawnViewLocation()));
		Pawns.Add(Pawn);
	}

	const int32 Key = FDANpcGlance::Update(Glance, Candidates, Now, Settings, YawScale);
	AActor* Target = nullptr;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		if (Candidates[Index].Key == Key)
		{
			Target = Pawns[Index];
			break;
		}
	}
	if (Target != LookTarget.Get() || (Target && LimitsSentTo.Get() != GetLocomotion()))
	{
		ApplyLookTarget(Target);
	}

	// Far from this machine's player: nobody will see the head turn, so check less often.
	if (NearestLocal > Settings.SlowThinkDistance && Settings.SlowThinkDistance > 0.f)
	{
		NextGlanceTime = Now + FMath::Max(1.0, static_cast<double>(Settings.ThinkInterval));
	}
}

UDALocomotionAnimInstance* UDANpcAttentionComponent::GetLocomotion() const
{
	const ADASimulationNpc* Npc = GetNpc();
	const USkeletalMeshComponent* Mesh = Npc ? Npc->GetMesh() : nullptr;
	return Mesh ? Cast<UDALocomotionAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
}

void UDANpcAttentionComponent::ApplyLookTarget(AActor* Target)
{
	LookTarget = Target;
	if (UDALocomotionAnimInstance* Anim = GetLocomotion())
	{
		// The anim instance is replaced when the body's look changes (OnRep_Archetype), so send the limits again then.
		if (LimitsSentTo.Get() != Anim)
		{
			Anim->SetLookAtLimits(GetDefault<UDASimulationSettings>()->Glance.Look);
			LimitsSentTo = Anim;
		}
		Anim->SetLookTarget(Target);
	}
}

bool UDANpcAttentionComponent::GetLookAngles(float& HeadYaw, float& HeadPitch, float& EyeYaw, float& EyePitch) const
{
	HeadYaw = HeadPitch = EyeYaw = EyePitch = 0.f;
	const ADASimulationNpc* Npc = GetNpc();
	const AActor* Target = LookTarget.Get();
	if (!Npc || !Target)
	{
		return false;
	}
	const APawn* TargetPawn = Cast<APawn>(Target);
	const FVector Point = TargetPawn ? TargetPawn->GetPawnViewLocation() : Target->GetActorLocation();
	const FDALookAngles Desired = FDALookAtMath::AnglesTo(Npc->GetPawnViewLocation(), static_cast<float>(Npc->GetActorRotation().Yaw), Point);
	FDALookAngles Head;
	FDALookAngles Eyes;
	FDALookAtMath::Split(Desired, GetDefault<UDASimulationSettings>()->Glance.Look, 1.f, Head, Eyes);
	HeadYaw = Head.Yaw;
	HeadPitch = Head.Pitch;
	EyeYaw = Eyes.Yaw;
	EyePitch = Eyes.Pitch;
	return true;
}

FText UDANpcAttentionComponent::GetActiveBark() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < BarkUntil ? Bark : FText::GetEmpty();
}

// ---- Greeting (server) ----

APlayerState* UDANpcAttentionComponent::FindGreetTarget(double Now, int64& OutPersonKey) const
{
	OutPersonKey = 0;
	const FDANpcGreetingTuning& Tuning = GetDefault<UDASimulationSettings>()->Greetings;
	const ADASimulationNpc* Npc = GetNpc();
	UWorld* World = GetWorld();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Npc || !World || !Sim)
	{
		return nullptr;
	}
	const FVector Eye = Npc->GetPawnViewLocation();
	const float Facing = static_cast<float>(Npc->GetActorRotation().Yaw);

	struct FCandidate
	{
		double Distance;
		APlayerState* Player;
		const APawn* Pawn;
		int64 Key;
	};
	TArray<FCandidate, TInlineAllocator<8>> Candidates;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		APlayerState* Player = Controller ? Controller->PlayerState.Get() : nullptr;
		if (!Pawn || !Player)
		{
			continue;
		}
		const double Distance = FVector::Dist(Pawn->GetActorLocation(), Npc->GetActorLocation());
		if (Distance > Tuning.GreetRadius)
		{
			continue;
		}
		if (FMath::Abs(FDALookAtMath::AnglesTo(Eye, Facing, Pawn->GetPawnViewLocation()).Yaw) > Tuning.GreetHalfAngle)
		{
			continue;
		}
		// The same person number NPC memory uses, so cooldowns and opinions follow the player across reconnects.
		const int64 Key = Sim->GetPlayerPerson(Player).Id;
		if (Key <= 0 || !Cooldowns.CanGreet(Key, Now))
		{
			continue;
		}
		Candidates.Add({ Distance, Player, Pawn, Key });
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Distance < B.Distance; });

	FCollisionQueryParams Params(SCENE_QUERY_STAT(DANpcGreetSight), false, Npc);
	int32 Traces = 0;
	for (const FCandidate& Candidate : Candidates)
	{
		if (Tuning.bNeedLineOfSight)
		{
			// At most two traces per check: the nearest two candidates.
			if (++Traces > 2)
			{
				break;
			}
			Params.ClearIgnoredSourceObjects();
			Params.AddIgnoredActor(Npc);
			Params.AddIgnoredActor(Candidate.Pawn);
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Eye, Candidate.Pawn->GetPawnViewLocation(), ECC_Visibility, Params))
			{
				continue;
			}
		}
		OutPersonKey = Candidate.Key;
		return Candidate.Player;
	}
	return nullptr;
}

void UDANpcAttentionComponent::ThinkGreet(double Now)
{
	const FDANpcGreetingTuning& Tuning = GetDefault<UDASimulationSettings>()->Greetings;
	NextGreetTime = Now + Tuning.CheckInterval;
	if (!Tuning.bEnabled || Now < Cooldowns.NextAnyTime)
	{
		return;
	}
	const ADASimulationNpc* Npc = GetNpc();
	UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(this);
	if (!Npc || !Sim || !Sim->IsSimulationRunning())
	{
		return;
	}
	const FDANpcRecord* Record = Sim->GetSimulation().FindNpc(Npc->GetNpcId());
	if (!Record || !Record->IsAlive())
	{
		return;
	}
	int64 PersonKey = 0;
	APlayerState* Player = FindGreetTarget(Now, PersonKey);
	if (!Player)
	{
		return;
	}
	if (FMath::FRand() >= Tuning.GreetChance)
	{
		// Not this time: and not again for this player until their cooldown ends, or every check would roll again.
		Cooldowns.Note(PersonKey, Now, false, Tuning);
		return;
	}

	// Everything the choice reads is server state: the record (truth), its memories (belief) and the infamy ledger.
	FDANpcGreetingContext Context;
	Context.Needs = Record->Needs;
	Context.Action = Record->Action;
	Context.bGrieving = FDANpcGreetingRules::IsGrieving(*Record, Sim->GetSimTimeSeconds(), Tuning);
	Context.Opinion = FDANpcGreetingRules::OpinionOf(*Record, FDAPersonRef::FromPlayer(PersonKey), Tuning);
	if (const UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
	{
		Context.Infamy = Infamy->GetInfamyTier(Player);
	}
	const FDANpcGreetingChoice Choice = FDANpcGreetingRules::Choose(Context, Tuning, FDANpcGreetingRules::MakeSeed(Record->Id.Value, PersonKey, GreetCount++));
	Cooldowns.Note(PersonKey, Now, true, Tuning);
	if (Choice.Kind != EDANpcGreeting::None)
	{
		MulticastGreet(Choice.Kind, Choice.Line, Player);
	}
}

void UDANpcAttentionComponent::MulticastGreet_Implementation(EDANpcGreeting Greeting, uint8 Line, APlayerState* Player)
{
	if (!bCosmetic)
	{
		return; // A dedicated server shows nothing.
	}
	const ADASimulationNpc* Npc = GetNpc();
	UWorld* World = GetWorld();
	if (!Npc || !World || Npc->IsDead())
	{
		return;
	}
	const UDASimulationSettings* Settings = GetDefault<UDASimulationSettings>();
	const double Now = World->GetTimeSeconds();

	// Hold the greeted player's gaze for a moment.
	if (Player && Player->GetPawn())
	{
		FDANpcGlance::Force(Glance, Player->GetPlayerId(), Now, Settings->Glance.GreetLookSeconds);
		NextGlanceTime = Now;
	}

	FText Words = FDANpcGreetingRules::GetLine(Greeting, Line);
	OnChooseWordsNative.Broadcast(*Npc, Greeting, Player, Words);
	if (!Words.IsEmpty())
	{
		Bark = Words;
		BarkUntil = Now + Settings->Greetings.BarkSeconds;
	}

	// The gesture hook: a clip for this kind of greeting, if one is set and fits the body.
	for (const FDANpcGreetingGesture& Gesture : Settings->Greetings.Gestures)
	{
		if (Gesture.Greeting != Greeting || Gesture.Clip.IsNull())
		{
			continue;
		}
		UDALocomotionAnimInstance* Anim = GetLocomotion();
		UAnimSequenceBase* Clip = Anim ? Gesture.Clip.LoadSynchronous() : nullptr;
		if (Clip && !Anim->IsPlayingAction() && FDASmoothBodies::CanPlayOn(Clip, Npc->GetMesh()->GetSkeletalMeshAsset()))
		{
			Anim->PlayAction(Clip);
		}
		break;
	}

	OnGreeted.Broadcast(Greeting, Player, Words);
}
