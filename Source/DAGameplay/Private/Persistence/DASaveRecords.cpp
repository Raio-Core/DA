// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DASaveRecords.h"

const FDASaveSection* FDAPlayerSaveRecord::FindSection(FName Id) const
{
	return Sections.FindByPredicate([Id](const FDASaveSection& Section) { return Section.Id == Id; });
}

const FDAMarketSaveRecord* FDAWorldSaveRecord::FindMarket(FName RegionId) const
{
	return Markets.FindByPredicate([RegionId](const FDAMarketSaveRecord& Market) { return Market.RegionId == RegionId; });
}

const FDAPlayerSaveRecord* FDAWorldSaveRecord::FindPlayer(const FString& PlayerKey) const
{
	return Players.FindByPredicate([&PlayerKey](const FDAPlayerSaveRecord& Player) { return Player.PlayerKey.Equals(PlayerKey, ESearchCase::CaseSensitive); });
}
