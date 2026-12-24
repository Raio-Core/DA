// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Exploration commands: list the places in the world, mark them found, and go to them.

#include "DAAdminCommands.h"
#include "DAPlayerState.h"
#include "Discovery/DADiscoveryComponent.h"
#include "Discovery/DADiscoverySubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace DAAdminExplorationPrivate
{
	const FName CatExploration(TEXT("Exploration"));

	/** Exact id, with or without "Disc_", first; then a unique part of an id or name. */
	const FDADiscoveryPlace* FindPlace(const FDADiscoveryCatalog& Catalog, const FString& Word, FString& OutError)
	{
		const FDADiscoveryPlace* Partial = nullptr;
		int32 Matches = 0;
		for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
		{
			const FString Id = Place.Id.ToString();
			if (Id.Equals(Word, ESearchCase::IgnoreCase) || Id.Equals(TEXT("Disc_") + Word, ESearchCase::IgnoreCase))
			{
				return &Place;
			}
			if (!Word.IsEmpty() && (Id.Contains(Word, ESearchCase::IgnoreCase) || Place.Name.Contains(Word, ESearchCase::IgnoreCase)))
			{
				Partial = &Place;
				++Matches;
			}
		}
		if (Matches == 1)
		{
			return Partial;
		}
		OutError = Matches == 0
			? FString::Printf(TEXT("No place called \"%s\". \"da discoveries\" lists them."), *Word)
			: FString::Printf(TEXT("\"%s\" matches %d places; use more of the name."), *Word, Matches);
		return nullptr;
	}

	FDAAdminResult NotHere()
	{
		return FDAAdminResult::Fail(TEXT("Exploration is not running here."));
	}

	FDAAdminResult List(FDAAdminContext& Ctx)
	{
		const UDADiscoverySubsystem* Discoveries = UDADiscoverySubsystem::Get(Ctx.World);
		if (!Discoveries)
		{
			return NotHere();
		}
		const UDADiscoveryComponent* Journal = Ctx.Caller ? UDADiscoveryComponent::FindFor(Ctx.Caller->GetPawn()) : nullptr;
		const FDADiscoveryCatalog& Catalog = Discoveries->GetCatalog();
		FString Out;
		for (const FDADiscoverySet& SetRow : Catalog.GetSets())
		{
			Out += FString::Printf(TEXT("%s:\n"), *SetRow.Name);
			for (const FDADiscoveryPlace& Place : Catalog.GetPlaces())
			{
				if (Place.Set != SetRow.Id)
				{
					continue;
				}
				const uint8 State = Journal ? Journal->GetRecord().Get(Place.Id) : 0;
				const FString* First = Discoveries->GetFirstFinders().Find(Place.Id);
				Out += FString::Printf(TEXT("  %s (%s)%s%s%s\n"), *Place.Id.ToString(), *Place.Name, Place.bHidden ? TEXT(" hidden") : TEXT(""),
					(State & DADiscoveryState::Studied) != 0 ? TEXT(", studied") : (State & DADiscoveryState::Found) != 0 ? TEXT(", found") : TEXT(""),
					First ? *FString::Printf(TEXT(", first: %s"), **First) : TEXT(""));
			}
		}
		return FDAAdminResult::Ok(Out.IsEmpty() ? FString(TEXT("There are no places to discover.")) : Out);
	}

	FDAAdminResult Discover(FDAAdminContext& Ctx)
	{
		UDADiscoverySubsystem* Discoveries = UDADiscoverySubsystem::Get(Ctx.World);
		ADAPlayerState* Player = Ctx.Caller ? Ctx.Caller->GetPlayerState<ADAPlayerState>() : nullptr;
		if (!Discoveries || !Player)
		{
			return NotHere();
		}
		TArray<FName> Ids;
		const FString Word = Ctx.Args.Get(0);
		if (Word.Equals(TEXT("all"), ESearchCase::IgnoreCase))
		{
			for (const FDADiscoveryPlace& Place : Discoveries->GetCatalog().GetPlaces())
			{
				Ids.Add(Place.Id);
			}
		}
		else
		{
			FString Error;
			const FDADiscoveryPlace* Place = FindPlace(Discoveries->GetCatalog(), Word, Error);
			if (!Place)
			{
				return FDAAdminResult::Fail(Error);
			}
			Ids.Add(Place->Id);
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("Marked %d place(s) found. Nothing was given."), Discoveries->ServerReveal(*Player, Ids)));
	}

	FDAAdminResult GoTo(FDAAdminContext& Ctx)
	{
		UDADiscoverySubsystem* Discoveries = UDADiscoverySubsystem::Get(Ctx.World);
		APawn* Pawn = Ctx.Caller ? Ctx.Caller->GetPawn() : nullptr;
		if (!Discoveries || !Pawn)
		{
			return NotHere();
		}
		FString Error;
		const FDADiscoveryPlace* Place = FindPlace(Discoveries->GetCatalog(), Ctx.Args.Get(0), Error);
		if (!Place)
		{
			return FDAAdminResult::Fail(Error);
		}
		const FName Id = Place->Id;
		const FString Name = Place->Name;
		FVector Location;
		if (!Discoveries->WakeSite(Id, Location))
		{
			return FDAAdminResult::Fail(FString::Printf(TEXT("%s is not in this level."), *Name));
		}
		// A few steps short of the marker and above the ground, looking at it.
		const bool bMoved = Pawn->TeleportTo(Location + FVector(-300.0, 0.0, 150.0), FRotator::ZeroRotator, false, true);
		return bMoved ? FDAAdminResult::Ok(FString::Printf(TEXT("You are at %s."), *Name)) : FDAAdminResult::Fail(TEXT("Could not move there."));
	}
}

namespace DAAdminBuiltins
{
	void RegisterExploration(FDAAdminRegistry& Registry)
	{
		using namespace DAAdminExplorationPrivate;
		Registry.Register({TEXT("discoveries"), {TEXT("places")}, TEXT(""), TEXT("Lists every place to discover, by collection, with who found it first."),
			CatExploration, EDAAdminRole::GameMaster, false, &List});
		Registry.Register({TEXT("discover"), {}, TEXT("<place|all>"), TEXT("Marks places found in your own journal. Gives no finds and takes no first finds."),
			CatExploration, EDAAdminRole::GameMaster, true, &Discover});
		Registry.Register({TEXT("gotosite"), {}, TEXT("<place>"), TEXT("Takes you to a place to discover."),
			CatExploration, EDAAdminRole::GameMaster, true, &GoTo});
	}
}
