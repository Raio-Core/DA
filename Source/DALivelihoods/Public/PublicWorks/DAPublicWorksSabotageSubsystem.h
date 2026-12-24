// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAPublicWorksSabotageSubsystem.generated.h"

class ADAPlayerState;
class ADAPublicWorkSite;
class AGameModeBase;
class APlayerController;
class APlayerState;
class UDAPublicWorksSabotageComponent;
class UDAPublicWorksSubsystem;
struct FDAPublicWorkDefinitionData;

/** Every finished attempt, after the world applied it (logs, village tells, rumours, quests). */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnPublicWorkSabotageNative, const FDAPublicWorkSabotageReport& /*Report*/);

/**
 * Where sabotage crimes go. The justice system (witness law, PRs 68/208/211) sets this to record a crime with
 * UDAInfamySubsystem::RecordCrime(Offender, nullptr, 0, <crime kind for Report.Crime>, Report.Harm, Report.Location) and
 * to add SuggestedInfamy. Called for crimes only: identified, noticed, and (with bReportUnseenCrimes) unseen ones.
 * Offender may be null if the player left in the same frame.
 */
using FDAPublicWorkSabotageCrimeSink = TFunction<void(const FDAPublicWorkSabotageReport& /*Report*/, const APlayerState* /*Offender*/)>;

/**
 * Sabotage of public works outside sieges, on the server only.
 *
 * A player asks through UDAPublicWorksSabotageComponent with intent only. The server checks the law (zone tier, the
 * faction whose land it is, the guild holding the territory, a running siege), the kind's rules (which works, tools,
 * poison), reach, the daily harm limit and the save state, then times the attempt: the saboteur must stay in reach.
 * When it finishes, the scene is read from the world (light, weather, who is about, how alert the village is, the
 * work's material and soundness), both contests are judged (FDAPublicWorksSabotage), and the result is applied to the
 * works (integrity, pledged goods, jams, poison, hidden weakness), to faction standing, to the villagers' Safety, and
 * reported to the law through the crime sink.
 *
 * A timer lets villagers clear jams, cleanse poison and find hidden weakening, and keeps each work's overlay on the
 * works ledger current. Saved as the "DAPublicWorksSabotage" world section.
 * Settings: Project Settings > Game > DarkAge Public Works Sabotage.
 */
UCLASS()
class DALIVELIHOODS_API UDAPublicWorksSabotageSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAPublicWorksSabotageSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	// ---- Player requests (UDAPublicWorksSabotageComponent calls these) ----

	/** Checks and starts an attempt. OutSeconds is how long it takes. Started is the only success. */
	EDAPublicWorkSabotageResult StartAttempt(ADAPlayerState& Player, ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind, float Care, FName TakeItem,
		float& OutSeconds);

	/** Stops Player's running attempt, if any. Nothing happens to the work. */
	void CancelAttempt(ADAPlayerState& Player);

	// ---- Server C++ ----

	/** How the law reads Player sabotaging Site now (for UI hints and the checks). */
	FDAPublicWorkSabotageLaw GetLawFor(const ADAPlayerState& Player, const ADAPublicWorkSite& Site) const;

	/** One pass of villager reactions and overlays. Runs on a timer; public for admin and tests with a world. */
	void RunPass();

	/** Where crimes go (see FDAPublicWorkSabotageCrimeSink). Empty = nowhere but OnSabotageNative and the log. */
	void SetCrimeSink(FDAPublicWorkSabotageCrimeSink InSink) { CrimeSink = MoveTemp(InSink); }

	const FDAPublicWorksSabotage& GetLedger() const { return Ledger; }
	const FDAPublicWorkSabotageRules& GetRules() const { return Rules; }

	FDAOnPublicWorkSabotageNative OnSabotageNative;

private:
	struct FAttempt
	{
		TWeakObjectPtr<ADAPlayerState> Player;
		TWeakObjectPtr<ADAPublicWorkSite> Site;
		EDAPublicWorkSabotageKind Kind = EDAPublicWorkSabotageKind::Smash;
		float Care = 0.5f;
		FName TakeItem;
		double FinishAtSeconds = 0.0;
	};

	/** Everything that must hold to start, and still hold to finish. */
	EDAPublicWorkSabotageResult Check(ADAPlayerState& Player, ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind, FName TakeItem,
		FDAPublicWorkSabotageLaw& OutLaw) const;

	/** The scene and the saboteur, read from the world now. */
	FDAPublicWorkSabotageContext BuildContext(const ADAPlayerState& Player, const ADAPublicWorkSite& Site, const FDAPublicWorkDefinitionData& Definition,
		EDAPublicWorkSabotageKind Kind, float Care, const FDAPublicWorkSabotageLaw& Law) const;

	void CheckAttempts();
	void FinishAttempt(const FAttempt& Attempt);
	void ApplyOutcome(ADAPlayerState& Player, ADAPublicWorkSite& Site, const FDAPublicWorkDefinitionData& Definition, const FDAPublicWorkSabotageLaw& Law,
		const FDAPublicWorkSabotageContext& Context, FName TakeItem);

	/** Which pile a theft takes from: the item named, coin ("Coin"), or the biggest item pile. None + bOutCoin false = nothing. */
	FName ResolveTakeItem(FName WorkId, FName TakeItem, bool& bOutCoin) const;

	void ShakeVillagers(FName Region, float SafetyLoss) const;
	void PushOverlay(FName WorkId);
	void PushAllOverlays();
	void Notify(ADAPlayerState* Player, FName WorkId, EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageResult Result,
		EDAPublicWorkSabotageDetection Detection = EDAPublicWorkSabotageDetection::Unseen, float Seconds = 0.f) const;

	double NowWorldHours() const;
	bool IsEnabled() const;
	UDAPublicWorksSabotageComponent* EnsureComponent(APlayerState* PlayerState);
	void HandlePostLogin(AGameModeBase* GameMode, APlayerController* Controller);

	FDAPublicWorksSabotage Ledger;
	FDAPublicWorkSabotageRules Rules;
	FDAPublicWorkSabotageCrimeSink CrimeSink;
	TArray<FAttempt> Attempts;
	/** Real seconds of each player's last attempt, by player key (spam guard). */
	TMap<FString, double> LastAttemptSeconds;
	/** Works that have an overlay on the works ledger now, so a cleared one is reset. */
	TSet<FName> OverlaidWorks;
	FTimerHandle PassTimer;
	FTimerHandle AttemptTimer;
	FDelegateHandle PostLoginHandle;
};
