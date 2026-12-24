// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DAChronicle.h"
#include "DAChronicleSubsystem.generated.h"

/**
 * Server-authoritative Living Chronicle world subsystem.
 * Records major player, guild, and world feats, persists them under world section "DAChronicle",
 * and supplies story lines to NPC dialogue so NPCs speak of real player-made history.
 */
UCLASS()
class DASIMULATION_API UDAChronicleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAChronicleSubsystem* GetServer(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Chronicle")
	int64 RecordFeat(EDAChronicleKind Kind, const FString& ActorName, const FString& SubjectName,
		FName Region, FName FactionId, bool bMilestone = false);

	UFUNCTION(BlueprintPure, Category = "Chronicle")
	TArray<FDAChronicleEntry> QueryRecentEntries(FName Region = NAME_None, FName FactionId = NAME_None, int32 MaxCount = 8) const;

	TArray<FString> GetRecentStoriesForNpc(FName Region, FName FactionId, int32 MaxCount = 2) const;

	const FDAChronicleLog& GetLog() const { return Log; }

private:
	FDAChronicleLog Log;
	TArray<IConsoleObject*> ConsoleCommands;
};
