// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Server side of the debug overlays: every OverlayInterval seconds, each staff member with overlays on gets the
// labels near them (NPC bodies, enemies, players) and HUD lines (simulation, server performance). Also the
// "da overlay" command that switches layers.

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "DAAdminCommands.h"
#include "DAAdminComponent.h"
#include "DAAdminSettings.h"
#include "DAAdminSubsystem.h"
#include "DAAttributeSet.h"
#include "DANpcSimulationSubsystem.h"
#include "DANpcTypes.h"
#include "Enemies/DAEnemyBrain.h"
#include "Enemies/DAEnemyCharacter.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Misc/App.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "World/DAWorldEnvironment.h"

namespace DAAdminOverlays
{
	static const TCHAR* BrainStateName(EDAEnemyBrainState State)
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

	struct FCandidate
	{
		double DistSq;
		FDAAdminOverlayEntry Entry;
	};

	static void Gather(UWorld& World, APlayerController& Viewer, uint8 Flags, TArray<FDAAdminOverlayEntry>& OutEntries, TArray<FString>& OutHud)
	{
		const UDAAdminSettings* Settings = GetDefault<UDAAdminSettings>();
		const APawn* ViewerPawn = Viewer.GetPawn();
		FVector Centre;
		FRotator Unused;
		Viewer.GetPlayerViewPoint(Centre, Unused);
		const double RadiusSq = FMath::Square(static_cast<double>(Settings->OverlayRadius));
		TArray<FCandidate> Candidates;

		const UDANpcSimulationSubsystem* Sim = UDANpcSimulationSubsystem::Get(&World);

		if (Flags & EDAAdminOverlay::Npcs)
		{
			const UEnum* ActionEnum = StaticEnum<EDANpcAction>();
			for (TActorIterator<ADASimulationNpc> It(&World); It; ++It)
			{
				const double DistSq = FVector::DistSquared(It->GetActorLocation(), Centre);
				if (DistSq > RadiusSq)
				{
					continue;
				}
				FDANpcRecord Record;
				FDAAdminOverlayEntry Entry;
				Entry.Location = It->GetActorLocation() + FVector(0.0, 0.0, 110.0);
				if (Sim && Sim->GetNpc(It->GetNpcId(), Record))
				{
					Entry.Text = FString::Printf(TEXT("%s #%lld\n%s  %s\nfood %.0f%%  rest %.0f%%  safe %.0f%%  %lld d"),
						*Record.DisplayName, Record.Id.Value,
						*Record.FactionId.ToString().Replace(TEXT("Faction_"), TEXT("")),
						*ActionEnum->GetNameStringByValue(static_cast<int64>(Record.Action)),
						Record.Needs.Hunger * 100.f, Record.Needs.Rest * 100.f, Record.Needs.Safety * 100.f, Record.Coins);
					Entry.Color = Record.bAlive ? FColor(150, 220, 255) : FColor(140, 140, 140);
				}
				else
				{
					Entry.Text = FString::Printf(TEXT("NPC #%lld (no record)"), It->GetNpcId().Value);
					Entry.Color = FColor(200, 200, 200);
				}
				Candidates.Add({DistSq, MoveTemp(Entry)});
			}
		}

		if (Flags & EDAAdminOverlay::Enemies)
		{
			for (TActorIterator<ADAEnemyCharacter> It(&World); It; ++It)
			{
				const double DistSq = FVector::DistSquared(It->GetActorLocation(), Centre);
				if (DistSq > RadiusSq)
				{
					continue;
				}
				FDAAdminOverlayEntry Entry;
				Entry.Location = It->GetActorLocation() + FVector(0.0, 0.0, 110.0);
				Entry.Text = FString::Printf(TEXT("%s\nhp %.0f%%  %s"), *It->GetDefinitionId().ToString(),
					It->GetHealthFraction() * 100.f, BrainStateName(It->GetBrainState()));
				Entry.Color = It->GetBrainState() == EDAEnemyBrainState::Idle ? FColor(230, 200, 120) : FColor(255, 110, 90);
				Candidates.Add({DistSq, MoveTemp(Entry)});
			}
		}

		if (Flags & EDAAdminOverlay::Players)
		{
			for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
			{
				const APlayerController* Other = It->Get();
				const APawn* Pawn = Other ? Other->GetPawn() : nullptr;
				if (!Pawn || Pawn == ViewerPawn)
				{
					continue;
				}
				const double DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Centre);
				if (DistSq > RadiusSq)
				{
					continue;
				}
				const UDAAdminComponent* OtherAdmin = UDAAdminComponent::FindFor(Other);
				const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
				const float Health = ASC ? ASC->GetNumericAttribute(UDAAttributeSet::GetHealthAttribute()) : 0.f;
				const float MaxHealth = ASC ? ASC->GetNumericAttribute(UDAAttributeSet::GetMaxHealthAttribute()) : 0.f;
				FDAAdminOverlayEntry Entry;
				Entry.Location = Pawn->GetActorLocation() + FVector(0.0, 0.0, 120.0);
				Entry.Text = FString::Printf(TEXT("%s [%s]\nhp %.0f / %.0f"), *UDAAdminSubsystem::GetPlayerName(Other),
					*DAAdmin::RoleName(OtherAdmin ? OtherAdmin->GetRole() : EDAAdminRole::None), Health, MaxHealth);
				Entry.Color = FColor(170, 255, 170);
				Candidates.Add({DistSq, MoveTemp(Entry)});
			}
		}

		Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.DistSq < B.DistSq; });
		const int32 Keep = FMath::Min(Candidates.Num(), Settings->MaxOverlayLabels);
		OutEntries.Reserve(Keep);
		for (int32 i = 0; i < Keep; ++i)
		{
			OutEntries.Add(MoveTemp(Candidates[i].Entry));
		}

		if (Flags & EDAAdminOverlay::Sim)
		{
			if (Sim && Sim->IsSimulationRunning())
			{
				OutHud.Add(FString::Printf(TEXT("Sim: %d alive / %d, %.1f days simulated, x%.1f, step %.0f s"),
					Sim->NumAliveNpcs(), Sim->NumNpcs(), Sim->GetSimTimeSeconds() / 86400.0,
					Sim->GetClock().GetTimeRatio(), Sim->GetClock().GetStepSimSeconds()));
			}
			else
			{
				OutHud.Add(TEXT("Sim: not running"));
			}
			const UDAWorldEnvironmentSubsystem* EnvSub = World.GetSubsystem<UDAWorldEnvironmentSubsystem>();
			if (ADAWorldEnvironment* Env = EnvSub ? EnvSub->GetEnvironment() : nullptr)
			{
				const FDASkyState Sky = Env->GetSkyState();
				OutHud.Add(FString::Printf(TEXT("World: day %d, sky %05.2f h, world %05.2f h, time x%.1f"),
					Sky.DayNumber, Sky.Hour, Sky.WorldHour, Env->GetTimeRatio()));
			}
		}

		if (Flags & EDAAdminOverlay::Perf)
		{
			const UNetDriver* Net = World.GetNetDriver();
			OutHud.Add(FString::Printf(TEXT("Server: %.1f ms frame, %d actors, %d connections"),
				FApp::GetDeltaTime() * 1000.0, World.GetActorCount(), Net ? Net->ClientConnections.Num() : 0));
		}
	}
}

void UDAAdminSubsystem::PushOverlays()
{
	UWorld* World = GetWorld();
	if (!World || !IsServerWorld())
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		UDAAdminComponent* Admin = UDAAdminComponent::FindFor(PC);
		const uint8 Flags = Admin ? Admin->GetOverlayFlags() : 0;
		if (!Admin || (Flags & EDAAdminOverlay::All) == 0 || !Admin->IsStaff())
		{
			continue;
		}
		TArray<FDAAdminOverlayEntry> Entries;
		TArray<FString> Hud;
		DAAdminOverlays::Gather(*World, *PC, Flags, Entries, Hud);
		Admin->ClientOverlayData(Entries, Hud);
	}
}

namespace DAAdminBuiltins
{
	void RegisterOverlays(FDAAdminRegistry& R)
	{
#if DA_WITH_DEV_CHEATS
		R.Register({TEXT("overlay"), {TEXT("debug"), TEXT("ov")}, TEXT("<npcs|enemies|players|sim|perf|nav|all|off> [on|off]"),
			TEXT("Toggles debug overlays: labels over NPCs, enemies and players near you, HUD lines for the simulation and performance, the nav mesh. Developer builds only."),
			FName(TEXT("Debug")), EDAAdminRole::Developer, true,
			[](FDAAdminContext& Ctx)
			{
				struct FLayer { const TCHAR* Name; uint8 Bit; };
				static const FLayer Layers[] = {
					{TEXT("npcs"), EDAAdminOverlay::Npcs}, {TEXT("enemies"), EDAAdminOverlay::Enemies},
					{TEXT("players"), EDAAdminOverlay::Players}, {TEXT("sim"), EDAAdminOverlay::Sim},
					{TEXT("perf"), EDAAdminOverlay::Perf}, {TEXT("nav"), EDAAdminOverlay::Nav},
					{TEXT("all"), EDAAdminOverlay::All}};

				const uint8 Current = Ctx.CallerAdmin->GetOverlayFlags();
				const FString Word = Ctx.Args.Get(0).ToLower();
				uint8 Next = Current;
				if (Word == TEXT("off") || Word == TEXT("none"))
				{
					Next = 0;
				}
				else
				{
					const FLayer* Found = nullptr;
					for (const FLayer& Layer : Layers)
					{
						if (Word == Layer.Name || (Word.Len() >= 3 && FString(Layer.Name).StartsWith(Word)))
						{
							Found = &Layer;
							break;
						}
					}
					if (!Found)
					{
						return FDAAdminResult::Fail(TEXT("Layers: npcs, enemies, players, sim, perf, nav, all, off."));
					}
					bool bOn = (Current & Found->Bit) != Found->Bit;
					Ctx.Args.GetBool(1, bOn);
					Next = static_cast<uint8>(bOn ? (Current | Found->Bit) : (Current & ~Found->Bit));
				}
				Ctx.CallerAdmin->SetOverlayFlags(Next);

				FString On;
				for (const FLayer& Layer : Layers)
				{
					if (Layer.Bit != EDAAdminOverlay::All && (Next & Layer.Bit))
					{
						On += TEXT(" ") + FString(Layer.Name);
					}
				}
				return FDAAdminResult::Ok(On.IsEmpty() ? FString(TEXT("Overlays off.")) : TEXT("Overlays on:") + On);
			}});
#endif
	}
}
