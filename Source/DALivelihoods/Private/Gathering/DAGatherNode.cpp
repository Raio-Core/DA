// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Gathering/DAGatherNode.h"
#include "Components/StaticMeshComponent.h"
#include "Crafting/DAQualityEffects.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "DAPlayerState.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Items/DAEquipmentComponent.h"
#include "Items/DAInventory.h"
#include "Items/DAInventoryComponent.h"
#include "Items/DAItemCatalogSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillCatalogSubsystem.h"
#include "Skills/DASkillComponent.h"
#include "Math/RandomStream.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace DAGatherNodePrivate
{
	/** The skill activity suffix for a node kind ("Gather.<this>"). Spelled out so an enum rename can't rename it. */
	const TCHAR* SkillActivityName(EDAGatherNodeKind Kind)
	{
		switch (Kind)
		{
		case EDAGatherNodeKind::Tree: return TEXT("Tree");
		case EDAGatherNodeKind::Rock: return TEXT("Rock");
		case EDAGatherNodeKind::IronVein: return TEXT("IronVein");
		case EDAGatherNodeKind::HerbPatch: return TEXT("HerbPatch");
		case EDAGatherNodeKind::SaltDeposit: return TEXT("SaltDeposit");
		case EDAGatherNodeKind::Custom: return TEXT("Custom");
		case EDAGatherNodeKind::BlackOak: return TEXT("BlackOak");
		case EDAGatherNodeKind::BarrowYew: return TEXT("BarrowYew");
		case EDAGatherNodeKind::DeepVein: return TEXT("DeepVein");
		case EDAGatherNodeKind::PaleVein: return TEXT("PaleVein");
		case EDAGatherNodeKind::MoonwortPatch: return TEXT("MoonwortPatch");
		case EDAGatherNodeKind::MandrakePatch: return TEXT("MandrakePatch");
		}
		return TEXT("Custom");
	}
}

ADAGatherNode::ADAGatherNode()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// An engine shape until a Blueprint gives it a real mesh: without one, a node made at runtime is invisible and the
	// interaction prompt (a visibility sweep) can never find it.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (PlaceholderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(PlaceholderMesh.Object);
	}
}

void ADAGatherNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAGatherNode, ReplicatedCharges);
	DOREPLIFETIME_CONDITION(ADAGatherNode, Kind, COND_InitialOnly);
}

const FDAGatherNodeRules& ADAGatherNode::GetRules() const
{
	if (bCustomRules)
	{
		return CustomRules;
	}
	if (!CachedRules.IsSet())
	{
		CachedRules = FDAGatherLogic::MakePreset(Kind);
	}
	return CachedRules.GetValue();
}

bool ADAGatherNode::CanBeDowsed() const
{
	return bCanBeDowsed && ReplicatedCharges > 0 && (Kind == EDAGatherNodeKind::IronVein || Kind == EDAGatherNodeKind::SaltDeposit
		|| Kind == EDAGatherNodeKind::DeepVein || Kind == EDAGatherNodeKind::PaleVein);
}

void ADAGatherNode::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		return;
	}
	const FString Problem = GetRules().Validate();
	if (!Problem.IsEmpty())
	{
		UE_LOG(LogDALivelihoods, Warning, TEXT("%s: %s"), *GetName(), *Problem);
	}
	State = FDAGatherLogic::MakeFull(GetRules());
	ReplicatedCharges = State.ChargesLeft;
	// Regrowth is checked slowly; it is measured in world hours.
	GetWorldTimerManager().SetTimer(RegrowTimer, this, &ADAGatherNode::RefreshServerState, 15.f, true, FMath::FRandRange(0.f, 15.f));
}

void ADAGatherNode::RefreshServerState()
{
	FDAGatherLogic::Refresh(State, GetRules(), DALivelihoodTime::GetWorldHours(this));
	if (ReplicatedCharges != State.ChargesLeft)
	{
		ReplicatedCharges = State.ChargesLeft;
		OnRep_Charges();
	}
}

void ADAGatherNode::OnRep_Charges()
{
	OnChargesChanged(ReplicatedCharges);
}

FText ADAGatherNode::GetInteractionPrompt(const APawn* Interactor) const
{
	const FDAGatherNodeRules& Rules = GetRules();
	if (ReplicatedCharges <= 0)
	{
		return FText::Format(NSLOCTEXT("DALivelihoods", "NodeSpent", "{0} (spent)"), Rules.NodeName);
	}
	if (!UDASkillComponent::MeetsRequirement(Interactor, Rules.RequiredSkill, Rules.RequiredSkillLevel))
	{
		return FText::Format(NSLOCTEXT("DALivelihoods", "NodeNeedsSkill", "{0} {1} (needs {2} {3})"), Rules.Verb, Rules.NodeName,
			UDASkillCatalogSubsystem::GetSkillName(this, Rules.RequiredSkill), FText::AsNumber(Rules.RequiredSkillLevel));
	}
	return FText::Format(NSLOCTEXT("DALivelihoods", "NodePrompt", "{0} {1}"), Rules.Verb, Rules.NodeName);
}

void ADAGatherNode::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADAGatherNode::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	const FDAGatherNodeRules& Rules = GetRules();
	const UDAItemCatalogSubsystem* Catalog = UDAItemCatalogSubsystem::Get(this);
	UDAInventoryComponent* Inventory = Player.GetInventoryComponent();
	const UDAEquipmentComponent* Equipment = Player.GetEquipmentComponent();
	if (!HasAuthority() || !Catalog || !Inventory)
	{
		return EDAInteractResult::InvalidTarget;
	}

	const double NowHours = DALivelihoodTime::GetWorldHours(this);
	FDAGatherLogic::Refresh(State, Rules, NowHours);

	const double NowSeconds = GetWorld()->GetTimeSeconds();
	const double* LastUse = LastUseByPlayer.Find(&Player);
	const double SinceLast = LastUse ? NowSeconds - *LastUse : TNumericLimits<double>::Max();
	const int32 ToolSlot = Equipment ? Equipment->GetWieldedWeaponSlot() : INDEX_NONE;
	const FName Wielded = Equipment ? Equipment->GetEquipment().GetItem(ToolSlot) : NAME_None;
	const bool bHasTool = FDAGatherLogic::HasTool(*Catalog, Wielded, Rules.RequiredTool);

	const bool bSkilled = UDASkillComponent::MeetsRequirement(&Player, Rules.RequiredSkill, Rules.RequiredSkillLevel);

	const FDAQualityEffects& Quality = FDAQualityEffects::Get();
	const float ToolSpeed = Equipment ? Quality.Multiplier(Quality.GatherSpeed, Equipment->GetEquipment().GetProvenance(ToolSlot)) : 1.f;

	switch (FDAGatherLogic::Check(State, Rules, bHasTool, SinceLast, bSkilled, ToolSpeed))
	{
	case EDAGatherCheck::Depleted: return EDAInteractResult::NotAvailable;
	case EDAGatherCheck::MissingTool: return EDAInteractResult::MissingRequirement;
	case EDAGatherCheck::NotSkilled: return EDAInteractResult::NotSkilled;
	case EDAGatherCheck::TooSoon: return EDAInteractResult::TooFrequent;
	case EDAGatherCheck::Ok: break;
	}

	const uint64 Seed = (static_cast<uint64>(GetTypeHash(GetFName())) << 32) ^ (State.Uses * 0x9E3779B97F4A7C15ull) ^ static_cast<uint64>(GFrameCounter);
	const FDALootRollResult Roll = FDALootRoll::Roll(Rules.Yield, Seed);

	// Skill in this kind of gathering adds to the yield (never takes away). Seeded from the same roll, so it replays.
	UDASkillComponent* Skills = Player.GetSkillComponent();
	const FName Activity = DASkillActivities::ForGather(DAGatherNodePrivate::SkillActivityName(Kind));
	const float YieldBonus = Skills ? Skills->GetEffect(EDASkillEffect::GatherYield, MakeArrayView(&Activity, 1)) : 0.f;
	FRandomStream BonusRolls(static_cast<int32>(Seed ^ (Seed >> 32)));

	TArray<FDAItemAmount> Yield;
	for (const FDAItemAmount& Item : Roll.Items)
	{
		if (Catalog->FindItemDefinition(Item.GetItemId()))
		{
			FDAItemAmount& Added = Yield.Add_GetRef(Item);
			Added.Count = FDASkillLogic::ScaleYield(Added.Count, YieldBonus, BonusRolls.FRand());
		}
	}

	// All or nothing: the charge is only spent if the yield fits.
	if (!Yield.IsEmpty())
	{
		FDAInventory Updated = Inventory->GetInventory();
		if (Updated.Exchange(*Catalog, TArray<FDAItemAmount>(), Yield) != EDAInventoryResult::Success
			|| Inventory->CommitServerInventory(Updated) != EDAInventoryResult::Success)
		{
			return EDAInteractResult::NoRoom;
		}
	}

	FDAGatherLogic::Consume(State, Rules, NowHours);
	LastUseByPlayer.Add(&Player, NowSeconds);
	if (Skills)
	{
		// The node itself is the source, so camping one rock teaches less than working a hillside.
		Skills->ServerRecordUse(MakeArrayView(&Activity, 1), -1.f, 1.f, GetFName());
	}
	ReplicatedCharges = State.ChargesLeft;
	OnRep_Charges();
	UE_LOG(LogDALivelihoods, Verbose, TEXT("%s worked %s: %d stack(s), %d charge(s) left"), *Player.GetPlayerName(), *GetName(), Yield.Num(), State.ChargesLeft);
	return EDAInteractResult::Ok;
}
