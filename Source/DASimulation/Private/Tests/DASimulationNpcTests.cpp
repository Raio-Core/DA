// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The stand-in NPC actor, end to end: the proxy subsystem spawns it, talking to it is reported, and killing it kills
// the simulated NPC. Runs in a throwaway game world with saving off. Run: Automation RunTests DA.Simulation

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DANpcArchetypePresets.h"
#include "DANpcSimulationSubsystem.h"
#include "DAPlayerState.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/WorldSettings.h"
#include "GameplayEffect.h"
#include "SimulationNpc/DASimulationNpc.h"
#include "SimulationNpc/DASimulationNpcProxySubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASimulationNpcBodyTest, "DA.Simulation.NpcBody.SpawnTalkAndDie",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDASimulationNpcBodyTest::RunTest(const FString& Parameters)
{
	// The settings class is private to DAGameplay, so it is reached by name.
	UClass* SaveSettings = FindObject<UClass>(nullptr, TEXT("/Script/DAGameplay.DAPersistenceSettings"));
	FBoolProperty* SavingOn = SaveSettings ? FindFProperty<FBoolProperty>(SaveSettings, TEXT("bPersistenceEnabled")) : nullptr;
	if (!TestNotNull(TEXT("Saving can be switched off"), SavingOn))
	{
		return false;
	}
	const bool bOldSaving = SavingOn->GetPropertyValue_InContainer(SaveSettings->GetDefaultObject());
	SavingOn->SetPropertyValue_InContainer(SaveSettings->GetDefaultObject(), false);
	UDASimulationNpcProxySubsystem* Defaults = GetMutableDefault<UDASimulationNpcProxySubsystem>();
	const TSoftClassPtr<ADASimulationNpc> OldClass = Defaults->SimulationNpcClass;
	Defaults->SimulationNpcClass = ADASimulationNpc::StaticClass();

	TStrongObjectPtr<UGameInstance> GameInstance(NewObject<UGameInstance>(GEngine));
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay(); // A game mode would do this: without it actors never begin play.
	Defaults->SimulationNpcClass = OldClass;
	SavingOn->SetPropertyValue_InContainer(SaveSettings->GetDefaultObject(), bOldSaving);

	UDANpcSimulationSubsystem* Sim = World->GetSubsystem<UDANpcSimulationSubsystem>();
	UDASimulationNpcProxySubsystem* Bodies = World->GetSubsystem<UDASimulationNpcProxySubsystem>();
	FDANpcSpawnParams Params;
	Params.ArchetypeId = DANpcArchetypePresets::MakeId(TEXT("Faction_EmberCrown"), TEXT("Smith"));
	Params.HomeRegion = TEXT("Vale");
	const FDANpcId Smith = Sim->AddNpc(Params);

	ADASimulationNpc* Body = Bodies->ForceSpawnProxy(Smith);
	if (TestNotNull(TEXT("A body spawned"), Body))
	{
		TestTrue(TEXT("It has begun play"), Body->HasActorBegunPlay());
		TestTrue(TEXT("It is the smith"), Body->GetNpcId() == Smith);
		TestEqual(TEXT("One body per NPC"), Bodies->ForceSpawnProxy(Smith), Body);
		TestFalse(TEXT("It has a prompt with the NPC's name"), Body->GetInteractionPrompt(nullptr).IsEmpty());

		ADAPlayerState* Player = World->SpawnActor<ADAPlayerState>();
		APawn* Pawn = World->SpawnActor<APawn>();
		FDANpcId TalkedTo;
		const FDelegateHandle Handle = ADASimulationNpc::OnTalkNative.AddLambda([&TalkedTo](ADAPlayerState&, FDANpcId Npc) { TalkedTo = Npc; });
		TestEqual(TEXT("Talking works"), Body->ServerInteract(*Player, *Pawn), EDAInteractResult::Ok);
		TestTrue(TEXT("The talk names the smith"), TalkedTo == Smith);

		UGameplayEffect* Blow = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
		Blow->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Blow->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UDAAttributeSet::GetIncomingDamageAttribute();
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(500.f));
		UAbilitySystemComponent* ASC = Body->GetAbilitySystemComponent();
		ASC->ApplyGameplayEffectToSelf(Blow, 1.f, ASC->MakeEffectContext());
		TestFalse(TEXT("Killing the body kills the NPC"), Sim->GetSimulation().FindNpc(Smith)->IsAlive());
		TestEqual(TEXT("The dead do not talk"), Body->ServerInteract(*Player, *Pawn), EDAInteractResult::NotAvailable);
		ADASimulationNpc::OnTalkNative.Remove(Handle);

		Bodies->DespawnProxy(Smith);
		Bodies->DespawnProxy(Smith); // Not there any more: nothing happens.
		TestNull(TEXT("The dead get no new body"), Bodies->ForceSpawnProxy(Smith));
	}

	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
