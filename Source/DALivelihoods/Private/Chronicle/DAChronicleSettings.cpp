// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Chronicle/DAChronicleSettings.h"

FString FDAChronicleRules::DescribeParty(const FString& Lead, int32 NumHelpers)
{
	if (Lead.IsEmpty() || NumHelpers <= 0)
	{
		return Lead;
	}
	return NumHelpers == 1 ? FString::Printf(TEXT("%s and another"), *Lead) : FString::Printf(TEXT("%s and %d others"), *Lead, NumHelpers);
}

bool FDAChronicleRules::FeatForTerritoryEvent(EDATerritoryEventType Type, const FString& Guild, const FString& OtherGuild, const FString& Keep, FDAChronicleFeat& OutFeat) const
{
	OutFeat = FDAChronicleFeat();
	OutFeat.Actor = Guild;
	switch (Type)
	{
	case EDATerritoryEventType::Claimed:
		OutFeat.Kind = EDAChronicleKind::KeepClaimed;
		OutFeat.Subject = Keep;
		return bEnabled && bRecordTerritoryClaims;
	case EDATerritoryEventType::SiegeWonByAttackers:
		// "Ashford Keep fell to the Iron Company": true even when the winners hold too much land to keep it.
		OutFeat.Kind = EDAChronicleKind::KeepFallen;
		OutFeat.Subject = Keep;
		return bEnabled && bRecordSieges;
	case EDATerritoryEventType::SiegeWonByDefenders:
		// Guild is the defender here, OtherGuild the attacker that was thrown back.
		OutFeat.Kind = EDAChronicleKind::WarWon;
		OutFeat.Subject = OtherGuild;
		return bEnabled && bRecordSieges;
	default:
		return false;
	}
}

bool FDAChronicleRules::IsRepeat(const FDAChronicleFeat& Feat, double NowSimSeconds, const TArray<FDAChronicleEntry>& Entries) const
{
	const double QuietSeconds = static_cast<double>(RepeatQuietWorldHours) * 3600.0;
	if (QuietSeconds <= 0.0)
	{
		return false;
	}
	return Entries.ContainsByPredicate([&Feat, NowSimSeconds, QuietSeconds](const FDAChronicleEntry& Entry)
	{
		const double Age = NowSimSeconds - Entry.SimTimeSeconds;
		return Age >= 0.0 && Age < QuietSeconds && Entry.Kind == Feat.Kind && Entry.ActorName == Feat.Actor && Entry.SubjectName == Feat.Subject;
	});
}
