// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACourierMail.generated.h"

UENUM(BlueprintType)
enum class EDADocumentKind : uint8
{
	Letter,
	Book,
	SealedWrit,
};

/** A written letter, book, or sealed writ carried as an item or sent via courier. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADocumentRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	int64 DocumentId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	EDADocumentKind Kind = EDADocumentKind::Letter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FString AuthorName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FString BodyText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	bool bSealed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	bool bOpenedOnce = false;
};

/** A parcel dispatched through the regional courier network. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDACourierParcel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	int64 ParcelId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FString SenderName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FString RecipientName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FName OriginRegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	FName DestinationRegionId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	int64 PostageCoin = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	int64 DocumentId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	double DispatchedAtSimHours = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	double ArrivalSimHours = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	bool bDelivered = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "World|Mail")
	bool bClaimed = false;
};

/** Pure deterministic courier mail & sealed document rules. */
struct DAGAMEPLAY_API FDACourierMailLogic
{
	static int64 ComputePostage(FName OriginRegion, FName DestinationRegion, bool bUrgent);
	static double ComputeTravelHours(FName OriginRegion, FName DestinationRegion, bool bUrgent);
	static int32 DeliverDueParcels(TArray<FDACourierParcel>& Parcels, double NowSimHours);
	static bool ClaimParcel(TArray<FDACourierParcel>& Parcels, int64 ParcelId, const FString& RecipientName,
		FDACourierParcel& OutParcel);
	static FString BreakSealAndRead(FDADocumentRecord& Document, bool& bOutWasAlreadyUnsealed);
};
