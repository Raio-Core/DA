// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Guide/DAGuideHints.h"
#include "DALivelihoods.h"
#include "Guide/DAGuideLogic.h"
#include "Guide/DAGuideSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static_assert(static_cast<uint8>(EDAGuideEvent::Count) <= 16, "The record of guide events is 16 bits");

uint16 FDAGuideHints::Sanitize(uint16 Events)
{
	return Events & static_cast<uint16>((1u << static_cast<uint8>(EDAGuideEvent::Count)) - 1u);
}

uint16 FDAGuideHints::FromProgress(uint8 Progress)
{
	uint16 Events = 0;
	if (Progress != 0)
	{
		Events |= Bit(EDAGuideEvent::Woke);
	}
	if (FDAGuideLogic::IsDone(Progress, EDAGuideStep::Shopkeeper))
	{
		Events |= Bit(EDAGuideEvent::ReachedTown);
	}
	if (FDAGuideLogic::IsDone(Progress, EDAGuideStep::Gather))
	{
		Events |= Bit(EDAGuideEvent::Harvested);
	}
	if (FDAGuideLogic::IsDone(Progress, EDAGuideStep::Craft))
	{
		Events |= Bit(EDAGuideEvent::Crafted);
	}
	return Events;
}

const FDAGuideHintRow* FDAGuideHints::NextInLoop(TConstArrayView<const FDAGuideHintRow*> Rows, uint16 Events, uint16 Unreachable)
{
	const FDAGuideHintRow* Next = nullptr;
	for (const FDAGuideHintRow* Row : Rows)
	{
		if (Row && Row->LoopOrder > 0 && Row->Event < EDAGuideEvent::Count && !Has(Events | Unreachable, Row->Event)
			&& (!Next || Row->LoopOrder < Next->LoopOrder))
		{
			Next = Row;
		}
	}
	return Next;
}

bool FDAGuideHints::IsInView(const FVector& Eyes, const FVector& Look, const FVector& Target, float MaxDistance, float HalfAngle)
{
	const FVector To = Target - Eyes;
	const double Distance = To.Size();
	if (Distance > MaxDistance)
	{
		return false;
	}
	if (Distance < 1.0)
	{
		return true;
	}
	return FVector::DotProduct(To / Distance, Look.GetSafeNormal()) >= FMath::Cos(FMath::DegreesToRadians(static_cast<double>(HalfAngle)));
}

UDataTable* FDAGuideHints::LoadTable(UObject* Outer)
{
	const TSoftObjectPtr<UDataTable>& Chosen = GetDefault<UDAGuideSettings>()->HintTable;
	if (!Chosen.IsNull())
	{
		UDataTable* Table = Chosen.LoadSynchronous();
		if (Table && Table->GetRowStruct() && Table->GetRowStruct()->IsChildOf(FDAGuideHintRow::StaticStruct()))
		{
			return Table;
		}
		UE_LOG(LogDALivelihoods, Error, TEXT("Guide: hint table %s did not load or has the wrong row type; using GuideHints.json"), *Chosen.ToString());
	}
	TArray<FString> Problems;
	UDataTable* Table = LoadShippedTable(Outer, Problems);
	for (const FString& Problem : Problems)
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("Guide: GuideHints.json: %s"), *Problem);
	}
	if (!Table)
	{
		UE_LOG(LogDALivelihoods, Error, TEXT("Guide: GuideHints.json could not be read; there will be no hints"));
	}
	return Table;
}

UDataTable* FDAGuideHints::LoadShippedTable(UObject* Outer, TArray<FString>& OutProblems)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("DarkAge/Data/GuideHints.json"))))
	{
		return nullptr;
	}
	UDataTable* Table = NewObject<UDataTable>(Outer, NAME_None, RF_Transient);
	Table->RowStruct = FDAGuideHintRow::StaticStruct();
	OutProblems = Table->CreateTableFromJSONString(Json);
	return Table;
}
