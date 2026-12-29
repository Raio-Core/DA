// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The first set of admin commands. Each command is one Register call so a designer reading this file can see
// its name, who may run it and what it does in one place. Other modules add their own the same way.
//
// Commands inside #if DA_WITH_DEV_CHEATS are compiled out of Shipping builds entirely; the rest stay in Shipping
// and are locked by role on the server.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdmin.h"
#include "DAAdminCommands.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemTypes.h"

namespace DAAdminBuiltins
{
	// ---- Helpers ----

	static const FName CatInfo(TEXT("Info"));
	static const FName CatPlayers(TEXT("Players"));
	static const FName CatMovement(TEXT("Movement"));
	static const FName CatVitals(TEXT("Vitals"));
	static const FName CatItems(TEXT("Items"));

	static bool IsSelfWord(const FString& Word)
	{
		return Word.IsEmpty() || Word.Equals(TEXT("me"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("self"), ESearchCase::IgnoreCase);
	}

	static bool IsTargetWord(const FString& Word)
	{
		return Word.Equals(TEXT("target"), ESearchCase::IgnoreCase) || Word.Equals(TEXT("t"), ESearchCase::IgnoreCase);
	}

	static APawn* CallerPawn(const FDAAdminContext& Ctx)
	{
		return Ctx.Caller ? Ctx.Caller->GetPawn() : nullptr;
	}

	static FString FormatLocation(const FVector& V)
	{
		return FString::Printf(TEXT("%.0f %.0f %.0f"), V.X, V.Y, V.Z);
	}

	/** Exact name first (any case), then a unique partial match. */
	static APlayerController* FindPlayer(UWorld* World, const FString& Name, FString& OutError)
	{
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		if (!GameState)
		{
			OutError = TEXT("No game state yet.");
			return nullptr;
		}
		// Every name contains the empty string, so a missing name would match whoever happens to be online.
		if (Name.TrimStartAndEnd().IsEmpty())
		{
			OutError = TEXT("Name a player.");
			return nullptr;
		}
		APlayerController* Partial = nullptr;
		int32 PartialCount = 0;
		for (APlayerState* PS : GameState->PlayerArray)
		{
			APlayerController* PC = PS ? PS->GetPlayerController() : nullptr;
			if (!PC)
			{
				continue;
			}
			const FString PlayerName = PS->GetPlayerName();
			if (PlayerName.Equals(Name, ESearchCase::IgnoreCase))
			{
				return PC;
			}
			if (PlayerName.Contains(Name, ESearchCase::IgnoreCase))
			{
				Partial = PC;
				++PartialCount;
			}
		}
		if (PartialCount == 1)
		{
			return Partial;
		}
		OutError = PartialCount == 0
			? FString::Printf(TEXT("No player called \"%s\"."), *Name)
			: FString::Printf(TEXT("\"%s\" matches %d players; type more of the name."), *Name, PartialCount);
		return nullptr;
	}

	/** "me" (or nothing) is the caller; anything else is a player name. */
	static APlayerController* ResolvePlayer(const FDAAdminContext& Ctx, const FString& Word, FString& OutError)
	{
		if (IsSelfWord(Word))
		{
			if (!Ctx.Caller)
			{
				OutError = TEXT("Name a player; the server console has no body.");
			}
			return Ctx.Caller;
		}
		return FindPlayer(Ctx.World, Word, OutError);
	}

	/** What the caller is looking at, along the camera, up to TargetTraceDistance. */
	static bool TraceFromView(const FDAAdminContext& Ctx, FHitResult& OutHit)
	{
		if (!Ctx.Caller || !Ctx.World)
		{
			return false;
		}
		FVector Start;
		FRotator Rotation;
		Ctx.Caller->GetPlayerViewPoint(Start, Rotation);
		const FVector End = Start + Rotation.Vector() * GetDefault<UDAAdminSettings>()->TargetTraceDistance;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminTarget), /*bTraceComplex*/ false);
		if (APawn* Pawn = CallerPawn(Ctx))
		{
			Params.AddIgnoredActor(Pawn);
		}
		return Ctx.World->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
	}

	/** "me", "target" (what you look at) or a player name; returns the actor to act on. */
	static AActor* ResolveActor(const FDAAdminContext& Ctx, const FString& Word, FString& OutError)
	{
		if (IsTargetWord(Word))
		{
			FHitResult Hit;
			if (TraceFromView(Ctx, Hit) && Hit.GetActor())
			{
				return Hit.GetActor();
			}
			OutError = TEXT("You are not looking at anything.");
			return nullptr;
		}
		APlayerController* PC = ResolvePlayer(Ctx, Word, OutError);
		if (PC && !PC->GetPawn())
		{
			OutError = FString::Printf(TEXT("%s has no body right now."), *UDAAdminSubsystem::GetPlayerName(PC));
			return nullptr;
		}
		return PC ? PC->GetPawn() : nullptr;
	}

	static EDAAdminRole RoleOf(const APlayerController* PC)
	{
		const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(PC);
		return Admin ? Admin->GetRole() : EDAAdminRole::None;
	}

	/** Staff may act on themselves and on anyone of a lower role, never on an equal or higher one. */
	static bool CanActOn(const FDAAdminContext& Ctx, const APlayerController* Target, FString& OutError)
	{
		if (!Target || Target == Ctx.Caller || Ctx.Role == EDAAdminRole::Owner)
		{
			return true;
		}
		if (RoleOf(Target) >= Ctx.Role)
		{
			OutError = FString::Printf(TEXT("%s is %s; you cannot do that to them."),
				*UDAAdminSubsystem::GetPlayerName(Target), *DAAdmin::RoleName(RoleOf(Target)));
			return false;
		}
		return true;
	}

	static APlayerController* ControllerOf(const AActor* Actor)
	{
		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	}

	static UAbilitySystemComponent* AbilitySystemOf(const AActor* Actor)
	{
		return Actor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor) : nullptr;
	}

	static ADAPlayerState* DAPlayerStateOf(const APlayerController* PC)
	{
		return PC ? PC->GetPlayerState<ADAPlayerState>() : nullptr;
	}

	static bool TeleportActor(AActor* Actor, const FVector& Destination)
	{
		return Actor && Actor->TeleportTo(Destination, Actor->GetActorRotation(), /*bIsATest*/ false, /*bNoCheck*/ false);
	}

	/** Spot a little in front of an actor, at its height, so two bodies do not overlap. */
	static FVector InFrontOf(const AActor* Actor, float Distance = 150.f)
	{
		const FVector Forward = FVector(Actor->GetActorForwardVector().X, Actor->GetActorForwardVector().Y, 0.f).GetSafeNormal();
		return Actor->GetActorLocation() + Forward * Distance;
	}

	// ---- Info ----

	static void RegisterInfo(FDAAdminRegistry& R)
	{
		R.Register({TEXT("help"), {TEXT("?"), TEXT("commands")}, TEXT("[command]"),
			TEXT("Lists the commands you can use, or explains one."), CatInfo, EDAAdminRole::None, false,
			[](FDAAdminContext& Ctx)
			{
				const TConstArrayView<FDAAdminCommandRule> Rules = GetDefault<UDAAdminSettings>()->CommandRules;
				if (Ctx.Args.Num() > 0)
				{
					const FDAAdminCommand* C = FDAAdminRegistry::Get().Find(FName(*Ctx.Args.Get(0)));
					if (!C || !FDAAdminRegistry::IsAllowed(*C, Ctx.Role, Rules))
					{
						return FDAAdminResult::Fail(FString::Printf(TEXT("Unknown command \"%s\"."), *Ctx.Args.Get(0)));
					}
					bool bDisabled = false;
					const EDAAdminRole MinRole = FDAAdminRegistry::ResolveMinRole(*C, Rules, bDisabled);
					FString Aliases;
					for (const FName& A : C->Aliases)
					{
						Aliases += TEXT(" ") + A.ToString();
					}
					return FDAAdminResult::Ok(FString::Printf(TEXT("da %s %s\n%s\nNeeds: %s%s"),
						*C->Name.ToString(), *C->Usage, *C->Help, *DAAdmin::RoleName(MinRole),
						Aliases.IsEmpty() ? TEXT("") : *(TEXT("\nAlso:") + Aliases)));
				}

				FString Out = FString::Printf(TEXT("You are %s. Commands (da help <command> for details):"), *DAAdmin::RoleName(Ctx.Role));
				FName Category;
				FString Row;
				for (const FDAAdminCommand* C : FDAAdminRegistry::Get().GetAll())
				{
					if (!FDAAdminRegistry::IsAllowed(*C, Ctx.Role, Rules))
					{
						continue;
					}
					if (C->Category != Category)
					{
						if (!Row.IsEmpty())
						{
							Out += TEXT("\n") + Row;
						}
						Category = C->Category;
						Row = Category.ToString() + TEXT(":");
					}
					Row += TEXT(" ") + C->Name.ToString();
				}
				if (!Row.IsEmpty())
				{
					Out += TEXT("\n") + Row;
				}
				return FDAAdminResult::Ok(Out);
			}});

		R.Register({TEXT("whoami"), {}, TEXT(""),
			TEXT("Shows your name, role and player ID (the ID goes in Project Settings > DarkAge Admin > Grants)."),
			CatInfo, EDAAdminRole::None, false,
			[](FDAAdminContext& Ctx)
			{
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s, %s, ID %s"),
					*UDAAdminSubsystem::GetPlayerName(Ctx.Caller), *DAAdmin::RoleName(Ctx.Role),
					Ctx.Caller ? *UDAAdminSubsystem::GetPlayerId(Ctx.Caller) : TEXT("(server console)")));
			}});

		R.Register({TEXT("where"), {TEXT("loc"), TEXT("pos")}, TEXT("[player]"),
			TEXT("Prints a location you can paste back into \"da tp\"."), CatInfo, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AActor* Actor = ResolveActor(Ctx, Ctx.Args.Get(0), Error);
				if (!Actor)
				{
					return FDAAdminResult::Fail(Error);
				}
				const FRotator Rot = Actor->GetActorRotation();
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s on %s: da tp %s  (yaw %.0f)"),
					*Actor->GetName(), *Ctx.World->GetMapName(), *FormatLocation(Actor->GetActorLocation()), Rot.Yaw));
			}});

		R.Register({TEXT("players"), {TEXT("who")}, TEXT(""),
			TEXT("Lists everyone online with role, ID and location."), CatInfo, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				const AGameStateBase* GameState = Ctx.World->GetGameState();
				if (!GameState)
				{
					return FDAAdminResult::Fail(TEXT("No game state yet."));
				}
				FString Out = FString::Printf(TEXT("%d online:"), GameState->PlayerArray.Num());
				for (APlayerState* PS : GameState->PlayerArray)
				{
					if (!PS)
					{
						continue;
					}
					const APlayerController* PC = PS->GetPlayerController();
					const APawn* Pawn = PS->GetPawn();
					Out += FString::Printf(TEXT("\n  %s  [%s]  %s  %s  ping %.0f"),
						*PS->GetPlayerName(), *DAAdmin::RoleName(RoleOf(PC)),
						PS->GetUniqueId().IsValid() ? *PS->GetUniqueId().ToString() : TEXT("-"),
						Pawn ? *FormatLocation(Pawn->GetActorLocation()) : TEXT("(no body)"),
						PS->GetPingInMilliseconds());
				}
				return FDAAdminResult::Ok(Out);
			}});
	}

	// ---- Players ----

	static void RegisterPlayers(FDAAdminRegistry& R)
	{
		R.Register({TEXT("goto"), {}, TEXT("<player>"),
			TEXT("Teleports you next to a player."), CatPlayers, EDAAdminRole::Moderator, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				APlayerController* Target = FindPlayer(Ctx.World, Ctx.Args.Get(0), Error);
				if (!Target || !Target->GetPawn() || !CallerPawn(Ctx))
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("Both of you need a body.") : Error);
				}
				return TeleportActor(CallerPawn(Ctx), InFrontOf(Target->GetPawn()))
					? FDAAdminResult::Ok(FString::Printf(TEXT("Went to %s."), *UDAAdminSubsystem::GetPlayerName(Target)))
					: FDAAdminResult::Fail(TEXT("No room to stand there."));
			}});

		R.Register({TEXT("bring"), {TEXT("summon")}, TEXT("<player>"),
			TEXT("Teleports a player in front of you."), CatPlayers, EDAAdminRole::Moderator, true,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				APlayerController* Target = FindPlayer(Ctx.World, Ctx.Args.Get(0), Error);
				if (!Target || !Target->GetPawn() || !CallerPawn(Ctx))
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("Both of you need a body.") : Error);
				}
				if (!CanActOn(Ctx, Target, Error))
				{
					return FDAAdminResult::Fail(Error);
				}
				return TeleportActor(Target->GetPawn(), InFrontOf(CallerPawn(Ctx)))
					? FDAAdminResult::Ok(FString::Printf(TEXT("Brought %s."), *UDAAdminSubsystem::GetPlayerName(Target)))
					: FDAAdminResult::Fail(TEXT("No room in front of you."));
			}});

		R.Register({TEXT("kick"), {}, TEXT("<player> [reason]"),
			TEXT("Disconnects a player with an optional reason."), CatPlayers, EDAAdminRole::Moderator, false,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				APlayerController* Target = FindPlayer(Ctx.World, Ctx.Args.Get(0), Error);
				if (!Target)
				{
					return FDAAdminResult::Fail(Error);
				}
				if (Target == Ctx.Caller || !CanActOn(Ctx, Target, Error))
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("You cannot kick yourself.") : Error);
				}
				AGameModeBase* GameMode = Ctx.World->GetAuthGameMode();
				if (!GameMode || !GameMode->GameSession)
				{
					return FDAAdminResult::Fail(TEXT("No game session to kick from."));
				}
				const FString Reason = Ctx.Args.Num() > 1 ? Ctx.Args.Rest(1) : FString(TEXT("Removed by a moderator."));
				const FString Name = UDAAdminSubsystem::GetPlayerName(Target);
				return UDAAdminSubsystem::RemovePlayer(Target, FString::Printf(TEXT("You were removed from this server. Reason: %s"), *Reason))
					? FDAAdminResult::Ok(FString::Printf(TEXT("Kicked %s: %s"), *Name, *Reason))
					: FDAAdminResult::Fail(FString::Printf(TEXT("Could not kick %s."), *Name));
			}});

		R.Register({TEXT("role"), {TEXT("setrole")}, TEXT("<player> <none|mod|gm|dev|owner>"),
			TEXT("Gives a player a role, saved across restarts (none removes it). You can only give roles below your own."),
			CatPlayers, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				APlayerController* Target = FindPlayer(Ctx.World, Ctx.Args.Get(0), Error);
				EDAAdminRole NewRole = EDAAdminRole::None;
				if (!Target)
				{
					return FDAAdminResult::Fail(Error);
				}
				if (!DAAdmin::ParseRole(Ctx.Args.Get(1), NewRole))
				{
					return FDAAdminResult::Fail(TEXT("Role must be none, mod, gm, dev or owner."));
				}
				if (Ctx.Role != EDAAdminRole::Owner && (NewRole >= Ctx.Role || !CanActOn(Ctx, Target, Error) || Target == Ctx.Caller))
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("You can only give roles below your own, to players below you.") : Error);
				}
				UDAAdminSubsystem* Admin = UDAAdminSubsystem::Get(Ctx.World);
				if (!Admin)
				{
					return FDAAdminResult::Fail(TEXT("Admin subsystem missing."));
				}
				Admin->SetSessionRole(Target, NewRole, Ctx.Caller ? UDAAdminSubsystem::GetPlayerName(Ctx.Caller) : FString(TEXT("server console")));
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s is now %s (saved; see da roles)."),
					*UDAAdminSubsystem::GetPlayerName(Target), *DAAdmin::RoleName(NewRole)));
			}});
	}

	// ---- Movement ----

	static FDAAdminResult SetMove(FDAAdminContext& Ctx, EDAAdminMoveMode Mode, const TCHAR* Label)
	{
		if (!Ctx.CallerAdmin)
		{
			return FDAAdminResult::Fail(TEXT("No admin component."));
		}
		Ctx.CallerAdmin->SetMoveMode(Mode);
		return FDAAdminResult::Ok(Label);
	}

	static void RegisterMovement(FDAAdminRegistry& R)
	{
		R.Register({TEXT("tp"), {TEXT("teleport")}, TEXT("<x> <y> <z> | <player> | target"),
			TEXT("Teleports you to a location, to a player, or to the spot you are looking at."),
			CatMovement, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx)
			{
				APawn* Pawn = CallerPawn(Ctx);
				if (!Pawn)
				{
					return FDAAdminResult::Fail(TEXT("You have no body."));
				}
				FVector Destination;
				double X = 0, Y = 0, Z = 0;
				if (Ctx.Args.GetFloat(0, X) && Ctx.Args.GetFloat(1, Y) && Ctx.Args.GetFloat(2, Z))
				{
					Destination = FVector(X, Y, Z);
				}
				else if (IsTargetWord(Ctx.Args.Get(0)))
				{
					FHitResult Hit;
					if (!TraceFromView(Ctx, Hit))
					{
						return FDAAdminResult::Fail(TEXT("You are not looking at anything."));
					}
					Destination = Hit.ImpactPoint + Hit.ImpactNormal * 50.f + FVector(0.0, 0.0, Pawn->GetSimpleCollisionHalfHeight());
				}
				else if (Ctx.Args.Num() == 1)
				{
					FString Error;
					APlayerController* Target = FindPlayer(Ctx.World, Ctx.Args.Get(0), Error);
					if (!Target || !Target->GetPawn())
					{
						return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no body.") : Error);
					}
					Destination = InFrontOf(Target->GetPawn());
				}
				else
				{
					return FDAAdminResult::Fail(TEXT("Usage: da tp <x> <y> <z> | <player> | target"));
				}
				return TeleportActor(Pawn, Destination)
					? FDAAdminResult::Ok(FString::Printf(TEXT("Teleported to %s."), *FormatLocation(Destination)))
					: FDAAdminResult::Fail(TEXT("No room to stand there (try ghost first)."));
			}});

		R.Register({TEXT("tpf"), {TEXT("forward")}, TEXT("[distance cm]"),
			TEXT("Teleports you forward along where you are looking."), CatMovement, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx)
			{
				APawn* Pawn = CallerPawn(Ctx);
				if (!Pawn)
				{
					return FDAAdminResult::Fail(TEXT("You have no body."));
				}
				double Distance = GetDefault<UDAAdminSettings>()->DefaultForwardTeleport;
				Ctx.Args.GetFloat(0, Distance);
				FVector ViewLocation;
				FRotator ViewRotation;
				Ctx.Caller->GetPlayerViewPoint(ViewLocation, ViewRotation);
				const FVector Destination = Pawn->GetActorLocation() + ViewRotation.Vector() * Distance;
				return TeleportActor(Pawn, Destination)
					? FDAAdminResult::Ok(FString::Printf(TEXT("Moved %.0f cm."), Distance))
					: FDAAdminResult::Fail(TEXT("No room there."));
			}});

		R.Register({TEXT("fly"), {}, TEXT(""),
			TEXT("Fly with collision. Space rises, Left Ctrl sinks (keys in settings)."), CatMovement, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx) { return SetMove(Ctx, EDAAdminMoveMode::Fly, TEXT("Flying. \"da walk\" to land.")); }});

		R.Register({TEXT("ghost"), {TEXT("noclip")}, TEXT(""),
			TEXT("Fly through walls and terrain."), CatMovement, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx) { return SetMove(Ctx, EDAAdminMoveMode::Ghost, TEXT("Ghosting. \"da walk\" to return.")); }});

		R.Register({TEXT("walk"), {}, TEXT(""),
			TEXT("Back to normal walking with collision."), CatMovement, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx) { return SetMove(Ctx, EDAAdminMoveMode::Walk, TEXT("Walking.")); }});

		R.Register({TEXT("speed"), {}, TEXT("<multiplier>"),
			TEXT("Multiplies your walk and fly speed (1 = normal)."), CatMovement, EDAAdminRole::GameMaster, true,
			[](FDAAdminContext& Ctx)
			{
				double Multiplier = 1.0;
				if (!Ctx.Args.GetFloat(0, Multiplier) || Multiplier <= 0.0)
				{
					return FDAAdminResult::Fail(TEXT("Usage: da speed <multiplier>, e.g. da speed 3"));
				}
				Ctx.CallerAdmin->SetSpeedMultiplier(static_cast<float>(Multiplier));
				return FDAAdminResult::Ok(FString::Printf(TEXT("Speed x%.2f."), Ctx.CallerAdmin->GetSpeedMultiplier()));
			}});
	}

	// ---- Vitals ----

	static void RegisterVitals(FDAAdminRegistry& R)
	{
		R.Register({TEXT("heal"), {}, TEXT("[me|target|player]"),
			TEXT("Fills health, shield, stamina and mana."), CatVitals, EDAAdminRole::GameMaster, false,
			[](FDAAdminContext& Ctx)
			{
				FString Error;
				AActor* Actor = ResolveActor(Ctx, Ctx.Args.Get(0), Error);
				UAbilitySystemComponent* ASC = AbilitySystemOf(Actor);
				if (!ASC)
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? FString::Printf(TEXT("%s has no health to heal."), *GetNameSafe(Actor)) : Error);
				}
				const auto Fill = [ASC](const FGameplayAttribute& Current, const FGameplayAttribute& Max)
				{
					if (ASC->HasAttributeSetForAttribute(Current))
					{
						ASC->SetNumericAttributeBase(Current, ASC->GetNumericAttribute(Max));
					}
				};
				Fill(UDAAttributeSet::GetHealthAttribute(), UDAAttributeSet::GetMaxHealthAttribute());
				Fill(UDAAttributeSet::GetShieldAttribute(), UDAAttributeSet::GetMaxShieldAttribute());
				Fill(UDAAttributeSet::GetStaminaAttribute(), UDAAttributeSet::GetMaxStaminaAttribute());
				Fill(UDAAttributeSet::GetManaAttribute(), UDAAttributeSet::GetMaxManaAttribute());
				return FDAAdminResult::Ok(FString::Printf(TEXT("Healed %s."), *Actor->GetName()));
			}});

#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("god"), {}, TEXT("[on|off] [player]"),
			TEXT("Takes no damage. Toggles when on/off is left out. Developer builds only."), CatVitals, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				bool bWanted = false;
				const bool bExplicit = Ctx.Args.GetBool(0, bWanted);
				FString Error;
				APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(bExplicit ? 1 : 0), Error);
				UDAAdminComponent* Admin = UDAAdminComponent::FindFor(Target);
				if (!Admin)
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no admin component.") : Error);
				}
				if (!CanActOn(Ctx, Target, Error))
				{
					return FDAAdminResult::Fail(Error);
				}
				Admin->SetGodMode(bExplicit ? bWanted : !Admin->IsGodMode());
				return FDAAdminResult::Ok(FString::Printf(TEXT("God mode %s for %s."),
					Admin->IsGodMode() ? TEXT("on") : TEXT("off"), *UDAAdminSubsystem::GetPlayerName(Target)));
			}});

		R.Register({TEXT("kill"), {TEXT("slay")}, TEXT("[target|me|player]"),
			TEXT("Kills what you look at (default), yourself or a player. Developer builds only."), CatVitals, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const FString Word = Ctx.Args.Num() > 0 ? Ctx.Args.Get(0) : FString(TEXT("target"));
				FString Error;
				AActor* Actor = ResolveActor(Ctx, Word, Error);
				if (!Actor)
				{
					return FDAAdminResult::Fail(Error);
				}
				if (!CanActOn(Ctx, ControllerOf(Actor), Error))
				{
					return FDAAdminResult::Fail(Error);
				}
				UAbilitySystemComponent* ASC = AbilitySystemOf(Actor);
				const UDAAttributeSet* Attributes = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
				if (!Attributes)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("%s cannot die."), *Actor->GetName()));
				}
				// GetSet only hands out const; the set is owned by this server-side ASC, so changing it is safe.
				const_cast<UDAAttributeSet*>(Attributes)->ForceOutOfHealth(CallerPawn(Ctx));
				return FDAAdminResult::Ok(FString::Printf(TEXT("Killed %s."), *Actor->GetName()));
			}});
#endif
	}

	// ---- Items and coin ----

	static FDAAdminResult ChangeCoins(FDAAdminContext& Ctx, bool bGive)
	{
		int64 Pence = 0;
		if (!DAAdmin::ParseCoins(Ctx.Args.Get(0), Pence) || Pence <= 0)
		{
			return FDAAdminResult::Fail(TEXT("Amount: pence (\"250\") or \"3l4s2d\" (quote it if you use spaces)."));
		}
		FString Error;
		APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(1), Error);
		ADAPlayerState* PS = DAPlayerStateOf(Target);
		UDAWalletComponent* Wallet = PS ? PS->GetWalletComponent() : nullptr;
		if (!Wallet)
		{
			return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no purse.") : Error);
		}
		if (!bGive && !CanActOn(Ctx, Target, Error))
		{
			return FDAAdminResult::Fail(Error);
		}
		FDAEconomyReasonScope Why(DAEconomyReasons::Admin);
		const bool bDone = bGive ? Wallet->AddCoins(Pence) : Wallet->RemoveCoins(Pence);
		if (!bDone)
		{
			return FDAAdminResult::Fail(bGive ? TEXT("Purse is full.") : TEXT("They do not have that much."));
		}
		// An admin's hand makes or destroys coin: Admin is a named faucet-or-sink, so the audit sees it and lets it pass.
		if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(Wallet))
		{
			Economy->PostCoin(DAEconomyHolders::World, bGive ? -Pence : Pence);
		}
		return FDAAdminResult::Ok(FString::Printf(TEXT("%s %lld pence %s %s. Purse now %lld."),
			bGive ? TEXT("Gave") : TEXT("Took"), Pence, bGive ? TEXT("to") : TEXT("from"),
			*UDAAdminSubsystem::GetPlayerName(Target), Wallet->GetCoins()));
	}

	static void RegisterItems(FDAAdminRegistry& R)
	{
		R.Register({TEXT("takecoin"), {}, TEXT("<amount> [player]"),
			TEXT("Removes coin from a purse (refunds, exploit clean-up)."), CatItems, EDAAdminRole::GameMaster, false,
			[](FDAAdminContext& Ctx) { return ChangeCoins(Ctx, false); }});

#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("coin"), {TEXT("givecoin"), TEXT("money")}, TEXT("<amount> [player]"),
			TEXT("Adds coin to a purse. Developer builds only."), CatItems, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx) { return ChangeCoins(Ctx, true); }});

		R.Register({TEXT("give"), {TEXT("item")}, TEXT("<item id> [count] [player]"),
			TEXT("Puts items in a bag. Developer builds only."), CatItems, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				const FName ItemId(*Ctx.Args.Get(0));
				const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Ctx.World);
				if (ItemId.IsNone() || !Catalog || !Catalog->FindItemDefinition(ItemId))
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("No item with ID \"%s\"."), *Ctx.Args.Get(0)));
				}
				int64 Count = 1;
				int32 PlayerArg = 1;
				if (Ctx.Args.GetInt(1, Count))
				{
					PlayerArg = 2;
				}
				if (Count <= 0 || Count > 100000)
				{
					return FDAAdminResult::Fail(TEXT("Count must be 1 to 100000."));
				}
				FString Error;
				APlayerController* Target = ResolvePlayer(Ctx, Ctx.Args.Get(PlayerArg), Error);
				ADAPlayerState* PS = DAPlayerStateOf(Target);
				UDAInventoryComponent* Inventory = PS ? PS->GetInventoryComponent() : nullptr;
				if (!Inventory)
				{
					return FDAAdminResult::Fail(Error.IsEmpty() ? TEXT("That player has no bag.") : Error);
				}
				const EDAInventoryResult Result = Inventory->AddItem(ItemId, static_cast<int32>(Count));
				if (Result != EDAInventoryResult::Success)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("Could not give %s: %s"), *ItemId.ToString(),
						*StaticEnum<EDAInventoryResult>()->GetNameStringByValue(static_cast<int64>(Result))));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("Gave %lld x %s to %s."), Count, *ItemId.ToString(),
					*UDAAdminSubsystem::GetPlayerName(Target)));
			}});
#endif
	}

	void RegisterAll(FDAAdminRegistry& Registry)
	{
		RegisterInfo(Registry);
		RegisterPlayers(Registry);
		RegisterMovement(Registry);
		RegisterVitals(Registry);
		RegisterItems(Registry);
	}
}
