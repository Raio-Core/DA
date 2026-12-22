// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// "da inspect": a read-only sheet for whatever you look at (NPC, enemy, player, any actor), and "da npcset" to change
// a living NPC's needs or coin for testing. Server-side; the sheet comes back as a command result.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Battles/DABattleSubsystem.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DANpcTypes.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Enemies/DAEnemyBrain.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "SimulationNpc/DASimulationNpc.h"

namespace DAAdminBuiltins
{
	static const FName CatInspect(TEXT("Inspect"));

	template <typename EnumType>
	static FString EnumText(EnumType Value)
	{
		return StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value));
	}

	static FString Loc(const FVector& V)
	{
		return FString::Printf(TEXT("%.0f %.0f %.0f"), V.X, V.Y, V.Z);
	}

	static FString SlotsText(const TArray<FDAInventorySlot>& Slots, int32 MaxShown = 12)
	{
		FString Out;
		int32 Shown = 0;
		int32 Used = 0;
		for (const FDAInventorySlot& Slot : Slots)
		{
			if (Slot.IsEmpty())
			{
				continue;
			}
			++Used;
			if (Shown < MaxShown)
			{
				Out += FString::Printf(TEXT("%s%s x%d"), Shown == 0 ? TEXT("") : TEXT(", "), *Slot.ItemId.ToString(), Slot.Count);
				++Shown;
			}
		}
		if (Used == 0)
		{
			return TEXT("empty");
		}
		if (Used > Shown)
		{
			Out += FString::Printf(TEXT(" (+%d more)"), Used - Shown);
		}
		return FString::Printf(TEXT("%d/%d slots: %s"), Used, Slots.Num(), *Out);
	}

	/** What the caller looks at, including pawns (the shared trace in the builtins uses Visibility, which can miss bodies). */
	static AActor* LookedAt(const FDAAdminContext& Ctx)
	{
		if (!Ctx.Caller || !Ctx.World)
		{
			return nullptr;
		}
		FVector Start;
		FRotator Rotation;
		Ctx.Caller->GetPlayerViewPoint(Start, Rotation);
		const FVector End = Start + Rotation.Vector() * GetDefault<UDAAdminSettings>()->TargetTraceDistance;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DAAdminInspect), false);
		Params.AddIgnoredActor(Ctx.Caller->GetPawn());
		FHitResult Hit;
		if (Ctx.World->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params) && Hit.GetActor())
		{
			return Hit.GetActor();
		}
		return Ctx.World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.GetActor() : nullptr;
	}

	static FString InspectNpc(const UDANpcSimulationSubsystem& Sim, FDANpcId Id)
	{
		FDANpcRecord R;
		if (!Sim.GetNpc(Id, R))
		{
			return FString::Printf(TEXT("No NPC #%lld."), Id.Value);
		}
		// The title already starts with the name ("Edda Wainwright, Barrow tanner"), so print it once.
		const FString Title = Sim.GetNpcTitle(Id).ToString();
		FString Out = FString::Printf(TEXT("NPC #%lld %s%s"), Id.Value, Title.IsEmpty() ? *R.DisplayName : *Title,
			R.bAlive ? TEXT("") : TEXT(" (DEAD)"));
		Out += FString::Printf(TEXT("\n  %s, %s, %s; archetype %s (%s)"), *EnumText(R.Sex), *EnumText(R.Standing),
			*R.FactionId.ToString(), *R.ArchetypeId.ToString(), *DANpcArchetypePresets::GetRole(R.ArchetypeId).ToString());
		Out += FString::Printf(TEXT("\n  Home %s at %s"), *R.HomeRegion.ToString(), *Loc(R.HomeLocation));
		Out += FString::Printf(TEXT("\n  Doing %s%s, %.0f s left"), *EnumText(R.Action),
			R.CurrentRecipeId.IsNone() ? TEXT("") : *(TEXT(" (") + R.CurrentRecipeId.ToString() + TEXT(")")), R.ActionRemainingSeconds);
		Out += FString::Printf(TEXT("\n  Food %.0f%%, rest %.0f%%, safety %.0f%%%s"), R.Needs.Hunger * 100.f, R.Needs.Rest * 100.f,
			R.Needs.Safety * 100.f, R.StarvingSeconds > 0.0 ? *FString::Printf(TEXT(", starving %.0f s"), R.StarvingSeconds) : TEXT(""));
		Out += FString::Printf(TEXT("\n  Coin %lld d; bag %s"), R.Coins, *SlotsText(R.Inventory.Slots));

		const TArray<FDANpcId> Relatives = Sim.GetRelatives(Id);
		if (Relatives.Num() > 0)
		{
			FString Family;
			for (const FDANpcId Other : Relatives)
			{
				FDANpcRecord O;
				if (Sim.GetNpc(Other, O))
				{
					Family += FString::Printf(TEXT("%s%s (%s%s)"), Family.IsEmpty() ? TEXT("") : TEXT(", "), *O.DisplayName,
						*EnumText(Sim.GetKinship(Id, Other)), O.bAlive ? TEXT("") : TEXT(", dead"));
				}
			}
			Out += TEXT("\n  Family: ") + Family;
		}
		return Out;
	}

	static FString InspectPlayer(const FDAAdminContext& Ctx, APlayerController* PC)
	{
		APlayerState* PS = PC ? PC->PlayerState.Get() : nullptr;
		if (!PS)
		{
			return TEXT("No player state.");
		}
		const UDAAdminComponent* Admin = UDAAdminComponent::FindFor(PC);
		FString Out = FString::Printf(TEXT("Player %s [%s], ID %s"), *PS->GetPlayerName(),
			*DAAdmin::RoleName(Admin ? Admin->GetRole() : EDAAdminRole::None), *UDAAdminSubsystem::GetPlayerId(PC));
		if (const APawn* Pawn = PC->GetPawn())
		{
			const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
			if (ASC)
			{
				Out += FString::Printf(TEXT("\n  Health %.0f/%.0f, shield %.0f, stamina %.0f/%.0f, mana %.0f/%.0f"),
					ASC->GetNumericAttribute(UDAAttributeSet::GetHealthAttribute()), ASC->GetNumericAttribute(UDAAttributeSet::GetMaxHealthAttribute()),
					ASC->GetNumericAttribute(UDAAttributeSet::GetShieldAttribute()),
					ASC->GetNumericAttribute(UDAAttributeSet::GetStaminaAttribute()), ASC->GetNumericAttribute(UDAAttributeSet::GetMaxStaminaAttribute()),
					ASC->GetNumericAttribute(UDAAttributeSet::GetManaAttribute()), ASC->GetNumericAttribute(UDAAttributeSet::GetMaxManaAttribute()));
			}
			Out += FString::Printf(TEXT("\n  At %s"), *Loc(Pawn->GetActorLocation()));
		}
		if (Admin)
		{
			Out += FString::Printf(TEXT("\n  God %s, move %s, speed x%.1f"), Admin->IsGodMode() ? TEXT("on") : TEXT("off"),
				*EnumText(Admin->GetMoveMode()), Admin->GetSpeedMultiplier());
		}
		if (const ADAPlayerState* DAPS = Cast<ADAPlayerState>(PS))
		{
			if (const UDAWalletComponent* Wallet = DAPS->GetWalletComponent())
			{
				Out += FString::Printf(TEXT("\n  Coin %lld d"), Wallet->GetCoins());
			}
			if (const UDAInventoryComponent* Bag = DAPS->GetInventoryComponent())
			{
				Out += TEXT("\n  Bag ") + SlotsText(Bag->GetSlots());
			}
		}
		if (const UDABattleSubsystem* Battles = UDABattleSubsystem::Get(Ctx.World))
		{
			FString Standing;
			for (const FName Faction : DANpcArchetypePresets::GetFactions())
			{
				const float Value = Battles->GetStanding(PS, Faction);
				if (Value != 0.f)
				{
					Standing += FString::Printf(TEXT(" %s %+.0f"), *Faction.ToString().Replace(TEXT("Faction_"), TEXT("")), Value);
				}
			}
			if (!Standing.IsEmpty())
			{
				Out += TEXT("\n  Standing:") + Standing;
			}
		}
		return Out;
	}

	static const TCHAR* BrainText(EDAEnemyBrainState State)
	{
		switch (State)
		{
		case EDAEnemyBrainState::Idle:      return TEXT("idle");
		case EDAEnemyBrainState::Chasing:   return TEXT("chasing");
		case EDAEnemyBrainState::Attacking: return TEXT("attacking");
		case EDAEnemyBrainState::Returning: return TEXT("returning");
		case EDAEnemyBrainState::Dead:      return TEXT("dead");
		}
		return TEXT("?");
	}

	static FString InspectEnemy(const ADAEnemyCharacter& Enemy)
	{
		return FString::Printf(TEXT("%s (%s)\n  Health %.0f%%, %s\n  At %s"), *Enemy.GetDefinitionId().ToString(), *Enemy.GetClass()->GetName(),
			Enemy.GetHealthFraction() * 100.f, BrainText(Enemy.GetBrainState()),
			*Loc(Enemy.GetActorLocation()));
	}

	static bool ResolveNpcId(const FDAAdminContext& Ctx, const FString& Word, FDANpcId& OutId, FString& OutError)
	{
		int64 Number = 0;
		if (!Word.IsEmpty() && !Word.Equals(TEXT("target"), ESearchCase::IgnoreCase))
		{
			const FString Digits = Word.StartsWith(TEXT("#")) ? Word.Mid(1) : Word;
			const FDAAdminArgs One = FDAAdminArgs::Parse(Digits);
			if (One.GetInt(0, Number) && Number > 0)
			{
				OutId = FDANpcId(Number);
				return true;
			}
			OutError = TEXT("NPC ID must be a number (shown by \"da overlay npcs\" or \"da inspect\").");
			return false;
		}
		if (const ADASimulationNpc* Body = Cast<ADASimulationNpc>(LookedAt(Ctx)))
		{
			OutId = Body->GetNpcId();
			return true;
		}
		OutError = TEXT("Look at an NPC or give its ID.");
		return false;
	}

	// ---- Commands ----

	void RegisterInspect(FDAAdminRegistry& R)
	{
		R.Register({TEXT("inspect"), {TEXT("info"), TEXT("look")}, TEXT("[target | me | <player> | npc <id>]"),
			TEXT("Read-only sheet: NPC record (needs, action, coin, bag, family), enemy state, or player stats, bag, coin and standing."),
			CatInspect, EDAAdminRole::GameMaster, false,
			[](FDAAdminContext& Ctx)
			{
				const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(Ctx.World);
				const FString Word = Ctx.Args.Get(0);

				if (Word.Equals(TEXT("npc"), ESearchCase::IgnoreCase))
				{
					FDANpcId Id;
					FString Error;
					if (!Sim || !ResolveNpcId(Ctx, Ctx.Args.Get(1), Id, Error))
					{
						return FDAAdminResult::Fail(Sim ? Error : FString(TEXT("No NPC simulation.")));
					}
					return FDAAdminResult::Ok(InspectNpc(*Sim, Id));
				}

				if (Word.Equals(TEXT("me"), ESearchCase::IgnoreCase) || (!Word.IsEmpty() && !Word.Equals(TEXT("target"), ESearchCase::IgnoreCase)))
				{
					APlayerController* PC = Ctx.Caller;
					if (!Word.Equals(TEXT("me"), ESearchCase::IgnoreCase))
					{
						PC = nullptr;
						for (FConstPlayerControllerIterator It = Ctx.World->GetPlayerControllerIterator(); It; ++It)
						{
							if (It->Get() && UDAAdminSubsystem::GetPlayerName(It->Get()).Contains(Word, ESearchCase::IgnoreCase))
							{
								PC = It->Get();
								break;
							}
						}
					}
					return PC ? FDAAdminResult::Ok(InspectPlayer(Ctx, PC)) : FDAAdminResult::Fail(FString::Printf(TEXT("No player \"%s\"."), *Word));
				}

				AActor* Actor = LookedAt(Ctx);
				if (!Actor)
				{
					return FDAAdminResult::Fail(TEXT("You are not looking at anything."));
				}
				if (const ADASimulationNpc* Body = Cast<ADASimulationNpc>(Actor))
				{
					return Sim ? FDAAdminResult::Ok(InspectNpc(*Sim, Body->GetNpcId())) : FDAAdminResult::Fail(TEXT("No NPC simulation."));
				}
				if (const ADAEnemyCharacter* Enemy = Cast<ADAEnemyCharacter>(Actor))
				{
					return FDAAdminResult::Ok(InspectEnemy(*Enemy));
				}
				if (const APawn* Pawn = Cast<APawn>(Actor); Pawn && Cast<APlayerController>(Pawn->GetController()))
				{
					return FDAAdminResult::Ok(InspectPlayer(Ctx, Cast<APlayerController>(Pawn->GetController())));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s (%s)\n  At %s%s"), *Actor->GetName(), *Actor->GetClass()->GetName(),
					*Loc(Actor->GetActorLocation()), Actor->GetOwner() ? *(TEXT(", owner ") + Actor->GetOwner()->GetName()) : TEXT("")));
			}});

		R.Register({TEXT("npcset"), {TEXT("setnpc")}, TEXT("<target | id> <food | rest | safety | coin> <value>"),
			TEXT("Changes a living NPC's need (0-1) or coin, to test how it reacts."), CatInspect, EDAAdminRole::Developer, false,
			[](FDAAdminContext& Ctx)
			{
				UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(Ctx.World);
				FDANpcId Id;
				FString Error;
				if (!Sim || !ResolveNpcId(Ctx, Ctx.Args.Get(0), Id, Error))
				{
					return FDAAdminResult::Fail(Sim ? Error : FString(TEXT("No NPC simulation.")));
				}
				FDANpcRecord* Npc = Sim->GetMutableLivingNpc(Id);
				if (!Npc)
				{
					return FDAAdminResult::Fail(FString::Printf(TEXT("NPC #%lld is not alive."), Id.Value));
				}
				const FString Field = Ctx.Args.Get(1).ToLower();
				double Value = 0.0;
				if (!Ctx.Args.GetFloat(2, Value))
				{
					return FDAAdminResult::Fail(TEXT("Usage: da npcset <target | id> <food | rest | safety | coin> <value>"));
				}
				if (Field == TEXT("food") || Field == TEXT("hunger"))
				{
					Npc->Needs.Set(EDANeed::Hunger, static_cast<float>(Value));
				}
				else if (Field == TEXT("rest"))
				{
					Npc->Needs.Set(EDANeed::Rest, static_cast<float>(Value));
				}
				else if (Field == TEXT("safety"))
				{
					Npc->Needs.Set(EDANeed::Safety, static_cast<float>(Value));
				}
				else if (Field == TEXT("coin") || Field == TEXT("coins"))
				{
					Npc->Coins = FMath::Clamp<int64>(static_cast<int64>(Value), 0, 1000000000000LL);
				}
				else
				{
					return FDAAdminResult::Fail(TEXT("Field must be food, rest, safety or coin."));
				}
				return FDAAdminResult::Ok(FString::Printf(TEXT("%s #%lld: food %.0f%%, rest %.0f%%, safety %.0f%%, coin %lld d."),
					*Npc->DisplayName, Id.Value, Npc->Needs.Hunger * 100.f, Npc->Needs.Rest * 100.f, Npc->Needs.Safety * 100.f, Npc->Coins));
			}});
	}
}
