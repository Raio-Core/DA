// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Server handlers for the admin commands that change the game. Every handler here runs only after
// FDAAdminCommandRegistry::Dispatch has checked the caller's role and argument count; each one still validates
// its own arguments against the server's data (catalog, players, subsystems) and changes state only through the
// same server APIs gameplay uses. Read-only views live in DAAdminDebugViews.cpp.

#include "DAAdminCommandsInternal.h"

#if WITH_DA_ADMIN

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdmin.h"
#include "DAAdminBlock.h"
#include "DAAdminBuildPresets.h"
#include "DAAdminComponent.h"
#include "DAAdminPrefabSet.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DAGameplayTags.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Items/DAItemDefinition.h"
#include "Materials/MaterialInterface.h"
#include "Territory/DATerritoryMap.h"
#include "World/DAWorldEnvironment.h"
#include "Zones/DAZoneRiskSubsystem.h"

namespace DAAdminCommandsPrivate
{
	using FArgs = TArray<FString>;

	ADAPlayerState* GetDAPlayerState(const APlayerController* Controller)
	{
		return Controller ? Controller->GetPlayerState<ADAPlayerState>() : nullptr;
	}

	UAbilitySystemComponent* GetASC(const APlayerController* Controller)
	{
		return Controller ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Controller->PlayerState) : nullptr;
	}

	FString NameOf(const APlayerController* Controller)
	{
		const APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr;
		return PlayerState ? PlayerState->GetPlayerName() : GetNameSafe(Controller);
	}

	bool ParseCount(const FString& Text, int32 Max, int32& OutCount, FDAAdminReply& Reply)
	{
		int64 Value = 0;
		if (!FDAAdminCommandLine::ParseInt64(Text, Value) || Value < 1 || Value > Max)
		{
			Reply.Add(FString::Printf(TEXT("'%s' is not a count from 1 to %d."), *Text, Max));
			return false;
		}
		OutCount = static_cast<int32>(Value);
		return true;
	}

	bool ParseNumber(const FString& Text, double Min, double Max, double& OutValue, FDAAdminReply& Reply)
	{
		double Value = 0.0;
		if (!FDAAdminCommandLine::ParseDouble(Text, Value) || Value < Min || Value > Max)
		{
			Reply.Add(FString::Printf(TEXT("'%s' is not a number from %g to %g."), *Text, Min, Max));
			return false;
		}
		OutValue = Value;
		return true;
	}

	/**
	 * A player by "#12" or "12" (player number), exact net ID, exact name, or a name fragment only one player has.
	 * Ambiguous or missing: says so in the reply and returns null.
	 */
	APlayerController* FindPlayer(UWorld* World, const FString& Query, FDAAdminReply& Reply)
	{
		if (!World || Query.IsEmpty())
		{
			Reply.Add(TEXT("Name a player."));
			return nullptr;
		}
		const FString Number = Query.StartsWith(TEXT("#")) ? Query.Mid(1) : Query;
		int64 PlayerNumber = 0;
		const bool bIsNumber = FDAAdminCommandLine::ParseInt64(Number, PlayerNumber);

		TArray<APlayerController*> Partial;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* Controller = It->Get();
			const APlayerState* PlayerState = Controller ? Controller->PlayerState.Get() : nullptr;
			if (!PlayerState)
			{
				continue;
			}
			if ((bIsNumber && PlayerState->GetPlayerId() == PlayerNumber) || UDAAdminSubsystem::GetPlayerIdText(PlayerState) == Query
				|| PlayerState->GetPlayerName().Equals(Query, ESearchCase::IgnoreCase))
			{
				return Controller;
			}
			if (PlayerState->GetPlayerName().Contains(Query, ESearchCase::IgnoreCase))
			{
				Partial.Add(Controller);
			}
		}
		if (Partial.Num() == 1)
		{
			return Partial[0];
		}
		if (Partial.Num() > 1)
		{
			TArray<FString> Names;
			for (const APlayerController* Controller : Partial)
			{
				Names.Add(UDAAdminSubsystem::DescribePlayer(Controller));
			}
			Reply.Add(FString::Printf(TEXT("'%s' matches %d players: %s. Use #number."), *Query, Partial.Num(), *FString::Join(Names, TEXT(", "))));
			return nullptr;
		}
		Reply.Add(FString::Printf(TEXT("No player matches '%s'. Try: players"), *Query));
		return nullptr;
	}

	/** Args[Index] as a player when present, otherwise the caller. */
	APlayerController* TargetOrSelf(const FDAAdminInvocation& Invocation, const FArgs& Args, int32 Index, FDAAdminReply& Reply)
	{
		if (Args.IsValidIndex(Index))
		{
			return FindPlayer(Invocation.World, Args[Index], Reply);
		}
		if (!Invocation.Caller)
		{
			Reply.Add(TEXT("No caller."));
		}
		return Invocation.Caller;
	}

	APawn* RequirePawn(APlayerController* Controller, FDAAdminReply& Reply)
	{
		APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Pawn)
		{
			Reply.Add(FString::Printf(TEXT("%s has no body right now (dead or spectating)."), *NameOf(Controller)));
		}
		return Pawn;
	}

	/** Traces from Controller's view on the server (never from a client-sent location). */
	bool TraceView(APlayerController* Controller, float Distance, FHitResult& OutHit, FVector& OutEnd)
	{
		UWorld* World = Controller ? Controller->GetWorld() : nullptr;
		if (!World)
		{
			return false;
		}
		FVector Eye;
		FRotator Aim;
		Controller->GetPlayerViewPoint(Eye, Aim);
		OutEnd = Eye + Aim.Vector() * Distance;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminTrace), /*bTraceComplex*/ false, Controller->GetPawn());
		return World->LineTraceSingleByChannel(OutHit, Eye, OutEnd, ECC_Visibility, Params);
	}

	bool Teleport(APawn* Pawn, const FVector& Destination, FDAAdminReply& Reply)
	{
		// Try the spot, then a little higher in case it is inside the floor.
		const FVector Offsets[] = { FVector::ZeroVector, FVector(0.0, 0.0, 100.0), FVector(0.0, 0.0, 250.0) };
		for (const FVector& Offset : Offsets)
		{
			if (Pawn->TeleportTo(Destination + Offset, Pawn->GetActorRotation()))
			{
				return true;
			}
		}
		Reply.Add(TEXT("No room to stand there."));
		return false;
	}

	FGameplayAttribute FindAttribute(const FString& Name)
	{
		for (TFieldIterator<FProperty> It(UDAAttributeSet::StaticClass()); It; ++It)
		{
			if (FGameplayAttribute::IsGameplayAttributeDataProperty(*It) && It->GetName().Equals(Name, ESearchCase::IgnoreCase))
			{
				return FGameplayAttribute(*It);
			}
		}
		return FGameplayAttribute();
	}

	bool IsDead(const UAbilitySystemComponent* ASC)
	{
		return ASC && ASC->HasMatchingGameplayTag(DAGameplayTags::State_Dead);
	}

	const UDAItemDefinition* FindItem(const UDAItemCatalogSubsystem& Catalog, const FString& Text, FName& OutId)
	{
		OutId = FName(*Text);
		if (const UDAItemDefinition* Exact = Catalog.FindItemDefinition(OutId))
		{
			return Exact;
		}
		// Forgive case: FNames compare without case, but IDs from data files may differ in spelling only by case.
		for (const FName Id : Catalog.GetItemIds())
		{
			if (Id.ToString().Equals(Text, ESearchCase::IgnoreCase))
			{
				OutId = Id;
				return Catalog.FindItemDefinition(Id);
			}
		}
		return nullptr;
	}

	// ---- General ----

	bool Help(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const FDAAdminCommandRegistry& Registry = Admin.GetRegistry();
		if (Args.Num() == 1)
		{
			const FDAAdminCommandSpec* Spec = Registry.Find(Args[0]);
			// A command the caller may not run is answered like an unknown one.
			if (!Spec || !FDAAdminPermissions::HasAtLeast(Invocation.Role, Spec->RequiredRole))
			{
				Reply.Add(FString::Printf(TEXT("No command '%s' for your role."), *Args[0]));
				return false;
			}
			Reply.Add(FString::Printf(TEXT("%s  (%s)"), *Spec->Usage, FDAAdminPermissions::RoleName(Spec->RequiredRole)));
			Reply.Add(Spec->Help);
			return true;
		}
		const TArray<const FDAAdminCommandSpec*> Specs = Registry.ListFor(Invocation.Role);
		Reply.Add(FString::Printf(TEXT("Your role: %s. %d commands. Type DA.Admin <command> or DA.Admin.<Command>."),
			FDAAdminPermissions::RoleName(Invocation.Role), Specs.Num()));
		TArray<FString> Row;
		for (const FDAAdminCommandSpec* Spec : Specs)
		{
			Row.Add(Spec->Name);
			if (Row.Num() == 10)
			{
				Reply.Add(FString::Join(Row, TEXT(", ")));
				Row.Reset();
			}
		}
		if (Row.Num() > 0)
		{
			Reply.Add(FString::Join(Row, TEXT(", ")));
		}
		Reply.Add(TEXT("help <command> explains one."));
		return true;
	}

	bool WhoAmI(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const APlayerState* PlayerState = Invocation.Caller ? Invocation.Caller->PlayerState.Get() : nullptr;
		bool bStable = false;
		const FDAPlayerKey Key = FDAPlayerKey::FromPlayerState(PlayerState, &bStable);
		Reply.Add(FString::Printf(TEXT("%s, player #%d"), *NameOf(Invocation.Caller), PlayerState ? PlayerState->GetPlayerId() : -1));
		Reply.Add(FString::Printf(TEXT("ID: %s%s"), *Key.ToString(), bStable ? TEXT("") : TEXT("  (session only: config grants cannot match it)")));
		Reply.Add(FString::Printf(TEXT("Role: %s"), FDAAdminPermissions::RoleName(Invocation.Role)));
		return true;
	}

	bool Watch(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		if (!Component)
		{
			return false;
		}
		if (Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
		{
			Component->StopWatch();
			Reply.Add(TEXT("Stopped watching."));
			return true;
		}
		const FDAAdminCommandSpec* Spec = Admin.GetRegistry().Find(Args[0]);
		if (!Spec || !Spec->bWatchable || !FDAAdminPermissions::HasAtLeast(Invocation.Role, Spec->RequiredRole))
		{
			Reply.Add(FString::Printf(TEXT("'%s' cannot be watched. Watchable: players, stats, zone, sim, npc, npcs, market, guilds."), *Args[0]));
			return false;
		}
		const FString Line = FString::Join(Args, TEXT(" "));
		Component->StartWatch(Line);
		Reply.Add(FString::Printf(TEXT("Watching '%s' every second. watch off stops it."), *Line));
		return true;
	}

	bool Audit(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		int32 Count = 20;
		if (Args.Num() == 1 && !ParseCount(Args[0], 100, Count, Reply))
		{
			return false;
		}
		const TArray<FString> Entries = Admin.GetAuditLog().GetLatest(Count);
		Reply.Add(FString::Printf(TEXT("Last %d of %d admin actions:"), Entries.Num(), Admin.GetAuditLog().Num()));
		for (const FString& Entry : Entries)
		{
			Reply.Add(Entry);
		}
		return true;
	}

	bool Grant(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APlayerController* Target = FindPlayer(Invocation.World, Args[0], Reply);
		UDAAdminComponent* TargetComponent = UDAAdminComponent::FindFor(Target);
		EDAAdminRole NewRole = EDAAdminRole::None;
		if (!TargetComponent)
		{
			return false;
		}
		if (!FDAAdminPermissions::ParseRole(Args[1], NewRole))
		{
			Reply.Add(FString::Printf(TEXT("'%s' is not a role. Roles: none, observer, moderator, gamemaster, developer."), *Args[1]));
			return false;
		}
		const EDAAdminRole Current = Admin.RefreshRole(*TargetComponent);
		if (!FDAAdminPermissions::CanGrant(Invocation.Role, Current, NewRole, Target == Invocation.Caller))
		{
			Reply.Add(TEXT("You can only set roles for players below you, never above your own, and never your own."));
			return false;
		}
		TargetComponent->SetSessionGrant(NewRole);
		const EDAAdminRole Effective = Admin.RefreshRole(*TargetComponent);
		Reply.Add(FString::Printf(TEXT("%s now has %s for this session%s."), *NameOf(Target), FDAAdminPermissions::RoleName(Effective),
			Effective != NewRole ? TEXT(" (a config grant keeps them higher)") : TEXT("")));
		return true;
	}

	// ---- Movement ----

	bool Tp(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APawn* Pawn = RequirePawn(Invocation.Caller, Reply);
		if (!Pawn)
		{
			return false;
		}
		if (Args.Num() == 3)
		{
			double X = 0.0, Y = 0.0, Z = 0.0;
			constexpr double Limit = 2.0e7; // 200 km
			if (!ParseNumber(Args[0], -Limit, Limit, X, Reply) || !ParseNumber(Args[1], -Limit, Limit, Y, Reply) || !ParseNumber(Args[2], -Limit, Limit, Z, Reply))
			{
				return false;
			}
			if (!Teleport(Pawn, FVector(X, Y, Z), Reply))
			{
				return false;
			}
			Reply.Add(FString::Printf(TEXT("Teleported to %.0f %.0f %.0f."), X, Y, Z));
			return true;
		}
		if (Args.Num() != 1)
		{
			Reply.Add(TEXT("Usage: tp <x> <y> <z> | tp <player>"));
			return false;
		}
		APlayerController* Target = FindPlayer(Invocation.World, Args[0], Reply);
		APawn* TargetPawn = RequirePawn(Target, Reply);
		if (!TargetPawn)
		{
			return false;
		}
		const FVector Destination = TargetPawn->GetActorLocation() - TargetPawn->GetActorForwardVector() * 150.0;
		if (!Teleport(Pawn, Destination, Reply))
		{
			return false;
		}
		Reply.Add(FString::Printf(TEXT("Teleported to %s."), *NameOf(Target)));
		return true;
	}

	bool TpAim(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APawn* Pawn = RequirePawn(Invocation.Caller, Reply);
		FHitResult Hit;
		FVector End;
		if (!Pawn)
		{
			return false;
		}
		if (!TraceView(Invocation.Caller, 50000.f, Hit, End))
		{
			Reply.Add(TEXT("Nothing in view within 500 m."));
			return false;
		}
		const FVector Destination = Hit.ImpactPoint + Hit.ImpactNormal * 60.0 + FVector(0.0, 0.0, 100.0);
		if (!Teleport(Pawn, Destination, Reply))
		{
			return false;
		}
		Reply.Add(FString::Printf(TEXT("Teleported %.0f m."), FVector::Dist(Hit.TraceStart, Hit.ImpactPoint) / 100.0));
		return true;
	}

	bool Bring(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APawn* Pawn = RequirePawn(Invocation.Caller, Reply);
		APlayerController* Target = Pawn ? FindPlayer(Invocation.World, Args[0], Reply) : nullptr;
		APawn* TargetPawn = Target ? RequirePawn(Target, Reply) : nullptr;
		if (!TargetPawn)
		{
			return false;
		}
		if (!Teleport(TargetPawn, Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 150.0, Reply))
		{
			return false;
		}
		Reply.Add(FString::Printf(TEXT("Brought %s to you."), *NameOf(Target)));
		return true;
	}

	bool SetMovement(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply, EDAAdminMovement Mode)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		if (!Component || !RequirePawn(Invocation.Caller, Reply))
		{
			return false;
		}
		bool bOn = false;
		if (!FDAAdminCommandLine::ParseToggle(Args.Num() > 0 ? Args[0] : FString(), Component->GetMovement() == Mode, bOn))
		{
			Reply.Add(TEXT("Use on, off or nothing to toggle."));
			return false;
		}
		Component->ServerApplyMovement(bOn ? Mode : EDAAdminMovement::Normal, Component->GetSpeedScale());
		Reply.Add(FString::Printf(TEXT("%s %s."), Mode == EDAAdminMovement::Fly ? TEXT("Fly") : TEXT("Noclip"), bOn ? TEXT("on") : TEXT("off")));
		return true;
	}

	bool Walk(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		if (!Component || !RequirePawn(Invocation.Caller, Reply))
		{
			return false;
		}
		Component->ServerApplyMovement(EDAAdminMovement::Normal, 1.f);
		Reply.Add(TEXT("Normal movement and speed."));
		return true;
	}

	bool Speed(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		double Scale = 1.0;
		if (!Component || !RequirePawn(Invocation.Caller, Reply) || !ParseNumber(Args[0], 0.1, 10.0, Scale, Reply))
		{
			return false;
		}
		Component->ServerApplyMovement(Component->GetMovement(), static_cast<float>(Scale));
		Reply.Add(FString::Printf(TEXT("Speed x%.2f."), Scale));
		return true;
	}

	// ---- Vitals ----

	bool God(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		// "god", "god on", "god Steve", "god on Steve".
		FString ToggleText;
		int32 PlayerIndex = 0;
		bool bScratch = false;
		if (Args.Num() >= 1 && FDAAdminCommandLine::ParseToggle(Args[0], false, bScratch))
		{
			ToggleText = Args[0];
			PlayerIndex = 1;
		}
		APlayerController* Target = TargetOrSelf(Invocation, Args, PlayerIndex, Reply);
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Target);
		bool bOn = false;
		if (!Component || !FDAAdminCommandLine::ParseToggle(ToggleText, Component->IsGodMode(), bOn))
		{
			return false;
		}
		Component->ServerSetGodMode(bOn);
		if (Component->IsGodMode() != bOn)
		{
			Reply.Add(FString::Printf(TEXT("%s has no ability system yet."), *NameOf(Target)));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("God mode %s for %s."), bOn ? TEXT("on") : TEXT("off"), *NameOf(Target)));
		return true;
	}

	bool Heal(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APlayerController* Target = TargetOrSelf(Invocation, Args, 0, Reply);
		UAbilitySystemComponent* ASC = GetASC(Target);
		const UDAAttributeSet* Set = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
		if (!Set)
		{
			return false;
		}
		if (IsDead(ASC))
		{
			Reply.Add(FString::Printf(TEXT("%s is dead; healing waits for the respawn."), *NameOf(Target)));
			return false;
		}
		ASC->ApplyModToAttribute(UDAAttributeSet::GetHealthAttribute(), EGameplayModOp::Override, Set->GetMaxHealth());
		ASC->ApplyModToAttribute(UDAAttributeSet::GetShieldAttribute(), EGameplayModOp::Override, Set->GetMaxShield());
		ASC->ApplyModToAttribute(UDAAttributeSet::GetStaminaAttribute(), EGameplayModOp::Override, Set->GetMaxStamina());
		ASC->ApplyModToAttribute(UDAAttributeSet::GetManaAttribute(), EGameplayModOp::Override, Set->GetMaxMana());
		Reply.Add(FString::Printf(TEXT("Healed %s."), *NameOf(Target)));
		return true;
	}

	bool Kill(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		APlayerController* Target = TargetOrSelf(Invocation, Args, 0, Reply);
		UAbilitySystemComponent* ASC = GetASC(Target);
		const UDAAttributeSet* Set = ASC ? ASC->GetSet<UDAAttributeSet>() : nullptr;
		if (!Set)
		{
			return false;
		}
		if (IsDead(ASC))
		{
			Reply.Add(FString::Printf(TEXT("%s is already dead."), *NameOf(Target)));
			return false;
		}
		if (UDAAdminComponent* Component = UDAAdminComponent::FindFor(Target))
		{
			Component->ServerSetGodMode(false);
		}
		if (ASC->HasMatchingGameplayTag(DAGameplayTags::State_Invulnerable))
		{
			Reply.Add(FString::Printf(TEXT("%s is invulnerable right now (dodging); try again."), *NameOf(Target)));
			return false;
		}
		// Damage through the attribute set, so death, drops and events run exactly as for any other death.
		ASC->ApplyModToAttribute(UDAAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Override, Set->GetMaxHealth() + Set->GetMaxShield() + 1.f);
		Reply.Add(FString::Printf(TEXT("Killed %s."), *NameOf(Target)));
		return true;
	}

	bool SetAttr(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		const FGameplayAttribute Attribute = FindAttribute(Args[0]);
		if (!Attribute.IsValid() || Attribute == UDAAttributeSet::GetIncomingDamageAttribute())
		{
			Reply.Add(FString::Printf(TEXT("No attribute '%s'. Try: stats"), *Args[0]));
			return false;
		}
		double Value = 0.0;
		if (!ParseNumber(Args[1], -1.0e6, 1.0e6, Value, Reply))
		{
			return false;
		}
		APlayerController* Target = TargetOrSelf(Invocation, Args, 2, Reply);
		UAbilitySystemComponent* ASC = GetASC(Target);
		if (!ASC || !ASC->GetSet<UDAAttributeSet>())
		{
			return false;
		}
		ASC->SetNumericAttributeBase(Attribute, static_cast<float>(Value));
		Reply.Add(FString::Printf(TEXT("%s base %s = %.2f (now %.2f after effects and clamps)."), *NameOf(Target), *Attribute.GetName(), Value,
			ASC->GetNumericAttribute(Attribute)));
		return true;
	}

	// ---- Items and coin ----

	bool GiveOrTake(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply, bool bGive)
	{
		const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(Invocation.World);
		if (!Catalog)
		{
			Reply.Add(TEXT("The item catalog is not loaded."));
			return false;
		}
		FName ItemId;
		const UDAItemDefinition* Definition = FindItem(*Catalog, Args[0], ItemId);
		if (!Definition)
		{
			Reply.Add(FString::Printf(TEXT("No item '%s' in the catalog. Try: items %s"), *Args[0], *Args[0].Left(4)));
			return false;
		}
		int32 Count = 1;
		if (Args.Num() >= 2 && !ParseCount(Args[1], 10000, Count, Reply))
		{
			return false;
		}
		APlayerController* Target = TargetOrSelf(Invocation, Args, 2, Reply);
		ADAPlayerState* PlayerState = GetDAPlayerState(Target);
		UDAInventoryComponent* Inventory = PlayerState ? PlayerState->GetInventoryComponent() : nullptr;
		if (!Inventory)
		{
			return false;
		}
		// The inventory's own server API enforces stack sizes, slots and weight, all or nothing.
		const EDAInventoryResult Result = bGive ? Inventory->AddItem(ItemId, Count) : Inventory->RemoveItem(ItemId, Count);
		if (Result != EDAInventoryResult::Success)
		{
			Reply.Add(FString::Printf(TEXT("Could not %s %d %s: %s."), bGive ? TEXT("give") : TEXT("take"), Count, *ItemId.ToString(),
				*UEnum::GetDisplayValueAsText(Result).ToString()));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("%s %d %s %s %s (now %d)."), bGive ? TEXT("Gave") : TEXT("Took"), Count, *ItemId.ToString(),
			bGive ? TEXT("to") : TEXT("from"), *NameOf(Target), Inventory->CountItem(ItemId)));
		return true;
	}

	bool Coins(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		int64 Amount = 0;
		if (!FDAAdminCommandLine::ParseInt64(Args[0], Amount) || Amount < 0 || Amount > 1000000000000LL)
		{
			Reply.Add(FString::Printf(TEXT("'%s' is not an amount from 0 to 1000000000000."), *Args[0]));
			return false;
		}
		APlayerController* Target = TargetOrSelf(Invocation, Args, 1, Reply);
		ADAPlayerState* PlayerState = GetDAPlayerState(Target);
		UDAWalletComponent* Wallet = PlayerState ? PlayerState->GetWalletComponent() : nullptr;
		if (!Wallet)
		{
			return false;
		}
		const int64 Current = Wallet->GetCoins();
		const bool bOk = Amount >= Current ? Wallet->AddCoins(Amount - Current) : Wallet->RemoveCoins(Current - Amount);
		if (!bOk)
		{
			Reply.Add(TEXT("The wallet refused (over its limit?)."));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("%s has %lld coins (was %lld)."), *NameOf(Target), Wallet->GetCoins(), Current));
		return true;
	}

	// ---- Infamy and zones ----

	bool Infamy(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		double Value = 0.0;
		if (!ParseNumber(Args[0], 0.0, 1000000.0, Value, Reply))
		{
			return false;
		}
		APlayerController* Target = TargetOrSelf(Invocation, Args, 1, Reply);
		UDAInfamySubsystem* InfamySystem = UDAInfamySubsystem::Get(Invocation.World);
		if (!Target || !InfamySystem || !InfamySystem->DevSetInfamy(Target->PlayerState, static_cast<float>(Value)))
		{
			Reply.Add(TEXT("Infamy is not running on this server, or the player has no ID."));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("%s infamy %.1f (%s)."), *NameOf(Target), InfamySystem->GetInfamy(Target->PlayerState),
			*UEnum::GetDisplayValueAsText(InfamySystem->GetInfamyTier(Target->PlayerState)).ToString()));
		return true;
	}

	bool ZoneTier(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(Invocation.World);
		if (!Zones)
		{
			Reply.Add(TEXT("Zone risk is not running."));
			return false;
		}
		const FString Choice = FDAAdminCommandLine::ToLowerAscii(Args[0]);
		if (Choice == TEXT("off"))
		{
			Zones->DevSetTierOverride(false, EDAZoneRiskTier::Safe);
			Reply.Add(TEXT("Zone override off; zones apply again."));
			return true;
		}
		EDAZoneRiskTier Tier = EDAZoneRiskTier::Safe;
		if (Choice == TEXT("safe")) { Tier = EDAZoneRiskTier::Safe; }
		else if (Choice == TEXT("partial")) { Tier = EDAZoneRiskTier::Partial; }
		else if (Choice == TEXT("full")) { Tier = EDAZoneRiskTier::Full; }
		else
		{
			Reply.Add(TEXT("Use safe, partial, full or off."));
			return false;
		}
		Zones->DevSetTierOverride(true, Tier);
		Reply.Add(FString::Printf(TEXT("Every death on this server now uses the %s tier. zonetier off undoes it."), *Choice));
		return true;
	}

	// ---- Guilds ----

	bool GuildCoins(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Invocation.World);
		int64 Coins = 0;
		if (!Guilds || !FDAAdminCommandLine::ParseInt64(Args[1], Coins) || Coins <= 0 || Coins > 1000000000LL)
		{
			Reply.Add(TEXT("Usage: guildcoins <TAG> <coins 1-1000000000>"));
			return false;
		}
		if (!Guilds->DevGrantTreasury(Args[0], Coins))
		{
			Reply.Add(FString::Printf(TEXT("No guild with tag %s."), *Args[0]));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("Added %lld coins to [%s]."), Coins, *Args[0]));
		return true;
	}

	bool Siege(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Invocation.World);
		int64 SiegeId = 0;
		const FString Which = FDAAdminCommandLine::ToLowerAscii(Args[0]);
		const bool bStart = Which == TEXT("start");
		if (!Guilds || (!bStart && Which != TEXT("end")) || !FDAAdminCommandLine::ParseInt64(Args[1], SiegeId))
		{
			Reply.Add(TEXT("Usage: siege <start|end> <SiegeId>  (IDs: guilds)"));
			return false;
		}
		const FDASiege* Found = Guilds->GetTerritoryMap().FindSiege(SiegeId);
		if (!Found || !Found->IsOpen())
		{
			Reply.Add(FString::Printf(TEXT("No open siege %lld. Try: guilds"), SiegeId));
			return false;
		}
		// Moving the guild clock lets the territory rules run the siege exactly as they would at that time.
		const int64 Target = bStart ? Found->StartsAt : Found->EndsAt;
		const int64 Delta = Target - Guilds->GetNow() + 1;
		if (Delta <= 0)
		{
			Reply.Add(TEXT("That moment has already passed; the next guild tick handles it."));
			return true;
		}
		constexpr int64 MaxJump = 30 * 24 * 3600;
		if (Delta > MaxJump)
		{
			Reply.Add(TEXT("That is more than 30 days ahead; use guildclock in steps."));
			return false;
		}
		Guilds->DevAdvanceClock(Delta);
		const FDASiege* After = Guilds->GetTerritoryMap().FindSiege(SiegeId);
		Reply.Add(FString::Printf(TEXT("Guild clock moved %lld s. Siege %lld is now %s."), Delta, SiegeId,
			After ? *UEnum::GetDisplayValueAsText(After->Phase).ToString() : TEXT("gone")));
		return true;
	}

	bool GuildClock(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Invocation.World);
		int64 Seconds = 0;
		if (!Guilds || !FDAAdminCommandLine::ParseInt64(Args[0], Seconds) || Seconds <= 0 || Seconds > 30 * 24 * 3600)
		{
			Reply.Add(TEXT("Usage: guildclock <seconds 1-2592000>"));
			return false;
		}
		Guilds->DevAdvanceClock(Seconds);
		Reply.Add(FString::Printf(TEXT("Guild clock moved %lld s forward."), Seconds));
		return true;
	}

	// ---- Time and simulation ----

	bool Time(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		double Hour = 0.0;
		const UDAWorldEnvironmentSubsystem* EnvSystem = UDAWorldEnvironmentSubsystem::Get(Invocation.World);
		ADAWorldEnvironment* Environment = EnvSystem ? EnvSystem->GetEnvironment() : nullptr;
		if (!ParseNumber(Args[0], 0.0, 24.0, Hour, Reply))
		{
			return false;
		}
		if (!Environment || !Environment->DevSetHour(static_cast<float>(Hour)))
		{
			Reply.Add(TEXT("No world environment in this level."));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("Sky moved to %.1f h."), Hour));
		return true;
	}

	UDANpcSimulationSubsystem* RequireSim(UWorld* World, FDAAdminReply& Reply)
	{
		UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(World);
		if (!Sim || !Sim->IsSimulationRunning())
		{
			Reply.Add(TEXT("The NPC simulation is not running."));
			return nullptr;
		}
		return Sim;
	}

	bool SimPause(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDANpcSimulationSubsystem* Sim = RequireSim(Invocation.World, Reply);
		bool bPause = false;
		if (!Sim || !FDAAdminCommandLine::ParseToggle(Args.Num() > 0 ? Args[0] : FString(), Sim->IsDevPaused(), bPause))
		{
			return false;
		}
		Sim->DevSetPaused(bPause);
		Reply.Add(bPause ? TEXT("NPC simulation paused.") : TEXT("NPC simulation running."));
		return true;
	}

	bool SimRatio(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDANpcSimulationSubsystem* Sim = RequireSim(Invocation.World, Reply);
		double Ratio = 4.0;
		if (!Sim || !ParseNumber(Args[0], 0.0, 1000.0, Ratio, Reply))
		{
			return false;
		}
		Sim->DevSetTimeRatio(static_cast<float>(Ratio));
		Reply.Add(FString::Printf(TEXT("Sim runs %.2f sim seconds per real second."), Ratio));
		return true;
	}

	bool SimStep(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDANpcSimulationSubsystem* Sim = RequireSim(Invocation.World, Reply);
		double Minutes = 0.0;
		if (!Sim || !ParseNumber(Args[0], 1.0, 1440.0, Minutes, Reply))
		{
			return false;
		}
		const int32 Steps = Sim->DevRunSimSeconds(Minutes * 60.0);
		Reply.Add(FString::Printf(TEXT("Ran %d simulation steps; sim time is now %.0f s."), Steps, Sim->GetSimTimeSeconds()));
		return Steps > 0;
	}

	// ---- NPCs ----

	bool NpcAdd(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDANpcSimulationSubsystem* Sim = RequireSim(Invocation.World, Reply);
		int32 Count = 1;
		if (!Sim || (Args.Num() > 1 && !ParseCount(Args[1], 100, Count, Reply)))
		{
			return false;
		}
		const FName ArchetypeId(*Args[0]);
		if (!Sim->FindArchetype(ArchetypeId))
		{
			Reply.Add(FString::Printf(TEXT("No NPC archetype '%s'."), *Args[0]));
			return false;
		}
		const APawn* Pawn = Invocation.Caller ? Invocation.Caller->GetPawn() : nullptr;
		FDANpcSpawnParams Params;
		Params.ArchetypeId = ArchetypeId;
		Params.HomeLocation = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
		TArray<FString> Ids;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FDANpcId Id = Sim->AddNpc(Params);
			if (Id.IsValid())
			{
				Ids.Add(FString::Printf(TEXT("%lld"), Id.Value));
			}
		}
		Reply.Add(FString::Printf(TEXT("Added %d %s: %s"), Ids.Num(), *Args[0], *FString::Join(Ids, TEXT(", "))));
		return Ids.Num() > 0;
	}

	bool NpcKill(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDANpcSimulationSubsystem* Sim = RequireSim(Invocation.World, Reply);
		int64 Id = 0;
		if (!Sim || !FDAAdminCommandLine::ParseInt64(Args[0], Id))
		{
			return false;
		}
		if (!Sim->KillNpc(FDANpcId(Id)))
		{
			Reply.Add(FString::Printf(TEXT("No living NPC %lld."), Id));
			return false;
		}
		Reply.Add(FString::Printf(TEXT("NPC %lld is dead (permanent)."), Id));
		return true;
	}

	// ---- Building ----

	/** Where to build: the surface the caller looks at (50 m), else 5 m ahead; snapped to their grid and yaw step. */
	bool BuildSpot(const FDAAdminInvocation& Invocation, const UDAAdminComponent& Component, FVector& OutOrigin, FRotator& OutRotation, FDAAdminReply& Reply)
	{
		APlayerController* Controller = Invocation.Caller;
		if (!Controller || !RequirePawn(Controller, Reply))
		{
			return false;
		}
		FHitResult Hit;
		FVector End;
		FVector Point;
		if (TraceView(Controller, 5000.f, Hit, End))
		{
			Point = Hit.ImpactPoint;
		}
		else
		{
			FVector Eye;
			FRotator Aim;
			Controller->GetPlayerViewPoint(Eye, Aim);
			Point = Eye + Aim.Vector() * 500.0;
		}
		OutOrigin = FVector(FDAAdminBuildMath::Snap(Point.X, Component.GridSize), FDAAdminBuildMath::Snap(Point.Y, Component.GridSize), Point.Z);
		OutRotation = FRotator(0.0, FDAAdminBuildMath::SnapYaw(Controller->GetControlRotation().Yaw, Component.YawStep), 0.0);
		return true;
	}

	ADAAdminBlock* SpawnBlock(UWorld* World, const FTransform& Transform, uint8 Shape, UStaticMesh* MeshOverride, UMaterialInterface* Material)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADAAdminBlock* Block = World->SpawnActor<ADAAdminBlock>(ADAAdminBlock::StaticClass(), Transform, Params);
		if (Block)
		{
			Block->ServerSetLook(MeshOverride ? MeshOverride : Block->GetShapeMesh(Shape), Material);
		}
		return Block;
	}

	void Remember(UDAAdminSubsystem& Admin, UDAAdminComponent& Component, const TArray<AActor*>& Placed)
	{
		for (AActor* Actor : Placed)
		{
			Admin.RegisterBlock(Actor);
		}
		Component.RememberPlacement(Placed);
	}

	bool Block(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		if (!Component)
		{
			return false;
		}
		int32 Next = 0;
		EDAAdminShape Shape = EDAAdminShape::Cube;
		if (Args.Num() > 0 && DAAdminBuildPresets::ParseShape(Args[0], Shape))
		{
			Next = 1;
		}
		double Scale[3] = { 1.0, 1.0, 1.0 };
		for (int32 Axis = 0; Axis < 3 && Next < Args.Num(); ++Axis, ++Next)
		{
			if (!ParseNumber(Args[Next], 0.1, 50.0, Scale[Axis], Reply))
			{
				return false;
			}
			// One number scales every axis.
			if (Axis == 0 && Next == Args.Num() - 1)
			{
				Scale[1] = Scale[2] = Scale[0];
			}
		}
		if (Next < Args.Num())
		{
			Reply.Add(TEXT("Usage: block [cube|cylinder|sphere|cone|plane] [sx] [sy] [sz]"));
			return false;
		}
		FVector Origin;
		FRotator Rotation;
		if (!BuildSpot(Invocation, *Component, Origin, Rotation, Reply))
		{
			return false;
		}
		const FVector Size(FDAAdminBuildMath::ClampScale(Scale[0]), FDAAdminBuildMath::ClampScale(Scale[1]), FDAAdminBuildMath::ClampScale(Scale[2]));
		// Engine shapes are 1 m across with their pivot at the centre (the plane is flat): lift so it sits on the surface.
		const FVector Location = Origin + FVector(0.0, 0.0, Shape == EDAAdminShape::Plane ? 1.0 : Size.Z * 50.0);
		ADAAdminBlock* Placed = SpawnBlock(Invocation.World, FTransform(Rotation, Location, Size), static_cast<uint8>(Shape), nullptr, nullptr);
		if (!Placed)
		{
			Reply.Add(TEXT("Could not spawn the block."));
			return false;
		}
		Remember(Admin, *Component, { Placed });
		Reply.Add(FString::Printf(TEXT("Placed a %s at %.0f %.0f %.0f (%d admin blocks)."), DAAdminBuildPresets::ShapeName(Shape),
			Location.X, Location.Y, Location.Z, Admin.NumBlocks()));
		return true;
	}

	bool Prefab(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		FVector Origin;
		FRotator Rotation;
		if (!Component || !BuildSpot(Invocation, *Component, Origin, Rotation, Reply))
		{
			return false;
		}
		const FTransform Base(Rotation, Origin);
		TArray<AActor*> Placed;

		const UDAAdminPrefabSet* Set = GetDefault<UDAAdminSettings>()->PrefabSet.LoadSynchronous();
		const FDAAdminPrefab* Custom = Set ? Set->FindPrefab(FName(*Args[0])) : nullptr;
		if (Custom)
		{
			if (UClass* ActorClass = Custom->ActorClass.LoadSynchronous())
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				if (AActor* Actor = Invocation.World->SpawnActor<AActor>(ActorClass, Base, Params))
				{
					Placed.Add(Actor);
				}
			}
			else
			{
				for (const FDAAdminPrefabPart& Part : Custom->Parts)
				{
					UStaticMesh* Mesh = Part.Mesh.LoadSynchronous();
					if (Mesh)
					{
						Placed.Add(SpawnBlock(Invocation.World, Part.RelativeTransform * Base, 0, Mesh, Part.Material.LoadSynchronous()));
					}
				}
			}
		}
		else
		{
			TArray<FDAAdminPresetPart> Parts;
			if (!DAAdminBuildPresets::Build(Args[0], Parts))
			{
				Reply.Add(FString::Printf(TEXT("No prefab '%s'. Built in: %s"), *Args[0], *FString::Join(DAAdminBuildPresets::GetPresetNames(), TEXT(", "))));
				return false;
			}
			for (const FDAAdminPresetPart& Part : Parts)
			{
				const FTransform Local(FRotator(Part.Pitch, Part.Yaw, Part.Roll), FVector(Part.X, Part.Y, Part.Z),
					FVector(Part.SizeX, Part.SizeY, Part.SizeZ) / 100.0);
				Placed.Add(SpawnBlock(Invocation.World, Local * Base, static_cast<uint8>(Part.Shape), nullptr, nullptr));
			}
		}
		Placed.Remove(nullptr);
		if (Placed.Num() == 0)
		{
			Reply.Add(TEXT("The prefab placed nothing (missing meshes or class?)."));
			return false;
		}
		Remember(Admin, *Component, Placed);
		Reply.Add(FString::Printf(TEXT("Placed prefab %s (%d parts) at %.0f %.0f %.0f. blocks undo removes it."), *Args[0], Placed.Num(),
			Origin.X, Origin.Y, Origin.Z));
		return true;
	}

	bool Blocks(UDAAdminSubsystem& Admin, const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		const FString Which = FDAAdminCommandLine::ToLowerAscii(Args[0]);
		if (!Component)
		{
			return false;
		}
		if (Which == TEXT("undo"))
		{
			const int32 Removed = Component->UndoPlacement();
			Reply.Add(Removed > 0 ? FString::Printf(TEXT("Removed your last placement (%d parts)."), Removed) : FString(TEXT("Nothing of yours to undo.")));
			return Removed > 0;
		}
		if (Which == TEXT("clear"))
		{
			Reply.Add(FString::Printf(TEXT("Removed %d admin blocks and prefabs."), Admin.ClearBlocks()));
			return true;
		}
		if (Which == TEXT("count"))
		{
			Reply.Add(FString::Printf(TEXT("%d admin blocks and prefabs (limit %d)."), Admin.NumBlocks(), GetDefault<UDAAdminSettings>()->MaxBlocks));
			return true;
		}
		Reply.Add(TEXT("Usage: blocks <undo|clear|count>"));
		return false;
	}

	bool Grid(const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply)
	{
		UDAAdminComponent* Component = UDAAdminComponent::FindFor(Invocation.Caller);
		double Size = 0.0;
		double Yaw = Component ? Component->YawStep : 15.0;
		if (!Component || !ParseNumber(Args[0], 0.0, 10000.0, Size, Reply) || (Args.Num() > 1 && !ParseNumber(Args[1], 0.0, 180.0, Yaw, Reply)))
		{
			return false;
		}
		Component->GridSize = static_cast<float>(Size);
		Component->YawStep = static_cast<float>(Yaw);
		Reply.Add(FString::Printf(TEXT("Grid %.0f cm, yaw step %.0f degrees%s."), Size, Yaw, Size <= 0.0 ? TEXT(" (snapping off)") : TEXT("")));
		return true;
	}
}

void DAAdminCommands::BindAll(FDAAdminCommandRegistry& Registry, UDAAdminSubsystem& Subsystem)
{
	using namespace DAAdminCommandsPrivate;
	UDAAdminSubsystem* Admin = &Subsystem;
	auto WithAdmin = [Admin](bool (*Fn)(UDAAdminSubsystem&, const FDAAdminInvocation&, const FArgs&, FDAAdminReply&))
	{
		return [Admin, Fn](const FDAAdminInvocation& Invocation, const FArgs& Args, FDAAdminReply& Reply) { return Fn(*Admin, Invocation, Args, Reply); };
	};

	Registry.Bind(TEXT("help"), WithAdmin(&Help));
	Registry.Bind(TEXT("whoami"), &WhoAmI);
	Registry.Bind(TEXT("watch"), WithAdmin(&Watch));
	Registry.Bind(TEXT("audit"), WithAdmin(&Audit));
	Registry.Bind(TEXT("grant"), WithAdmin(&Grant));

	Registry.Bind(TEXT("tp"), &Tp);
	Registry.Bind(TEXT("tpaim"), &TpAim);
	Registry.Bind(TEXT("bring"), &Bring);
	Registry.Bind(TEXT("fly"), [](const FDAAdminInvocation& I, const FArgs& A, FDAAdminReply& R) { return SetMovement(I, A, R, EDAAdminMovement::Fly); });
	Registry.Bind(TEXT("noclip"), [](const FDAAdminInvocation& I, const FArgs& A, FDAAdminReply& R) { return SetMovement(I, A, R, EDAAdminMovement::Noclip); });
	Registry.Bind(TEXT("walk"), &Walk);
	Registry.Bind(TEXT("speed"), &Speed);

	Registry.Bind(TEXT("god"), &God);
	Registry.Bind(TEXT("heal"), &Heal);
	Registry.Bind(TEXT("kill"), &Kill);
	Registry.Bind(TEXT("setattr"), &SetAttr);

	Registry.Bind(TEXT("give"), [](const FDAAdminInvocation& I, const FArgs& A, FDAAdminReply& R) { return GiveOrTake(I, A, R, true); });
	Registry.Bind(TEXT("take"), [](const FDAAdminInvocation& I, const FArgs& A, FDAAdminReply& R) { return GiveOrTake(I, A, R, false); });
	Registry.Bind(TEXT("coins"), &Coins);

	Registry.Bind(TEXT("infamy"), &Infamy);
	Registry.Bind(TEXT("zonetier"), &ZoneTier);

	Registry.Bind(TEXT("guildcoins"), &GuildCoins);
	Registry.Bind(TEXT("siege"), &Siege);
	Registry.Bind(TEXT("guildclock"), &GuildClock);

	Registry.Bind(TEXT("time"), &Time);
	Registry.Bind(TEXT("simpause"), &SimPause);
	Registry.Bind(TEXT("simratio"), &SimRatio);
	Registry.Bind(TEXT("simstep"), &SimStep);

	Registry.Bind(TEXT("npcadd"), &NpcAdd);
	Registry.Bind(TEXT("npckill"), &NpcKill);

	Registry.Bind(TEXT("block"), WithAdmin(&Block));
	Registry.Bind(TEXT("prefab"), WithAdmin(&Prefab));
	Registry.Bind(TEXT("blocks"), WithAdmin(&Blocks));
	Registry.Bind(TEXT("grid"), &Grid);
}

#endif // WITH_DA_ADMIN
