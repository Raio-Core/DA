// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatRecorderSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Combat/DACombatTuning.h"
#include "Combat/DADeathReplayComponent.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DACombatRecorderPrivate
{
	/** How far off an attacker the victim couldn't see is drawn: only the direction is true. */
	constexpr double UnseenDistance = 1000.0;

	EDAReplayPose PoseOf(const AActor& Actor)
	{
		const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Actor);
		if (!ASC)
		{
			return EDAReplayPose::None;
		}
		return ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dodging) ? EDAReplayPose::Dodging
			: ASC->HasMatchingGameplayTag(DAGameplayTags::State_Blocking) ? EDAReplayPose::Guarding
			: ASC->HasMatchingGameplayTag(DAGameplayTags::State_Attacking) ? EDAReplayPose::Attacking
			: EDAReplayPose::None;
	}

	uint16 ToMs(double Seconds)
	{
		return static_cast<uint16>(FMath::Clamp<int64>(FMath::RoundToInt64(Seconds * 1000.0), 0, MAX_uint16));
	}

	int16 ToCm(double Offset)
	{
		return static_cast<int16>(FMath::Clamp<int64>(FMath::RoundToInt64(Offset), MIN_int16, MAX_int16));
	}

	const ADAPlayerState* PlayerOf(const AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn ? Pawn->GetPlayerState<ADAPlayerState>() : nullptr;
	}
}

FDAFighterVitals FDAFighterVitals::Read(const UAbilitySystemComponent& ASC)
{
	FDAFighterVitals Out;
	if (const UDAAttributeSet* Attributes = ASC.GetSet<UDAAttributeSet>())
	{
		Out.Health = Attributes->GetHealth();
		Out.Shield = Attributes->GetShield();
		Out.Stamina = Attributes->GetStamina();
	}
	return Out;
}

UDACombatRecorderSubsystem* UDACombatRecorderSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World && World->GetNetMode() != NM_Client && FDADeathReplaySettings::Get().bEnabled
		? World->GetSubsystem<UDACombatRecorderSubsystem>() : nullptr;
}

bool UDACombatRecorderSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UDACombatRecorderSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDACombatRecorderSubsystem, STATGROUP_Tickables);
}

void UDACombatRecorderSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (GetServer(this) != this)
	{
		Bodies.Reset();
		return;
	}
	SettleDeaths();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextSampleTime)
	{
		NextSampleTime = Now + FDADeathReplaySettings::Get().SampleSeconds;
		SampleBodies();
	}
}

// ---- Recording ----

UDACombatRecorderSubsystem::FBody& UDACombatRecorderSubsystem::FindOrAddBody(const AActor& Actor)
{
	const TObjectKey<AActor> Key(&Actor);
	if (FBody* Known = Bodies.Find(Key))
	{
		return *Known;
	}
	FBody& Body = Bodies.Add(Key);
	if (const ADAPlayerState* Player = DACombatRecorderPrivate::PlayerOf(&Actor))
	{
		Body.bPlayer = true;
		Body.Name = FText::FromString(Player->GetPlayerName());
	}
	return Body;
}

void UDACombatRecorderSubsystem::AddSample(FBody& Body, const AActor& Actor, double Now)
{
	FDABodySample Sample;
	Sample.Time = Now;
	Sample.Location = Actor.GetActorLocation();
	Sample.Yaw = static_cast<float>(Actor.GetActorRotation().Yaw);
	Sample.Pose = DACombatRecorderPrivate::PoseOf(Actor);
	Body.Samples.Add(Sample);
}

void UDACombatRecorderSubsystem::SampleBodies()
{
	const UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const double Oldest = Now - FDADeathReplaySettings::Get().BufferSeconds;

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Player = It->Get();
		if (const APawn* Pawn = Player ? Player->GetPawn() : nullptr)
		{
			FindOrAddBody(*Pawn).LastInvolved = Now;
		}
	}
	for (auto It = Bodies.CreateIterator(); It; ++It)
	{
		FBody& Body = It.Value();
		while (!Body.Samples.IsEmpty() && Body.Samples.First().Time < Oldest)
		{
			Body.Samples.PopFront();
		}
		while (!Body.Hits.IsEmpty() && Body.Hits.First().Time < Oldest)
		{
			Body.Hits.PopFront();
		}
		// A body that is gone, or an enemy that left the fight, stays until its last moments are too old to matter.
		if (Body.LastInvolved < Oldest)
		{
			It.RemoveCurrent();
		}
		else if (const AActor* Actor = It.Key().ResolveObjectPtr())
		{
			AddSample(Body, *Actor, Now);
		}
	}
}

void UDACombatRecorderSubsystem::ServerReportHit(const UAbilitySystemComponent& SourceASC, const UAbilitySystemComponent& TargetASC,
	const FDACombatHit& Hit, EDACombatHitOutcome Outcome, const FDAFighterVitals& Before, float Damage, bool bCritical, const FDADamageBreakdown& Maths)
{
	using namespace DACombatRecorderPrivate;
	const APawn* Victim = Cast<APawn>(TargetASC.GetAvatarActor());
	UDACombatRecorderSubsystem* Recorder = PlayerOf(Victim) ? GetServer(Victim) : nullptr;
	if (!Recorder)
	{
		return;
	}
	switch (Outcome)
	{
	case EDACombatHitOutcome::NoTarget:
	case EDACombatHitOutcome::Executed: // They went down before this: the replay is already cut.
		return;
	case EDACombatHitOutcome::Avoided:
		if (!TargetASC.HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable))
		{
			return; // A partymate's swing, not a dodge.
		}
		break;
	case EDACombatHitOutcome::Hit:
		if (Damage <= 0.f)
		{
			return; // The season's rules let these players do each other no harm.
		}
		break;
	default:
		break;
	}

	AActor* Attacker = SourceASC.GetAvatarActor();
	const ADAPlayerState* AttackingPlayer = PlayerOf(Attacker);
	const FDAFighterVitals After = FDAFighterVitals::Read(TargetASC);

	FRecordedHit Record;
	Record.Time = Recorder->GetWorld()->GetTimeSeconds();
	Record.From = Attacker ? Attacker->GetActorLocation() : Hit.Origin;
	Record.To = Victim->GetActorLocation();
	Record.bByPlayer = AttackingPlayer != nullptr;
	if (AttackingPlayer)
	{
		// The engine's own test for whether a body is sent to a player.
		if (const APlayerController* Viewer = Cast<APlayerController>(Victim->GetController()))
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			Viewer->GetPlayerViewPoint(ViewLocation, ViewRotation);
			Record.bSeen = Attacker->IsNetRelevantFor(Viewer, Victim, ViewLocation);
		}
	}

	FDAReplayHit& What = Record.What;
	What.Outcome = static_cast<uint8>(Outcome);
	What.AttackerName = AttackingPlayer ? FText::FromString(AttackingPlayer->GetPlayerName()) : Hit.AttackerName;
	What.AttackName = Hit.AttackName;
	What.bHasWeapon = Hit.WeaponKind.IsSet();
	What.Weapon = Hit.WeaponKind.Get(EDAWeaponKind::Unarmed);
	What.bHeavy = Hit.bHeavy;
	What.bCritical = bCritical;
	What.bPastGuardArc = !FDACombatRules::IsInGuardArc(Record.To, Victim->GetActorForwardVector(), Hit.Origin,
		FDACombatTuningSettings::Get(Hit.Tuning).GuardArcDegrees);
	FGameplayTagContainer Tags;
	TargetASC.GetOwnedGameplayTags(Tags);
	What.Armour = FDAWeaponRules::ArmourFromTags(Tags);
	What.Maths = Maths;
	What.Damage = Damage;
	What.Absorbed = FMath::Max(0.f, Before.Shield - After.Shield);
	What.HealthBefore = Before.Health;
	What.HealthAfter = After.Health;
	What.StaminaBefore = Before.Stamina;
	What.StaminaAfter = After.Stamina;
	Recorder->RecordHit(*Victim, Attacker, MoveTemp(Record));
}

void UDACombatRecorderSubsystem::RecordHit(const AActor& Victim, AActor* Attacker, FRecordedHit&& Hit)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Attacker)
	{
		Hit.Attacker = TObjectKey<AActor>(Attacker);
		FBody& Striker = FindOrAddBody(*Attacker);
		Striker.LastInvolved = Now;
		if (!Striker.bPlayer)
		{
			Striker.Name = Hit.What.AttackerName;
		}
		if (Striker.Samples.IsEmpty())
		{
			AddSample(Striker, *Attacker, Now);
		}
	}
	// Looked up second: adding the attacker can move the map's entries.
	FBody& Body = FindOrAddBody(Victim);
	Body.LastInvolved = Now;
	Body.Hits.Add(MoveTemp(Hit));
}

const TRingBuffer<FDABodySample>* UDACombatRecorderSubsystem::GetHistory(const AActor* Actor) const
{
	const FBody* Body = Bodies.Find(TObjectKey<AActor>(Actor));
	return Body ? &Body->Samples : nullptr;
}

// ---- Dying ----

void UDACombatRecorderSubsystem::MarkDowned(const AActor& Victim)
{
	FBody& Body = FindOrAddBody(Victim);
	Body.DownedAt = GetWorld()->GetTimeSeconds();
	Body.Held.Reset(); // One from an earlier fall they were helped up from.
	Body.Deathward = EDAReplayDeathward::NotCarried;
	Body.SendTo.Reset();
}

void UDACombatRecorderSubsystem::NoteDeathward(const AActor& Victim, EDAReplayDeathward Result)
{
	FindOrAddBody(Victim).Deathward = Result;
}

void UDACombatRecorderSubsystem::NotifyDied(AActor& Victim, AActor* Killer, bool bWasDowned)
{
	const APawn* Pawn = Cast<APawn>(&Victim);
	ADAPlayerState* Player = Pawn ? Pawn->GetPlayerState<ADAPlayerState>() : nullptr;
	if (!Player)
	{
		return;
	}
	FBody& Body = FindOrAddBody(Victim);
	if (!bWasDowned || !Body.DownedAt.IsSet())
	{
		const EDAReplayDeathward Deathward = Body.Deathward;
		MarkDowned(Victim);
		Body.Deathward = Deathward;
	}

	const ADAPlayerState* Slayer = UDAZoneRiskSubsystem::ResolvePlayerState(Killer);
	const bool bKilledByPlayer = Slayer && Slayer != Player;
	const UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this);
	const EDAZoneRiskTier Tier = Zones ? Zones->GetZoneAt(Victim.GetActorLocation()).Tier : EDAZoneRiskTier::Safe;
	if (FDADeathReplaySettings::Get().Allows(Tier, bKilledByPlayer))
	{
		Body.SendTo = Player;
		Body.bKilledByPlayer = bKilledByPlayer;
	}
}

void UDACombatRecorderSubsystem::SettleDeaths()
{
	for (TPair<TObjectKey<AActor>, FBody>& Pair : Bodies)
	{
		FBody& Body = Pair.Value;
		const AActor* Victim = Body.DownedAt.IsSet() ? Pair.Key.ResolveObjectPtr() : nullptr;
		if (Victim && !Body.Held.IsSet())
		{
			Body.Held = BuildReplay(*Victim, Body.DownedAt.GetValue());
		}
		ADAPlayerState* Player = Body.SendTo.Get();
		if (!Player || !Body.Held.IsSet())
		{
			continue;
		}
		FDADeathReplay& Replay = Body.Held.GetValue();
		Replay.bKilledByPlayer = Body.bKilledByPlayer;
		Replay.Deathward = Body.Deathward;
		// A death nobody struck a blow for (starved, an admin's command) has nothing to explain.
		if (!Replay.Hits.IsEmpty())
		{
			if (UDADeathReplayComponent* Receiver = Player->GetDeathReplayComponent())
			{
				Receiver->ClientReceiveReplay(Replay);
			}
		}
		Body.Held.Reset();
		Body.DownedAt.Reset();
		Body.SendTo.Reset();
	}
}

FDADeathReplay UDACombatRecorderSubsystem::BuildReplay(const AActor& Victim, double End) const
{
	using namespace DACombatRecorderPrivate;
	const FDADeathReplaySettings& Settings = FDADeathReplaySettings::Get();
	FDADeathReplay Replay;
	const TObjectKey<AActor> VictimKey(&Victim);
	const FBody* Dead = Bodies.Find(VictimKey);
	if (!Dead)
	{
		return Replay;
	}

	TArray<const FRecordedHit*> Hits;
	double Start = End;
	for (const FRecordedHit& Hit : Dead->Hits)
	{
		if (Hit.Time <= End && Hit.Time >= End - Settings.BufferSeconds)
		{
			Hits.Add(&Hit);
			Start = FMath::Min(Start, Hit.Time);
		}
	}
	if (Hits.Num() > Settings.MaxHits)
	{
		Hits.RemoveAt(0, Hits.Num() - Settings.MaxHits);
	}
	for (const FDABodySample& Sample : Dead->Samples)
	{
		if (Sample.Time <= End)
		{
			Replay.Centre = Sample.Location;
			Start = FMath::Min(Start, Sample.Time);
		}
	}
	if (!Hits.IsEmpty())
	{
		Replay.Centre = Hits.Last()->To;
	}
	Start = FMath::Max(Start, End - Settings.BufferSeconds);
	Replay.Seconds = static_cast<float>(End - Start);

	// The dead first, then whoever struck last. A player is shown only from the first blow the victim could see them strike.
	struct FShown
	{
		const FBody* Body = nullptr;
		double Since = 0.0;
	};
	TArray<TObjectKey<AActor>> Order = { VictimKey };
	TMap<TObjectKey<AActor>, FShown> Shown;
	Shown.Add(VictimKey, FShown{ Dead, Start });
	for (int32 Index = Hits.Num() - 1; Index >= 0; --Index)
	{
		const FRecordedHit& Hit = *Hits[Index];
		const FBody* Attacker = Hit.bSeen && Hit.Attacker != VictimKey ? Bodies.Find(Hit.Attacker) : nullptr;
		if (!Attacker)
		{
			continue;
		}
		if (FShown* Known = Shown.Find(Hit.Attacker))
		{
			Known->Since = Hit.bByPlayer ? Hit.Time : Known->Since;
		}
		else if (Order.Num() < Settings.MaxBodies)
		{
			Order.Add(Hit.Attacker);
			Shown.Add(Hit.Attacker, FShown{ Attacker, Hit.bByPlayer ? Hit.Time : Start });
		}
	}
	const FVector Centre = Replay.Centre;
	for (const TObjectKey<AActor>& Key : Order)
	{
		const FShown& Entry = Shown.FindChecked(Key);
		FDAReplayBody& Out = Replay.Bodies.AddDefaulted_GetRef();
		Out.Name = Entry.Body->Name;
		for (const FDABodySample& Sample : Entry.Body->Samples)
		{
			if (Sample.Time >= Entry.Since && Sample.Time <= End)
			{
				FDAReplayStep& Step = Out.Steps.AddDefaulted_GetRef();
				Step.TimeMs = ToMs(Sample.Time - Start);
				Step.X = ToCm(Sample.Location.X - Centre.X);
				Step.Y = ToCm(Sample.Location.Y - Centre.Y);
				Step.Yaw = FRotator::CompressAxisToByte(Sample.Yaw);
				Step.Pose = Sample.Pose;
			}
		}
	}

	for (const FRecordedHit* Hit : Hits)
	{
		FDAReplayHit& Out = Replay.Hits.Add_GetRef(Hit->What);
		FVector From = Hit->From;
		if (!Hit->bSeen)
		{
			Out.AttackerName = FText::GetEmpty();
			From = Hit->To + (Hit->From - Hit->To).GetSafeNormal2D() * UnseenDistance;
		}
		if (Hit->bByPlayer && !Settings.bTellPlayerAttackersNumbers)
		{
			Out.Maths.Base = 0.f;
			Out.Maths.Roll = 1.f;
			Out.Maths.Critical = 1.f;
		}
		Out.TimeMs = ToMs(Hit->Time - Start);
		Out.From = FVector2f(FVector2D(From - Centre));
		Out.To = FVector2f(FVector2D(Hit->To - Centre));
	}
	return Replay;
}
