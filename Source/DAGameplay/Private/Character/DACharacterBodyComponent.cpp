// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Character/DACharacterBodyComponent.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/DASmoothBodies.h"
#include "Animation/Skeleton.h"
#include "Character/DACharacterComponent.h"
#include "Character/DACharacterCreation.h"
#include "Character/DAPeopleLooks.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAGameplay.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"

namespace DACharacterBodyPrivate
{
	/** False for art that isn't installed: purchased packs stay out of the repo, so any of it may be missing. */
	bool IsInstalled(const FSoftObjectPath& Path)
	{
		return Path.IsValid() && FPackageName::DoesPackageExist(Path.GetLongPackageName());
	}
}

UDACharacterBodyComponent::UDACharacterBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDACharacterBodyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelLoads();
	if (UDACharacterComponent* Character = Watched.Get())
	{
		Character->OnCharacterChanged.RemoveDynamic(this, &UDACharacterBodyComponent::HandleCharacterChanged);
	}
	Watched.Reset();
	Super::EndPlay(EndPlayReason);
}

USkeletalMeshComponent* UDACharacterBodyComponent::GetBody() const
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	return OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
}

void UDACharacterBodyComponent::WatchPlayer(const APlayerState* PlayerState)
{
	UDACharacterComponent* Character = PlayerState ? PlayerState->FindComponentByClass<UDACharacterComponent>() : nullptr;
	if (!Character || Character == Watched.Get() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (UDACharacterComponent* Previous = Watched.Get())
	{
		Previous->OnCharacterChanged.RemoveDynamic(this, &UDACharacterBodyComponent::HandleCharacterChanged);
	}
	Watched = Character;
	Character->OnCharacterChanged.AddUniqueDynamic(this, &UDACharacterBodyComponent::HandleCharacterChanged);
	HandleCharacterChanged();
}

void UDACharacterBodyComponent::HandleCharacterChanged()
{
	const UDACharacterComponent* Character = Watched.Get();
	if (Character && Character->HasCharacter())
	{
		ShowLook(Character->GetProfile().Look);
	}
	else if (Character)
	{
		// Nobody walks about as the engine's mannequin: until they make a character they are a stranger in plain clothes.
		const APlayerState* Player = Cast<APlayerState>(Character->GetOwner());
		ShowLook(FDACharacterCreation::MakeStrangerLook(FDACharacterCreation::GetData(), Player ? GetTypeHash(Player->GetPlayerName()) : 0u));
	}
}

void UDACharacterBodyComponent::CancelLoads()
{
	for (TSharedPtr<FStreamableHandle>* Load : { &BodyLoad, &PieceLoad })
	{
		if (Load->IsValid())
		{
			(*Load)->CancelHandle();
			Load->Reset();
		}
	}
}

void UDACharacterBodyComponent::RemovePieces()
{
	for (USkeletalMeshComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Pieces.Reset();
}

void UDACharacterBodyComponent::ShowLook(const FDACharacterLook& Look)
{
	if (!GetBody() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	CancelLoads();
	CurrentLook = Look;

	TArray<FSoftObjectPath> Paths;
	for (const FDACharacterBodyDef* Candidate : FDACharacterCreation::FindBodies(FDACharacterCreation::GetData(), CurrentLook))
	{
		const FSoftObjectPath Path(Candidate->Mesh);
		if (DACharacterBodyPrivate::IsInstalled(Path))
		{
			Paths.Add(Path);
		}
	}
	if (Paths.IsEmpty())
	{
		HandleBodiesLoaded();
		return;
	}
	BodyLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths),
		FStreamableDelegate::CreateUObject(this, &UDACharacterBodyComponent::HandleBodiesLoaded));
}

void UDACharacterBodyComponent::HandleBodiesLoaded()
{
	USkeletalMeshComponent* Body = GetBody();
	if (!Body)
	{
		return;
	}
	const UAnimBlueprintGeneratedClass* AnimClass = Cast<UAnimBlueprintGeneratedClass>(Body->GetAnimClass());
	const USkeleton* AnimSkeleton = AnimClass ? AnimClass->TargetSkeleton.Get() : nullptr;

	const FDACharacterCreationData& Data = FDACharacterCreation::GetData();
	const FDACharacterBodyDef* Chosen = nullptr;
	ChosenBody = nullptr;
	for (const FDACharacterBodyDef* Candidate : FDACharacterCreation::FindBodies(Data, CurrentLook))
	{
		USkeletalMesh* Mesh = Cast<USkeletalMesh>(FSoftObjectPath(Candidate->Mesh).ResolveObject());
		if (!Mesh)
		{
			continue;
		}
		if (AnimSkeleton && !FDASmoothBodies::AreSkeletonsCompatible(AnimSkeleton, Mesh->GetSkeleton()))
		{
			UE_LOG(LogDAGameplay, Log, TEXT("Characters: %s is skipped: add %s to Compatible Skeletons on %s to use it."),
				*Mesh->GetName(), *AnimSkeleton->GetPathName(), *GetPathNameSafe(Mesh->GetSkeleton()));
			continue;
		}
		Chosen = Candidate;
		ChosenBody = Mesh;
		break;
	}

	PiecePaths.Reset();
	if (Chosen)
	{
		for (const FString& Piece : FDACharacterCreation::FindPieces(Data, *Chosen, CurrentLook))
		{
			const FSoftObjectPath Path(Piece);
			if (DACharacterBodyPrivate::IsInstalled(Path))
			{
				PiecePaths.Add(Path);
			}
			else
			{
				UE_LOG(LogDAGameplay, Verbose, TEXT("Characters: %s is not installed."), *Piece);
			}
		}
	}
	if (PiecePaths.IsEmpty())
	{
		HandlePiecesLoaded();
		return;
	}
	PieceLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(PiecePaths,
		FStreamableDelegate::CreateUObject(this, &UDACharacterBodyComponent::HandlePiecesLoaded));
}

void UDACharacterBodyComponent::HandlePiecesLoaded()
{
	// Whatever is worn below is kept loaded by its component; the bodies that were not chosen can go.
	BodyLoad.Reset();
	PieceLoad.Reset();

	USkeletalMeshComponent* Body = GetBody();
	// A ragdoll keeps what it fell in; the respawned pawn gets the look afresh.
	if (!Body || Body->IsSimulatingPhysics())
	{
		return;
	}
	if (!bHasDefaultScale)
	{
		DefaultScale = Body->GetRelativeScale3D();
		bHasDefaultScale = true;
	}

	// Body and clothes change together, so nobody is seen half dressed.
	RemovePieces();
	if (ChosenBody && Body->GetSkeletalMeshAsset() != ChosenBody)
	{
		Body->SetSkeletalMesh(ChosenBody);
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerState* Player = Pawn ? Pawn->GetPlayerState() : nullptr;
	FDAPeopleLooks::DressBody(*Body, Player ? GetTypeHash(Player->GetPlayerName()) : 0u);
	Body->SetRelativeScale3D(DefaultScale * (CurrentLook.HeightPercent / 100.0));

	for (const FSoftObjectPath& Path : PiecePaths)
	{
		USkeletalMesh* Mesh = Cast<USkeletalMesh>(Path.ResolveObject());
		if (!Mesh)
		{
			continue;
		}
		USkeletalMeshComponent* Piece = NewObject<USkeletalMeshComponent>(GetOwner(), NAME_None, RF_Transient);
		Piece->SetupAttachment(Body);
		Piece->SetSkeletalMesh(Mesh);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetLeaderPoseComponent(Body);
		Piece->bUseBoundsFromLeaderPoseComponent = true;
		Piece->SetOwnerNoSee(Body->bOwnerNoSee);
		Piece->RegisterComponent();
		Pieces.Add(Piece);
	}
}

#if !UE_BUILD_SHIPPING

/** Tries looks on your own body without creating or saving anything. */
static FAutoConsoleCommandWithWorldAndArgs CmdDACharacterPreview(
	TEXT("da.Character.Preview"),
	TEXT("da.Character.Preview <Female|Male> [Height=100] [Slot=Option ...]. Changes only your own screen. da.Character.Options lists the choices."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (UDACharacterBodyComponent* Body = Pawn ? Pawn->FindComponentByClass<UDACharacterBodyComponent>() : nullptr)
		{
			const FDACharacterCreationData& Data = FDACharacterCreation::GetData();
			const FDACharacterLook Look = FDACharacterCreation::ParseLookArgs(Args);
			for (const FDAHomelandDef& Homeland : Data.Homelands)
			{
				if (FDACharacterCreation::IsLookAllowed(Data, Homeland.Id, Look))
				{
					Body->ShowLook(FDACharacterCreation::CompleteLook(Data, Homeland.Id, Look));
					return;
				}
			}
			UE_LOG(LogDAGameplay, Warning, TEXT("No homeland offers that look; see da.Character.Options."));
		}
	}));

#endif
