// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DASkillSubsystem.generated.h"

class AActor;

/**
 * Server-side skill plumbing: saves each player's skills in their file (player section "DASkills") and works out
 * how hard a weapon target is for the challenge rule. Gains themselves happen on UDASkillComponent.
 */
UCLASS()
class DAGAMEPLAY_API UDASkillSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The world's skill subsystem on the server, or null (clients have none). */
	static UDASkillSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/**
	 * How hard Target is to train a weapon skill on, on the same scale as skill levels. A player target (with
	 * bRatePlayerTargetsBySkill) is rated by their best combat skill plus their gear (FDAPowerRating::PlayerChallenge).
	 * Anything else: the target's max health x ChallengePerTargetHealth, or a provider (for example one reading enemy
	 * definitions' Level) replaces that. Below 0 = unknown, which counts as fair.
	 */
	float GetTargetChallenge(const AActor* Target) const;

	using FTargetChallengeProvider = TFunction<float(const AActor& /*Target*/)>;

	/** Replaces how non-player weapon targets are rated. Pass an empty function to go back to max health. */
	void SetTargetChallengeProvider(FTargetChallengeProvider Provider) { TargetChallengeProvider = MoveTemp(Provider); }

private:
	FTargetChallengeProvider TargetChallengeProvider;
};
