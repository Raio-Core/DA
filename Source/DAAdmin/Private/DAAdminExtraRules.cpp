// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Rule-setting admin commands, moved here from the old admin extras branch onto the admin suite's registry and roles.
// Read-only "guildclock" ships for moderators. Everything that changes the world (attributes, infamy, the zone tier,
// guild coin and the guild clock) is Developer-only and compiled out of Shipping with DA_WITH_DEV_CHEATS. Each
// handler runs on the server after FDAAdminRegistry has checked the caller's role and changes state only through
// server hooks on the gameplay subsystems.

#include "DAAdminExtraRules.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdminCommands.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Territory/DATerritoryMap.h"
#include "UObject/UnrealType.h"
#include "Zones/DAZoneRiskSubsystem.h"

EDAAdminTierChoice DAAdminExtraRules::ParseTierChoice(const FString& Word)
{
	const FString Trimmed = Word.TrimStartAndEnd();
	if (Trimmed.Equals(TEXT("off"), ESearchCase::IgnoreCase))
	{
		return EDAAdminTierChoice::Off;
	}
	if (Trimmed.Equals(TEXT("safe"), ESearchCase::IgnoreCase))
	{
		return EDAAdminTierChoice::Safe;
	}
	if (Trimmed.Equals(TEXT("partial"), ESearchCase::IgnoreCase))
	{
		return EDAAdminTierChoice::Partial;
	}
	if (Trimmed.Equals(TEXT("full"), ESearchCase::IgnoreCase))
	{
		return EDAAdminTierChoice::Full;
	}
	return EDAAdminTierChoice::Invalid;
}

bool DAAdminExtraRules::ParseSiegeTarget(const FString& Word, int64& OutSiegeId, FName& OutTerritoryId)
{
	OutSiegeId = 0;
	OutTerritoryId = NAME_None;
	const FString Trimmed = Word.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return false;
	}
	if (Trimmed.IsNumeric())
	{
		const int64 Number = FCString::Atoi64(*Trimmed);
		if (Number < 1)
		{
			return false;
		}
		OutSiegeId = Number;
		return true;
	}
	OutTerritoryId = FName(*Trimmed);
	return true;
}

FString DAAdminExtraRules::FormatSeconds(int64 Seconds)
{
	const int64 Total = FMath::Max<int64>(0, Seconds);
	const int64 Days = Total / 86400;
	const int64 Hours = (Total % 86400) / 3600;
	const int64 Minutes = (Total % 3600) / 60;
	const int64 Secs = Total % 60;
	FString Out;
	if (Days > 0) { Out += FString::Printf(TEXT("%lldd "), Days); }
	if (Hours > 0) { Out += FString::Printf(TEXT("%lldh "), Hours); }
	if (Minutes > 0) { Out += FString::Printf(TEXT("%lldm "), Minutes); }
	if (Secs > 0 || Out.IsEmpty()) { Out += FString::Printf(TEXT("%llds"), Secs); }
	return Out.TrimStartAndEnd();
}

// Helpers live in their own namespace so a unity build never sees two static functions of the same name in
// DAAdminBuiltins (the other command files keep theirs there).
namespace DAAdminExtraRulesPrivate
{
	static const FName CatRules(TEXT("Rules"));

	static FString SiegePhaseName(EDASiegePhase Phase)
	{
		return StaticEnum<EDASiegePhase>()->GetNameStringByValue(static_cast<int64>(Phase));
	}

	static FString GuildTagOf(const UDAGuildSubsystem& Guilds, const FDAGuildId& GuildId)
	{
		const FDAGuild* Found = Guilds.GetRoster().FindGuild(GuildId);
		return Found ? Found->Tag : FString(TEXT("?"));
	}

	/** The guild clock, then every open siege with its ID, so the IDs "da siege" takes are on screen. */
	static FDAAdminResult GuildClockReport(const UDAGuildSubsystem& Guilds)
	{
		const int64 Now = Guilds.GetNow();
		TArray<FString> Lines;
		Lines.Add(FString::Printf(TEXT("Guild clock %lld (hour %d of the week, UTC)."), Now, FDATerritoryMap::HourOfWeek(Now)));
		int32 Open = 0;
		for (const TPair<int64, FDASiege>& Entry : Guilds.GetTerritoryMap().Sieges)
		{
			const FDASiege& Each = Entry.Value;
			if (!Each.IsOpen())
			{
				continue;
			}
			++Open;
			const bool bStarted = Each.Phase == EDASiegePhase::Active;
			Lines.Add(FString::Printf(TEXT("  siege %lld at %s: [%s] on [%s], %s, %s %s"), Each.Id, *Each.TerritoryId.ToString(),
				*GuildTagOf(Guilds, Each.Attacker), *GuildTagOf(Guilds, Each.Defender), *SiegePhaseName(Each.Phase),
				bStarted ? TEXT("ends in") : TEXT("starts in"),
				*DAAdminExtraRules::FormatSeconds((bStarted ? Each.EndsAt : Each.StartsAt) - Now)));
		}
		if (Open == 0)
		{
			Lines.Add(TEXT("  No open sieges."));
		}
		return FDAAdminResult::Ok(FString::Join(Lines, TEXT("\n")));
	}

#if DA_WITH_DEV_CHEATS
	static const int64 MaxGuildClockStep = 30 * 24 * 3600;

	/** "me" (or nothing) is the caller; otherwise an exact player name (any case) or a part only one player's name has. */
	static APlayerController* PickPlayer(const FDAAdminContext& Ctx, const FString& Word, FString& OutError)
	{
		if (Word.IsEmpty() || Word.Equals(TEXT("me"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("self"), ESearchCase::IgnoreCase))
		{
			if (!Ctx.Caller)
			{
				OutError = TEXT("Name a player; the server console has no body.");
			}
			return Ctx.Caller;
		}
		const AGameStateBase* GameState = Ctx.World ? Ctx.World->GetGameState() : nullptr;
		if (!GameState)
		{
			OutError = TEXT("No game state yet.");
			return nullptr;
		}
		APlayerController* PartialMatch = nullptr;
		int32 PartialCount = 0;
		for (APlayerState* Listed : GameState->PlayerArray)
		{
			APlayerController* ListedController = Listed ? Listed->GetPlayerController() : nullptr;
			if (!ListedController)
			{
				continue;
			}
			if (Listed->GetPlayerName().Equals(Word, ESearchCase::IgnoreCase))
			{
				return ListedController;
			}
			if (Listed->GetPlayerName().Contains(Word, ESearchCase::IgnoreCase))
			{
				PartialMatch = ListedController;
				++PartialCount;
			}
		}
		if (PartialCount == 1)
		{
			return PartialMatch;
		}
		OutError = PartialCount == 0 ? FString::Printf(TEXT("No player called \"%s\"."), *Word)
			: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Word, PartialCount);
		return nullptr;
	}

	static FString TierName(EDAZoneRiskTier Tier)
	{
		return StaticEnum<EDAZoneRiskTier>()->GetNameStringByValue(static_cast<int64>(Tier));
	}

	/** Every GAS attribute on UDAAttributeSet a person may set (IncomingDamage is a meta attribute, not a value). */
	static TArray<FGameplayAttribute> SettableAttributes()
	{
		TArray<FGameplayAttribute> Out;
		for (TFieldIterator<FProperty> It(UDAAttributeSet::StaticClass()); It; ++It)
		{
			if (FGameplayAttribute::IsGameplayAttributeDataProperty(*It))
			{
				const FGameplayAttribute Attribute(*It);
				if (Attribute != UDAAttributeSet::GetIncomingDamageAttribute())
				{
					Out.Add(Attribute);
				}
			}
		}
		return Out;
	}

	static FString AttributeList()
	{
		TArray<FString> Names;
		for (const FGameplayAttribute& Attribute : SettableAttributes())
		{
			Names.Add(Attribute.GetName());
		}
		return FString::Join(Names, TEXT(", "));
	}

	static FDAAdminResult SetAttr(FDAAdminContext& Ctx)
	{
		if (Ctx.Args.Num() < 2)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("Usage: da setattr <attribute> <value> [player]. Attributes: %s"), *AttributeList()));
		}
		FGameplayAttribute Chosen;
		for (const FGameplayAttribute& Attribute : SettableAttributes())
		{
			if (Attribute.GetName().Equals(Ctx.Args.Get(0), ESearchCase::IgnoreCase))
			{
				Chosen = Attribute;
			}
		}
		if (!Chosen.IsValid())
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No attribute \"%s\". Attributes: %s"), *Ctx.Args.Get(0), *AttributeList()));
		}
		double NewValue = 0.0;
		if (!Ctx.Args.GetFloat(1, NewValue) || !FMath::IsFinite(NewValue) || NewValue < -1000000.0 || NewValue > 1000000.0)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("\"%s\" is not a number from -1000000 to 1000000."), *Ctx.Args.Get(1)));
		}
		FString Error;
		APlayerController* Target = PickPlayer(Ctx, Ctx.Args.Get(2), Error);
		UAbilitySystemComponent* ASC = Target ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target->PlayerState) : nullptr;
		if (!ASC || !ASC->GetSet<UDAAttributeSet>())
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? FString(TEXT("That player has no ability system yet.")) : Error);
		}
		ASC->SetNumericAttributeBase(Chosen, static_cast<float>(NewValue));
		return FDAAdminResult::Ok(FString::Printf(TEXT("%s base %s = %.2f (now %.2f after effects and clamps)."),
			*UDAAdminSubsystem::GetPlayerName(Target), *Chosen.GetName(), NewValue, ASC->GetNumericAttribute(Chosen)));
	}

	static FDAAdminResult Infamy(FDAAdminContext& Ctx)
	{
		UDAInfamySubsystem* InfamySystem = UDAInfamySubsystem::Get(Ctx.World);
		if (!InfamySystem)
		{
			return FDAAdminResult::Fail(TEXT("Infamy is not running on this server."));
		}
		FString Error;
		if (Ctx.Args.Num() == 0)
		{
			APlayerController* Self = PickPlayer(Ctx, FString(), Error);
			if (!Self)
			{
				return FDAAdminResult::Fail(TEXT("Usage: da infamy <value> [player]"));
			}
			return FDAAdminResult::Ok(FString::Printf(TEXT("%s infamy %.1f (%s). Usage: da infamy <value> [player]"),
				*UDAAdminSubsystem::GetPlayerName(Self), InfamySystem->GetInfamy(Self->PlayerState),
				*UEnum::GetDisplayValueAsText(InfamySystem->GetInfamyTier(Self->PlayerState)).ToString()));
		}
		double NewInfamy = 0.0;
		if (!Ctx.Args.GetFloat(0, NewInfamy) || !FMath::IsFinite(NewInfamy) || NewInfamy < 0.0 || NewInfamy > 1000000.0)
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("\"%s\" is not a number from 0 to 1000000."), *Ctx.Args.Get(0)));
		}
		APlayerController* Target = PickPlayer(Ctx, Ctx.Args.Get(1), Error);
		if (!Target)
		{
			return FDAAdminResult::Fail(Error);
		}
		if (!InfamySystem->DevSetInfamy(Target->PlayerState, static_cast<float>(NewInfamy)))
		{
			return FDAAdminResult::Fail(TEXT("Could not set infamy: the player has no ID yet."));
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("%s infamy %.1f (%s)."), *UDAAdminSubsystem::GetPlayerName(Target),
			InfamySystem->GetInfamy(Target->PlayerState),
			*UEnum::GetDisplayValueAsText(InfamySystem->GetInfamyTier(Target->PlayerState)).ToString()));
	}

	static FDAAdminResult ZoneTier(FDAAdminContext& Ctx)
	{
		UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Ctx.World);
		if (!Zones)
		{
			return FDAAdminResult::Fail(TEXT("Zone risk is not running."));
		}
		if (Ctx.Args.Num() == 0)
		{
			EDAZoneRiskTier Forced = EDAZoneRiskTier::Safe;
			const bool bForced = Zones->DevGetTierOverride(Forced);
			const APawn* CallerPawn = Ctx.Caller ? Ctx.Caller->GetPawn() : nullptr;
			FString Here;
			if (CallerPawn)
			{
				Here = FString::Printf(TEXT(" Where you stand: %s."), *TierName(Zones->GetTierAt(CallerPawn->GetActorLocation())));
			}
			return FDAAdminResult::Ok(FString::Printf(TEXT("Override %s.%s Usage: da zonetier <safe|partial|full|off>"),
				bForced ? *FString::Printf(TEXT("on (%s)"), *TierName(Forced)) : TEXT("off"), *Here));
		}
		const EDAAdminTierChoice Choice = DAAdminExtraRules::ParseTierChoice(Ctx.Args.Get(0));
		switch (Choice)
		{
		case EDAAdminTierChoice::Off:
			Zones->DevSetTierOverride(false, EDAZoneRiskTier::Safe);
			return FDAAdminResult::Ok(TEXT("Zone override off; zones apply again."));
		case EDAAdminTierChoice::Safe:
		case EDAAdminTierChoice::Partial:
		case EDAAdminTierChoice::Full:
		{
			const EDAZoneRiskTier Tier = Choice == EDAAdminTierChoice::Safe ? EDAZoneRiskTier::Safe
				: Choice == EDAAdminTierChoice::Partial ? EDAZoneRiskTier::Partial : EDAZoneRiskTier::Full;
			Zones->DevSetTierOverride(true, Tier);
			return FDAAdminResult::Ok(FString::Printf(TEXT("Every death on this server now uses the %s tier. \"da zonetier off\" undoes it."), *TierName(Tier)));
		}
		default:
			return FDAAdminResult::Fail(TEXT("Use safe, partial, full or off."));
		}
	}

	static FDAAdminResult GuildCoins(FDAAdminContext& Ctx)
	{
		UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Ctx.World);
		if (!Guilds)
		{
			return FDAAdminResult::Fail(TEXT("Guilds are not running."));
		}
		int64 Pence = 0;
		if (Ctx.Args.Num() < 2 || !DAAdmin::ParseCoins(Ctx.Args.Rest(1), Pence) || Pence <= 0)
		{
			return FDAAdminResult::Fail(TEXT("Usage: da guildcoins <guild tag> <coin>  (a plain number is pence, or parts like 3l 4s 2d)"));
		}
		const FString Tag = Ctx.Args.Get(0);
		if (!Guilds->DevGrantTreasury(Tag, Pence))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("No guild with tag %s, or its treasury is full."), *Tag));
		}
		const FDAGuild* Found = Guilds->GetRoster().FindGuildByTag(Tag);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Added %lld to [%s]; treasury now %lld."), Pence, *Tag, Found ? Found->Treasury : 0));
	}

	static FDAAdminResult Siege(FDAAdminContext& Ctx)
	{
		UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Ctx.World);
		if (!Guilds)
		{
			return FDAAdminResult::Fail(TEXT("Guilds are not running."));
		}
		const FString Which = Ctx.Args.Get(0);
		const bool bStart = Which.Equals(TEXT("start"), ESearchCase::IgnoreCase);
		int64 SiegeId = 0;
		FName TerritoryId;
		if ((!bStart && !Which.Equals(TEXT("end"), ESearchCase::IgnoreCase)) || !DAAdminExtraRules::ParseSiegeTarget(Ctx.Args.Get(1), SiegeId, TerritoryId))
		{
			return FDAAdminResult::Fail(TEXT("Usage: da siege <start|end> <siege id | territory id>  (open sieges: da guildclock)"));
		}
		const FDATerritoryMap& Map = Guilds->GetTerritoryMap();
		const FDASiege* Found = nullptr;
		if (SiegeId > 0)
		{
			Found = Map.FindSiege(SiegeId);
		}
		else
		{
			for (const TPair<int64, FDASiege>& Entry : Map.Sieges)
			{
				if (Entry.Value.IsOpen() && Entry.Value.TerritoryId == TerritoryId)
				{
					Found = &Entry.Value;
					break;
				}
			}
		}
		if (!Found || !Found->IsOpen())
		{
			return FDAAdminResult::Fail(TEXT("No open siege there. Try: da guildclock"));
		}
		const int64 FoundId = Found->Id;
		// Moving the guild clock lets the territory rules run the siege exactly as they would at that time.
		const int64 Delta = (bStart ? Found->StartsAt : Found->EndsAt) - Guilds->GetNow() + 1;
		if (Delta <= 0)
		{
			return FDAAdminResult::Ok(TEXT("That moment has already passed; the next guild tick handles it."));
		}
		if (Delta > MaxGuildClockStep)
		{
			return FDAAdminResult::Fail(TEXT("That is more than 30 days ahead; move the clock in steps with da guildskip."));
		}
		Guilds->DevAdvanceClock(Delta);
		const FDASiege* After = Guilds->GetTerritoryMap().FindSiege(FoundId);
		return FDAAdminResult::Ok(FString::Printf(TEXT("Guild clock moved %s. Siege %lld is now %s."), *DAAdminExtraRules::FormatSeconds(Delta), FoundId,
			After ? *SiegePhaseName(After->Phase) : TEXT("over")));
	}

	static FDAAdminResult GuildSkip(FDAAdminContext& Ctx)
	{
		UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Ctx.World);
		if (!Guilds)
		{
			return FDAAdminResult::Fail(TEXT("Guilds are not running."));
		}
		double Seconds = 0.0;
		if (!DAAdmin::ParseDuration(Ctx.Args.Rest(0), Seconds) || Seconds < 1.0 || Seconds > static_cast<double>(MaxGuildClockStep))
		{
			return FDAAdminResult::Fail(TEXT("Length from 1s up to 30d, like 30m, 6h, 2d or \"1d 6h\" (a plain number is hours)."));
		}
		Guilds->DevAdvanceClock(static_cast<int64>(Seconds));
		return GuildClockReport(*Guilds);
	}
#endif // DA_WITH_DEV_CHEATS
}

void DAAdminBuiltins::RegisterExtraRules(FDAAdminRegistry& R)
{
	R.Register({TEXT("guildclock"), {}, TEXT(""),
		TEXT("Shows the guild clock and every open siege with its ID."), DAAdminExtraRulesPrivate::CatRules, EDAAdminRole::Moderator, false,
		[](FDAAdminContext& Ctx)
		{
			const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Ctx.World);
			return Guilds ? DAAdminExtraRulesPrivate::GuildClockReport(*Guilds) : FDAAdminResult::Fail(TEXT("Guilds are not running."));
		}});

#if DA_WITH_DEV_CHEATS
	R.Register({TEXT("setattr"), {}, TEXT("<attribute> <value> [player]"),
		TEXT("Sets a player's attribute base value (Health, Stamina, MaxHealth...). Developer builds only."), DAAdminExtraRulesPrivate::CatRules,
		EDAAdminRole::Developer, false, &DAAdminExtraRulesPrivate::SetAttr});

	R.Register({TEXT("infamy"), {}, TEXT("[value] [player]"),
		TEXT("Shows your infamy, or sets a player's infamy (0 clears it). Developer builds only."), DAAdminExtraRulesPrivate::CatRules,
		EDAAdminRole::Developer, false, &DAAdminExtraRulesPrivate::Infamy});

	R.Register({TEXT("zonetier"), {}, TEXT("[safe | partial | full | off]"),
		TEXT("Makes every death on the server use one zone tier, or turns that off. Developer builds only."), DAAdminExtraRulesPrivate::CatRules,
		EDAAdminRole::Developer, false, &DAAdminExtraRulesPrivate::ZoneTier});

	R.Register({TEXT("guildcoins"), {}, TEXT("<guild tag> <coin>"),
		TEXT("Adds coin to a guild's treasury out of nothing, for playtests. Developer builds only."), DAAdminExtraRulesPrivate::CatRules,
		EDAAdminRole::Developer, false, &DAAdminExtraRulesPrivate::GuildCoins});

	R.Register({TEXT("siege"), {}, TEXT("<start | end> <siege id | territory id>"),
		TEXT("Moves the guild clock to a siege's start or end so the territory rules run it. Developer builds only."), DAAdminExtraRulesPrivate::CatRules,
		EDAAdminRole::Developer, false, &DAAdminExtraRulesPrivate::Siege});

	R.Register({TEXT("guildskip"), {}, TEXT("<length>"),
		TEXT("Moves the guild clock forward (30m, 6h, 2d; at most 30d). Developer builds only."), DAAdminExtraRulesPrivate::CatRules,
		EDAAdminRole::Developer, false, &DAAdminExtraRulesPrivate::GuildSkip});
#endif
}
