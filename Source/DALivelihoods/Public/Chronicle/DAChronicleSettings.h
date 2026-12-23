// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Territory/DATerritoryTypes.h"
#include "World/DAChronicle.h"
#include "DAChronicleSettings.generated.h"

/** A deed ready to be written into the Chronicle, before anyone looked up where it happened. */
struct DALIVELIHOODS_API FDAChronicleFeat
{
	EDAChronicleKind Kind = EDAChronicleKind::HeroicFeat;
	FString Actor;
	FString Subject;
	bool bMilestone = false;
};

/** Which deeds the townsfolk remember. Pure rules, so they can be tested without a world. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAChronicleRules
{
	GENERATED_BODY()

	/** Off = nothing new is written. Old stories are still saved and still told. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle")
	bool bEnabled = true;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle")
	bool bRecordBossKills = true;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle")
	bool bRecordBountyClaims = true;

	/** A guild taking unowned land. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle")
	bool bRecordTerritoryClaims = true;

	/** How a siege ended, whoever won. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle")
	bool bRecordSieges = true;

	/** Kinds that are kept longest: they are forgotten only once nothing else is left to forget. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle")
	TArray<EDAChronicleKind> MilestoneKinds = {EDAChronicleKind::BossSlain, EDAChronicleKind::KeepFallen, EDAChronicleKind::WarWon};

	/**
	 * The same deed by the same people is written once in this many world hours, so farming one boss or claiming and
	 * dropping the same land cannot push everyone else's stories out. 0 = write every one.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chronicle", meta = (ClampMin = "0.0", Units = "Hours"))
	float RepeatQuietWorldHours = 72.f;

	/** "Aldric", "Aldric and another" or "Aldric and 3 others". Empty if Lead is empty. */
	static FString DescribeParty(const FString& Lead, int32 NumHelpers);

	/** The story a territory event makes, if any. False for events nobody retells (upkeep, windows, objectives). */
	bool FeatForTerritoryEvent(EDATerritoryEventType Type, const FString& Guild, const FString& OtherGuild, const FString& Keep, FDAChronicleFeat& OutFeat) const;

	/** True if Entries already hold this deed from less than RepeatQuietWorldHours ago. */
	bool IsRepeat(const FDAChronicleFeat& Feat, double NowSimSeconds, const TArray<FDAChronicleEntry>& Entries) const;
};

/** Project Settings > Game > DarkAge Chronicle. The server reads them as each deed happens. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DarkAge Chronicle"))
class DALIVELIHOODS_API UDAChronicleSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Chronicle", meta = (ShowOnlyInnerProperties))
	FDAChronicleRules Rules;
};
