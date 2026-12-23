// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADeathReplay.h"
#include "Containers/RingBuffer.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "DACombatRecorderSubsystem.generated.h"

class ADAPlayerState;
class UAbilitySystemComponent;

/** The parts of a fighter's state a blow changes. Read before a hit is settled, compared after. */
struct DAGAMEPLAY_API FDAFighterVitals
{
	float Health = 0.f;
	float Shield = 0.f;
	float Stamina = 0.f;

	static FDAFighterVitals Read(const UAbilitySystemComponent& ASC);
};

/** Where a body was, in world time and space. */
struct FDABodySample
{
	double Time = 0.0;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	EDAReplayPose Pose = EDAReplayPose::None;
};

/**
 * The server's short memory of every fight: where each player and everyone fighting one was, and every blow a player
 * took, for the last FDADeathReplaySettings::BufferSeconds. When a player goes down their record is cut out and held;
 * if they die it is sent to them, if they are helped up it is dropped.
 *
 * Anti-cheat (PR 190) should read positions from here rather than keep its own: GetHistory is what lag compensation
 * and ValidateHit need, though rewinding wants a finer SampleSeconds over the last 200 ms than a replay does.
 */
UCLASS()
class DAGAMEPLAY_API UDACombatRecorderSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients and while the recorder is switched off. */
	static UDACombatRecorderSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** FDACombatHits::ServerApply reports every hit here once it is settled. Keeps those that reached for a player. */
	static void ServerReportHit(const UAbilitySystemComponent& SourceASC, const UAbilitySystemComponent& TargetASC, const FDACombatHit& Hit,
		EDACombatHitOutcome Outcome, const FDAFighterVitals& Before, float Damage, bool bCritical, const FDADamageBreakdown& Maths);

	/** Victim just ran out of health: their replay ends now. */
	void MarkDowned(const AActor& Victim);

	/** Victim is dead, and gets their replay if the zone's rules allow. bWasDowned: it ended when they went down, not now. */
	void NotifyDied(AActor& Victim, AActor* Killer, bool bWasDowned);

	/** For deathwards (PR 191): what became of Victim's. Call before NotifyDied. */
	void NoteDeathward(const AActor& Victim, EDAReplayDeathward Result);

	/** One blow as the recorder keeps it. Times and places in What are filled in when a replay is cut. */
	struct FRecordedHit
	{
		double Time = 0.0;
		TObjectKey<AActor> Attacker;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		bool bByPlayer = false;
		/** The victim's machine had been sent the attacker's body. */
		bool bSeen = true;
		FDAReplayHit What;
	};
	void RecordHit(const AActor& Victim, AActor* Attacker, FRecordedHit&& Hit);

	/** Adds one position for every player and everyone fighting one, and forgets what is too old. */
	void SampleBodies();

	/** Victim's record for the seconds up to End. */
	FDADeathReplay BuildReplay(const AActor& Victim, double End) const;

	/** Actor's recorded positions, oldest first; null if none are kept. */
	const TRingBuffer<FDABodySample>* GetHistory(const AActor* Actor) const;

private:
	struct FBody
	{
		FText Name;
		bool bPlayer = false;
		double LastInvolved = 0.0;
		TRingBuffer<FDABodySample> Samples;
		TRingBuffer<FRecordedHit> Hits;

		// A death in progress.
		TOptional<double> DownedAt;
		TOptional<FDADeathReplay> Held;
		EDAReplayDeathward Deathward = EDAReplayDeathward::NotCarried;
		bool bKilledByPlayer = false;
		TWeakObjectPtr<ADAPlayerState> SendTo;
	};

	FBody& FindOrAddBody(const AActor& Actor);
	static void AddSample(FBody& Body, const AActor& Actor, double Now);
	/** Cuts out the records of the newly downed and sends those of the dead. Waits for the tick so the last blow is in. */
	void SettleDeaths();

	TMap<TObjectKey<AActor>, FBody> Bodies;
	double NextSampleTime = 0.0;
};
