// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DACourierMail.h"
#include "DACourierMailSubsystem.generated.h"

/**
 * Server-authoritative world subsystem for player-written letters/books and regional courier mail.
 */
UCLASS()
class DAGAMEPLAY_API UDACourierMailSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDACourierMailSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mail")
	int64 ServerWriteDocument(EDADocumentKind Kind, const FString& Title, const FString& AuthorName,
		const FString& BodyText, bool bSeal);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mail")
	bool ServerOpenDocument(int64 DocumentId, FString& OutBodyText, bool& bOutWasAlreadyUnsealed);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mail")
	int64 ServerDispatchParcel(const FString& SenderName, const FString& RecipientName,
		FName OriginRegionId, FName DestinationRegionId, int64 DocumentId, double NowSimHours, bool bUrgent);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mail")
	int32 ServerTickDeliveries(double NowSimHours);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Mail")
	bool ServerClaimParcel(int64 ParcelId, const FString& RecipientName, FDACourierParcel& OutParcel);

	UFUNCTION(BlueprintPure, Category = "DA|Mail")
	TArray<FDACourierParcel> GetDeliveredInboxFor(const FString& RecipientName) const;

private:
	bool HasServerAuthority() const;

	int64 NextDocumentId = 1;
	int64 NextParcelId = 1;
	TMap<int64, FDADocumentRecord> Documents;
	TArray<FDACourierParcel> Parcels;
};
