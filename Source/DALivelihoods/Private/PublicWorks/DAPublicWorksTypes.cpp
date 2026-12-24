// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "PublicWorks/DAPublicWorksTypes.h"

const TCHAR* LexToString(EDAPublicWorkCondition Condition)
{
	switch (Condition)
	{
	case EDAPublicWorkCondition::Broken: return TEXT("Broken");
	case EDAPublicWorkCondition::Repairing: return TEXT("Repairing");
	case EDAPublicWorkCondition::Damaged: return TEXT("Damaged");
	case EDAPublicWorkCondition::Working: return TEXT("Working");
	}
	return TEXT("Unknown");
}

const TCHAR* LexToString(EDAPublicWorksResult Result)
{
	switch (Result)
	{
	case EDAPublicWorksResult::Ok: return TEXT("Ok");
	case EDAPublicWorksResult::Disabled: return TEXT("Disabled");
	case EDAPublicWorksResult::UnknownWork: return TEXT("UnknownWork");
	case EDAPublicWorksResult::NothingNeeded: return TEXT("NothingNeeded");
	case EDAPublicWorksResult::NotNeeded: return TEXT("NotNeeded");
	case EDAPublicWorksResult::InvalidCount: return TEXT("InvalidCount");
	case EDAPublicWorksResult::MissingItems: return TEXT("MissingItems");
	case EDAPublicWorksResult::CannotAfford: return TEXT("CannotAfford");
	case EDAPublicWorksResult::OutOfRange: return TEXT("OutOfRange");
	case EDAPublicWorksResult::NotSaved: return TEXT("NotSaved");
	case EDAPublicWorksResult::TooFrequent: return TEXT("TooFrequent");
	case EDAPublicWorksResult::ServerError: return TEXT("ServerError");
	}
	return TEXT("Unknown");
}

bool FDAPublicWorkDefinitionData::Validate(FString& OutError) const
{
	if (WorkId.IsNone())
	{
		OutError = TEXT("WorkId is empty");
		return false;
	}
	if (!HasRepairBill())
	{
		OutError = TEXT("no repair bill (items or coin)");
		return false;
	}
	for (const FDAItemAmount& Line : RepairBill)
	{
		if (Line.GetItemId().IsNone() || Line.Count <= 0)
		{
			OutError = TEXT("repair bill has an empty item or a count below 1");
			return false;
		}
	}
	if (RepairCoins < 0 || !FMath::IsFinite(StartingIntegrity) || StartingIntegrity < 0.f || StartingIntegrity > 100.f
		|| !FMath::IsFinite(DecayPercentPerWorldDay) || DecayPercentPerWorldDay < 0.f
		|| !FMath::IsFinite(FloodChancePerWorldDay) || FloodChancePerWorldDay < 0.f || FloodChancePerWorldDay > 1.f
		|| !FMath::IsFinite(FloodDamagePercent) || FloodDamagePercent < 0.f)
	{
		OutError = TEXT("a number is out of range");
		return false;
	}
	return true;
}

FDAPublicWorkDefinitionData FDAPublicWorkDefinitionData::MakePreset(EDAPublicWorkKind InKind, FName InWorkId, FName InRegionId)
{
	FDAPublicWorkDefinitionData Def;
	Def.WorkId = InWorkId;
	Def.RegionId = InRegionId;
	Def.Kind = InKind;
	const FName Plank(TEXT("Item_Plank"));
	const FName Stone(TEXT("Item_Stone"));
	const FName Iron(TEXT("Item_IronIngot"));
	const FName Log(TEXT("Item_Log"));
	const FName Salt(TEXT("Item_Salt"));
	switch (InKind)
	{
	case EDAPublicWorkKind::Bridge:
		Def.RepairBill = {FDAItemAmount(Plank, 40), FDAItemAmount(Stone, 30), FDAItemAmount(Iron, 6)};
		Def.RepairCoins = 400;
		Def.DecayPercentPerWorldDay = 0.4f;
		Def.FloodChancePerWorldDay = 0.03f;
		Def.FloodDamagePercent = 35.f;
		break;
	case EDAPublicWorkKind::Ford:
		Def.RepairBill = {FDAItemAmount(Stone, 40), FDAItemAmount(Log, 10)};
		Def.RepairCoins = 100;
		Def.DecayPercentPerWorldDay = 0.8f;
		Def.FloodChancePerWorldDay = 0.06f;
		Def.FloodDamagePercent = 40.f;
		break;
	case EDAPublicWorkKind::Watermill:
		Def.RepairBill = {FDAItemAmount(Plank, 30), FDAItemAmount(Stone, 20), FDAItemAmount(Iron, 8), FDAItemAmount(Log, 10)};
		Def.RepairCoins = 600;
		Def.DecayPercentPerWorldDay = 0.5f;
		Def.FloodChancePerWorldDay = 0.02f;
		Def.FloodDamagePercent = 25.f;
		Def.Conversion.InputItem = TEXT("Item_Grain");
		Def.Conversion.InputCount = 3;
		Def.Conversion.OutputItem = TEXT("Item_Bread");
		Def.Conversion.OutputCount = 3;
		break;
	case EDAPublicWorkKind::Well:
		Def.RepairBill = {FDAItemAmount(Stone, 20), FDAItemAmount(Log, 4), FDAItemAmount(Salt, 5)};
		Def.RepairCoins = 150;
		Def.DecayPercentPerWorldDay = 0.3f;
		break;
	case EDAPublicWorkKind::SaltTrench:
		Def.RepairBill = {FDAItemAmount(Salt, 30), FDAItemAmount(Log, 10)};
		Def.RepairCoins = 80;
		Def.DecayPercentPerWorldDay = 1.f;
		Def.FloodChancePerWorldDay = 0.02f;
		Def.FloodDamagePercent = 50.f;
		break;
	case EDAPublicWorkKind::Other:
		Def.RepairBill = {FDAItemAmount(Stone, 10)};
		Def.RepairCoins = 50;
		break;
	}
	return Def;
}

void FDAPublicWorkDefinitionData::FillFromPresetIfEmpty()
{
	if (HasRepairBill())
	{
		return;
	}
	const FDAPublicWorkDefinitionData Preset = MakePreset(Kind, WorkId, RegionId);
	RepairBill = Preset.RepairBill;
	RepairCoins = Preset.RepairCoins;
	DecayPercentPerWorldDay = Preset.DecayPercentPerWorldDay;
	FloodChancePerWorldDay = Preset.FloodChancePerWorldDay;
	FloodDamagePercent = Preset.FloodDamagePercent;
	if (!Conversion.IsEnabled())
	{
		Conversion = Preset.Conversion;
	}
}

FDAPublicWorksRules::FDAPublicWorksRules()
{
	SeasonDecayScale = {1.f, 0.75f, 1.f, 1.5f};
	SeasonFloodScale = {1.f, 0.25f, 0.6f, 0.3f};
}

float FDAPublicWorksRules::DecayScaleFor(int32 SeasonIndex) const
{
	return SeasonDecayScale.IsValidIndex(SeasonIndex) ? FMath::Max(0.f, SeasonDecayScale[SeasonIndex]) : 1.f;
}

float FDAPublicWorksRules::FloodScaleFor(int32 SeasonIndex) const
{
	return SeasonFloodScale.IsValidIndex(SeasonIndex) ? FMath::Max(0.f, SeasonFloodScale[SeasonIndex]) : 1.f;
}

bool FDAPublicWorksRules::Validate(FString& OutError) const
{
	if (!(BrokenBelowPercent < DamagedBelowPercent))
	{
		OutError = TEXT("BrokenBelowPercent must be below DamagedBelowPercent");
		return false;
	}
	if (VillageCoinPerWorldDay < 0 || VillageItemsPerWorldDay < 0 || VillageCoinReserve < 0)
	{
		OutError = TEXT("village numbers can't be negative");
		return false;
	}
	return true;
}

bool FDAPublicWorkState::HasPledges() const
{
	return CoinsPledged > 0 || PledgedUnits() > 0;
}

int64 FDAPublicWorkState::PledgedUnits() const
{
	int64 Units = 0;
	for (const FDAPublicWorkLine& Line : Lines)
	{
		Units += Line.Pledged;
	}
	return Units;
}
