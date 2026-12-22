// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAFableRenownAndCraftQuality.h"
#include "World/DAFableRenownSubsystem.h"
#include "Dice/DADiceSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Math/RandomStream.h"

void FDAFableRenownAndCraftLogic::RecordDeed(FDAFableReputation& Rep, const float MoralityDelta,
	const float RenownGain, const FName DeedTag)
{
	Rep.Morality = FMath::Clamp(Rep.Morality + MoralityDelta, -100.f, 100.f);
	Rep.Renown = FMath::Clamp(Rep.Renown + FMath::Max(0.f, RenownGain), 0.f, 1000.f);
	if (!DeedTag.IsNone())
	{
		Rep.TopDeedTag = DeedTag;
	}
	Rep.EarnedTitle = ComputeEarnedTitle(Rep);
}

FString FDAFableRenownAndCraftLogic::ComputeEarnedTitle(const FDAFableReputation& Rep)
{
	if (Rep.Renown < 25.f)
	{
		return TEXT("Unknown Wanderer");
	}
	if (Rep.TopDeedTag == FName("MasterCrafter") && Rep.Renown >= 150.f)
	{
		return TEXT("Master of the Anvil");
	}
	if (Rep.Morality >= 60.f)
	{
		return Rep.Renown >= 300.f ? TEXT("Beacon of the Reach") : TEXT("Oakcross Warden");
	}
	if (Rep.Morality <= -60.f)
	{
		return Rep.Renown >= 300.f ? TEXT("Black-Handed Dread") : TEXT("Barrow Scourge");
	}
	return Rep.Renown >= 200.f ? TEXT("Sellsword of Renown") : TEXT("Road-Hardened Traveller");
}

float FDAFableRenownAndCraftLogic::ComputeMerchantPriceMultiplier(const FDAFableReputation& Rep)
{
	// Beloved heroes earn up to a 10% goodwill discount; dreaded villains pay a 15% fear/risk surcharge.
	if (Rep.Morality >= 20.f)
	{
		const float GoodFactor = FMath::Clamp((Rep.Morality - 20.f) / 80.f, 0.f, 1.0f);
		return 1.0f - (0.10f * GoodFactor);
	}
	if (Rep.Morality <= -20.f)
	{
		const float BadFactor = FMath::Clamp((-Rep.Morality - 20.f) / 80.f, 0.f, 1.0f);
		return 1.0f + (0.15f * BadFactor);
	}
	return 1.0f;
}

FDACraftQualityResult FDAFableRenownAndCraftLogic::RollCraftQuality(const int32 CrafterSkillMod,
	const int32 RecipeDC, const FString& CrafterName, FRandomStream& Stream)
{
	const int32 SafeDC = FMath::Max(1, RecipeDC);
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		CrafterSkillMod, SafeDC, EDADiceRollMode::Normal, TEXT("CraftQuality"), &Stream);

	FDACraftQualityResult Out;
	Out.RollTotal = Roll.Total;

	if (Roll.bCriticalSuccess || Roll.Total >= SafeDC + 10)
	{
		Out.Tier = EDACraftQualityTier::Masterwork;
		Out.StatAndValueMultiplier = 1.25f;
		Out.MakersStamp = CrafterName.IsEmpty()
			? TEXT("Masterwork")
			: FString::Printf(TEXT("Masterwork by %s"), *CrafterName);
	}
	else if (Roll.Total >= SafeDC + 5)
	{
		Out.Tier = EDACraftQualityTier::Fine;
		Out.StatAndValueMultiplier = 1.12f;
		Out.MakersStamp = CrafterName.IsEmpty() ? TEXT("Fine") : FString::Printf(TEXT("Fine (%s)"), *CrafterName);
	}
	else if (Roll.bSuccess)
	{
		Out.Tier = EDACraftQualityTier::Standard;
		Out.StatAndValueMultiplier = 1.0f;
		Out.MakersStamp = CrafterName;
	}
	else
	{
		Out.Tier = EDACraftQualityTier::Crude;
		Out.StatAndValueMultiplier = 0.85f;
		Out.MakersStamp = CrafterName;
	}
	return Out;
}

UDAFableRenownSubsystem* UDAFableRenownSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	const UWorld* World = WorldContextObject->GetWorld();
	return World ? World->GetSubsystem<UDAFableRenownSubsystem>() : nullptr;
}

bool UDAFableRenownSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->GetNetMode() < NM_Client;
	}
	return false;
}

bool UDAFableRenownSubsystem::HasServerAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() < NM_Client;
}

void UDAFableRenownSubsystem::ServerRecordDeed(const APlayerState* Player, const float MoralityDelta,
	const float RenownGain, const FName DeedTag)
{
	if (!HasServerAuthority() || !Player)
	{
		return;
	}
	FDAFableReputation& Rep = ReputationsByPlayer.FindOrAdd(Player);
	FDAFableRenownAndCraftLogic::RecordDeed(Rep, MoralityDelta, RenownGain, DeedTag);
}

FDAFableReputation UDAFableRenownSubsystem::GetPlayerReputation(const APlayerState* Player) const
{
	if (Player)
	{
		if (const FDAFableReputation* Found = ReputationsByPlayer.Find(Player))
		{
			return *Found;
		}
	}
	return FDAFableReputation{};
}

float UDAFableRenownSubsystem::GetMerchantPriceMultiplier(const APlayerState* Player) const
{
	return FDAFableRenownAndCraftLogic::ComputeMerchantPriceMultiplier(GetPlayerReputation(Player));
}

FDACraftQualityResult UDAFableRenownSubsystem::ServerRollCraftQuality(const int32 CrafterSkillMod,
	const int32 RecipeDC, const FString& CrafterName)
{
	if (!HasServerAuthority())
	{
		return FDACraftQualityResult{};
	}
	++CraftRollCounter;
	FRandomStream Stream(static_cast<int32>(CraftRollCounter * 0x9E3779B9u ^ GFrameCounter));
	return FDAFableRenownAndCraftLogic::RollCraftQuality(CrafterSkillMod, RecipeDC, CrafterName, Stream);
}
