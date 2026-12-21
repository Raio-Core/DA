// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DACourierMail.h"
#include "World/DACourierMailSubsystem.h"
#include "Engine/World.h"

int64 FDACourierMailLogic::ComputePostage(const FName OriginRegion, const FName DestinationRegion, const bool bUrgent)
{
	const int64 BaseCoin = (OriginRegion == DestinationRegion) ? 5 : 12;
	return bUrgent ? (BaseCoin * 2) : BaseCoin;
}

double FDACourierMailLogic::ComputeTravelHours(const FName OriginRegion, const FName DestinationRegion, const bool bUrgent)
{
	const double BaseHours = (OriginRegion == DestinationRegion) ? 2.0 : 8.0;
	return bUrgent ? (BaseHours * 0.5) : BaseHours;
}

int32 FDACourierMailLogic::DeliverDueParcels(TArray<FDACourierParcel>& Parcels, const double NowSimHours)
{
	int32 DeliveredCount = 0;
	for (FDACourierParcel& Parcel : Parcels)
	{
		if (!Parcel.bDelivered && NowSimHours >= Parcel.ArrivalSimHours)
		{
			Parcel.bDelivered = true;
			++DeliveredCount;
		}
	}
	return DeliveredCount;
}

bool FDACourierMailLogic::ClaimParcel(TArray<FDACourierParcel>& Parcels, const int64 ParcelId,
	const FString& RecipientName, FDACourierParcel& OutParcel)
{
	for (FDACourierParcel& Parcel : Parcels)
	{
		if (Parcel.ParcelId == ParcelId && Parcel.bDelivered && !Parcel.bClaimed
			&& Parcel.RecipientName.Equals(RecipientName, ESearchCase::IgnoreCase))
		{
			Parcel.bClaimed = true;
			OutParcel = Parcel;
			return true;
		}
	}
	return false;
}

FString FDACourierMailLogic::BreakSealAndRead(FDADocumentRecord& Document, bool& bOutWasAlreadyUnsealed)
{
	bOutWasAlreadyUnsealed = Document.bOpenedOnce && !Document.bSealed;
	Document.bSealed = false;
	Document.bOpenedOnce = true;
	return Document.BodyText;
}

UDACourierMailSubsystem* UDACourierMailSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDACourierMailSubsystem>() : nullptr;
}

bool UDACourierMailSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDACourierMailSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

int64 UDACourierMailSubsystem::ServerWriteDocument(const EDADocumentKind Kind, const FString& Title,
	const FString& AuthorName, const FString& BodyText, const bool bSeal)
{
	if (!HasServerAuthority() || Title.IsEmpty())
	{
		return 0;
	}
	const int64 Id = NextDocumentId++;
	FDADocumentRecord& Doc = Documents.Add(Id);
	Doc.DocumentId = Id;
	Doc.Kind = Kind;
	Doc.Title = Title;
	Doc.AuthorName = AuthorName;
	Doc.BodyText = BodyText;
	Doc.bSealed = bSeal;
	return Id;
}

bool UDACourierMailSubsystem::ServerOpenDocument(const int64 DocumentId, FString& OutBodyText, bool& bOutWasAlreadyUnsealed)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	if (FDADocumentRecord* Doc = Documents.Find(DocumentId))
	{
		OutBodyText = FDACourierMailLogic::BreakSealAndRead(*Doc, bOutWasAlreadyUnsealed);
		return true;
	}
	return false;
}

int64 UDACourierMailSubsystem::ServerDispatchParcel(const FString& SenderName, const FString& RecipientName,
	const FName OriginRegionId, const FName DestinationRegionId, const int64 DocumentId,
	const double NowSimHours, const bool bUrgent)
{
	if (!HasServerAuthority() || SenderName.IsEmpty() || RecipientName.IsEmpty())
	{
		return 0;
	}
	FDACourierParcel& Parcel = Parcels.AddDefaulted_GetRef();
	Parcel.ParcelId = NextParcelId++;
	Parcel.SenderName = SenderName;
	Parcel.RecipientName = RecipientName;
	Parcel.OriginRegionId = OriginRegionId;
	Parcel.DestinationRegionId = DestinationRegionId;
	Parcel.PostageCoin = FDACourierMailLogic::ComputePostage(OriginRegionId, DestinationRegionId, bUrgent);
	Parcel.DocumentId = DocumentId;
	Parcel.DispatchedAtSimHours = NowSimHours;
	Parcel.ArrivalSimHours = NowSimHours + FDACourierMailLogic::ComputeTravelHours(OriginRegionId, DestinationRegionId, bUrgent);
	return Parcel.ParcelId;
}

int32 UDACourierMailSubsystem::ServerTickDeliveries(const double NowSimHours)
{
	if (!HasServerAuthority())
	{
		return 0;
	}
	return FDACourierMailLogic::DeliverDueParcels(Parcels, NowSimHours);
}

bool UDACourierMailSubsystem::ServerClaimParcel(const int64 ParcelId, const FString& RecipientName, FDACourierParcel& OutParcel)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	return FDACourierMailLogic::ClaimParcel(Parcels, ParcelId, RecipientName, OutParcel);
}

TArray<FDACourierParcel> UDACourierMailSubsystem::GetDeliveredInboxFor(const FString& RecipientName) const
{
	TArray<FDACourierParcel> Out;
	for (const FDACourierParcel& Parcel : Parcels)
	{
		if (Parcel.bDelivered && !Parcel.bClaimed
			&& Parcel.RecipientName.Equals(RecipientName, ESearchCase::IgnoreCase))
		{
			Out.Add(Parcel);
		}
	}
	return Out;
}
