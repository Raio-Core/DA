// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAHousingAndAlliances.h"
#include "World/DAHousingAndAllianceSubsystem.h"
#include "Engine/World.h"

float FDAProgressionAndSocialLogic::ComputeUncappedEffectivePower(const float SkillLevel, const float ComfortFloor)
{
	if (SkillLevel <= ComfortFloor)
	{
		return FMath::Max(0.f, SkillLevel);
	}
	// Logarithmic diminishing returns above the comfort floor so veterans feel earned without breaking PvP math.
	const float Excess = SkillLevel - ComfortFloor;
	return ComfortFloor + 20.f * FMath::Loge(1.0f + Excess / 20.f);
}

float FDAProgressionAndSocialLogic::ApplyMuscleMemoryRust(const float SkillLevel, const float DaysInactive,
	const float ComfortFloor)
{
	if (DaysInactive <= 0.f || SkillLevel <= ComfortFloor)
	{
		return SkillLevel;
	}
	const float Excess = SkillLevel - ComfortFloor;
	const float Decay = Excess * (1.0f - FMath::Exp(-0.04f * DaysInactive));
	return FMath::Max(ComfortFloor, SkillLevel - Decay);
}

bool FDAProgressionAndSocialLogic::ClaimPlot(FDAHousingPlot& Plot, const FString& PlayerName)
{
	if (!Plot.OwnerName.IsEmpty() || PlayerName.IsEmpty())
	{
		return false;
	}
	Plot.OwnerName = PlayerName;
	Plot.MissedUpkeepWeeks = 0;
	return true;
}

bool FDAProgressionAndSocialLogic::PlaceFurniture(FDAHousingPlot& Plot, const int32 Count)
{
	if (Plot.OwnerName.IsEmpty() || Count <= 0 || Plot.PlacedFurnitureCount + Count > Plot.MaxFurniture)
	{
		return false;
	}
	Plot.PlacedFurnitureCount += Count;
	return true;
}

bool FDAProgressionAndSocialLogic::ProcessWeeklyUpkeep(FDAHousingPlot& Plot, const int64 PaidCoin)
{
	if (Plot.OwnerName.IsEmpty())
	{
		return false;
	}
	if (PaidCoin >= Plot.WeeklyUpkeepCoin)
	{
		Plot.MissedUpkeepWeeks = 0;
		return true;
	}
	++Plot.MissedUpkeepWeeks;
	if (Plot.MissedUpkeepWeeks >= 2)
	{
		// Foreclose plot back to open market after 2 missed weeks.
		Plot.OwnerName.Reset();
		Plot.PlacedFurnitureCount = 0;
		Plot.MissedUpkeepWeeks = 0;
	}
	return false;
}

bool FDAProgressionAndSocialLogic::TryJoinAlliance(FDAGuildAlliance& Alliance, const FName GuildId,
	const int32 GuildMemberCount)
{
	if (GuildId.IsNone() || GuildMemberCount < 0 || Alliance.MemberGuildIds.Contains(GuildId))
	{
		return false;
	}
	if (Alliance.MemberGuildIds.Num() >= FDAGuildAlliance::MaxGuilds)
	{
		return false;
	}
	if (Alliance.CombinedMemberCount + GuildMemberCount > FDAGuildAlliance::MaxCombinedMembers)
	{
		return false;
	}
	Alliance.MemberGuildIds.Add(GuildId);
	Alliance.CombinedMemberCount += GuildMemberCount;
	return true;
}

UDAHousingAndAllianceSubsystem* UDAHousingAndAllianceSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDAHousingAndAllianceSubsystem>() : nullptr;
}

bool UDAHousingAndAllianceSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDAHousingAndAllianceSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

void UDAHousingAndAllianceSubsystem::ServerRegisterPlot(const FDAHousingPlot& Plot)
{
	if (!HasServerAuthority() || Plot.PlotId.IsNone())
	{
		return;
	}
	Plots.Add(Plot.PlotId, Plot);
}

bool UDAHousingAndAllianceSubsystem::ServerClaimPlot(const FName PlotId, const FString& PlayerName)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	if (FDAHousingPlot* Plot = Plots.Find(PlotId))
	{
		return FDAProgressionAndSocialLogic::ClaimPlot(*Plot, PlayerName);
	}
	return false;
}

bool UDAHousingAndAllianceSubsystem::ServerPlaceFurniture(const FName PlotId, const int32 Count)
{
	if (!HasServerAuthority())
	{
		return false;
	}
	if (FDAHousingPlot* Plot = Plots.Find(PlotId))
	{
		return FDAProgressionAndSocialLogic::PlaceFurniture(*Plot, Count);
	}
	return false;
}

bool UDAHousingAndAllianceSubsystem::ServerJoinAlliance(const FName AllianceId, const FName GuildId,
	const int32 GuildMemberCount)
{
	if (!HasServerAuthority() || AllianceId.IsNone())
	{
		return false;
	}
	FDAGuildAlliance& Alliance = Alliances.FindOrAdd(AllianceId);
	Alliance.AllianceId = AllianceId;
	return FDAProgressionAndSocialLogic::TryJoinAlliance(Alliance, GuildId, GuildMemberCount);
}

void UDAHousingAndAllianceSubsystem::ServerSetGuildHeraldry(const FName GuildId, const FDAGuildHeraldry& Heraldry)
{
	if (!HasServerAuthority() || GuildId.IsNone())
	{
		return;
	}
	GuildHeraldries.Add(GuildId, Heraldry);
}

FDAGuildHeraldry UDAHousingAndAllianceSubsystem::GetGuildHeraldry(const FName GuildId) const
{
	if (const FDAGuildHeraldry* Found = GuildHeraldries.Find(GuildId))
	{
		return *Found;
	}
	return FDAGuildHeraldry{};
}
