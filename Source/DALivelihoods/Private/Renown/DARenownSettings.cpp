// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DARenownSettings.h"
#include "DALivelihoods.h"
#include "Misc/DataValidation.h"
#include "Misc/PackageName.h"
#include "Renown/DATownGuard.h"

#define LOCTEXT_NAMESPACE "DARenownSettings"

const FPrimaryAssetType UDARenownSettings::SettingsAssetType(TEXT("DARenownSettings"));

UDARenownSettings::UDARenownSettings()
{
	Deeds.Add(EDARenownDeed::HelpedTownsfolk, FDARenownDeedRule(4.f, 3.f));
	Deeds.Add(EDARenownDeed::HuntedForTown, FDARenownDeedRule(4.f, 1.f));
	Deeds.Add(EDARenownDeed::FinishedEscort, FDARenownDeedRule(8.f, 4.f));
	Deeds.Add(EDARenownDeed::BroughtDownOutlaw, FDARenownDeedRule(5.f, 2.f));
	Deeds.Add(EDARenownDeed::KilledInnocent, FDARenownDeedRule(-15.f, -15.f));
	Deeds.Add(EDARenownDeed::KilledGuard, FDARenownDeedRule(-20.f, -10.f));
	Deeds.Add(EDARenownDeed::KilledPlayer, FDARenownDeedRule(-12.f, -8.f));
	Deeds.Add(EDARenownDeed::PaidAmnesty, FDARenownDeedRule(10.f, 1.f));

	// General titles, then each founding power's own word for its best friends.
	Titles.Emplace(NAME_None, 30.f, LOCTEXT("Friend", "Friend of {Faction}"));
	Titles.Emplace(NAME_None, 75.f, LOCTEXT("Champion", "Champion of {Faction}"));
	Titles.Emplace(NAME_None, -50.f, LOCTEXT("Outlaw", "Outlaw to {Faction}"));
	Titles.Emplace(NAME_None, -85.f, LOCTEXT("Scourge", "Scourge of {Faction}"));
	Titles.Emplace(TEXT("Faction_EmberCrown"), 75.f, LOCTEXT("HearthShield", "Shield of the Hearth"));
	Titles.Emplace(TEXT("Faction_Wyrdkin"), 75.f, LOCTEXT("BarrowKin", "Barrow-Kin"));
	Titles.Emplace(TEXT("Faction_GreyCloister"), 75.f, LOCTEXT("BellSworn", "Bell-Sworn"));
	Titles.Emplace(TEXT("Faction_SteppeHosts"), 75.f, LOCTEXT("SaltRider", "Rider of the Salt"));
	Titles.Emplace(TEXT("Faction_FreeCompanies"), 75.f, LOCTEXT("GoodAsCoin", "Good as Coin"));
}

const UDARenownSettings* UDARenownSettings::Get()
{
	const TSoftObjectPtr<UDARenownSettings>& Slot = GetDefault<UDARenownProjectSettings>()->SettingsAsset;
	if (const UDARenownSettings* Loaded = Slot.Get())
	{
		return Loaded;
	}
	// Asked for all the time, so a missing asset is looked for on disk once, not each time.
	static FSoftObjectPath Tried;
	const FSoftObjectPath Path = Slot.ToSoftObjectPath();
	if (Path.IsNull() || Path == Tried)
	{
		return GetDefault<UDARenownSettings>();
	}
	Tried = Path;
	UDARenownSettings* Asset = FPackageName::DoesPackageExist(Path.GetLongPackageName()) ? Slot.LoadSynchronous() : nullptr;
	if (!Asset)
	{
		UE_LOG(LogDALivelihoods, Log, TEXT("Renown: no asset %s, using the C++ defaults"), *Path.ToString());
		return GetDefault<UDARenownSettings>();
	}
	if (!GIsEditor)
	{
		Asset->AddToRoot(); // Nothing else holds it in a game. The editor keeps its own assets, and must be able to delete them.
	}
	return Asset;
}

FPrimaryAssetId UDARenownSettings::GetPrimaryAssetId() const
{
	// The class default object is not an asset.
	return HasAnyFlags(RF_ClassDefaultObject) ? FPrimaryAssetId() : FPrimaryAssetId(SettingsAssetType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UDARenownSettings::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}

	auto CheckReaction = [&Context, &Result](const FText& Who, const FDARenownReaction& Reaction)
	{
		if (Reaction.HostileAt >= Reaction.FriendlyAt)
		{
			Context.AddError(FText::Format(LOCTEXT("BadCutoffs", "{0}: HostileAt must be below FriendlyAt."), Who));
			Result = EDataValidationResult::Invalid;
		}
		if (Reaction.BestDiscountAt < Reaction.FriendlyAt)
		{
			Context.AddError(FText::Format(LOCTEXT("BadDiscountAt", "{0}: BestDiscountAt is below FriendlyAt."), Who));
			Result = EDataValidationResult::Invalid;
		}
		if (Reaction.BestDiscountPercent < Reaction.FriendlyDiscountPercent)
		{
			Context.AddError(FText::Format(LOCTEXT("BadDiscounts", "{0}: BestDiscountPercent is less than FriendlyDiscountPercent."), Who));
			Result = EDataValidationResult::Invalid;
		}
	};
	CheckReaction(LOCTEXT("EveryPower", "DefaultReaction"), DefaultReaction);
	for (const TPair<FName, FDARenownReaction>& Pair : FactionReactions)
	{
		CheckReaction(FText::FromName(Pair.Key), Pair.Value);
	}

	for (const FDARenownTitle& Entry : Titles)
	{
		if (Entry.Title.IsEmpty() || Entry.Renown == 0.f)
		{
			Context.AddError(LOCTEXT("BadTitle", "Every title needs words and a renown other than 0."));
			Result = EDataValidationResult::Invalid;
			break;
		}
	}

	const UEnum* DeedEnum = StaticEnum<EDARenownDeed>();
	for (int32 Index = 0; Index < DeedEnum->NumEnums() - 1; ++Index)
	{
		if (!Deeds.Contains(static_cast<EDARenownDeed>(DeedEnum->GetValueByIndex(Index))))
		{
			Context.AddWarning(FText::Format(LOCTEXT("NoDeed", "{0} is not listed under Deeds, so it is worth nothing."), DeedEnum->GetDisplayNameTextByIndex(Index)));
		}
	}
	return Result;
}
#endif

const FDARenownReaction& UDARenownSettings::GetReaction(FName Faction) const
{
	const FDARenownReaction* Own = FactionReactions.Find(Faction);
	return Own ? *Own : DefaultReaction;
}

#undef LOCTEXT_NAMESPACE
