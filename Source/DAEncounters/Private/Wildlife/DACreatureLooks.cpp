// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Wildlife/DACreatureLooks.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/DALocomotionAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "DAEncounters.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "JsonObjectConverter.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

namespace DACreatureLooksPrivate
{
	bool bLoaded = false;
	FDACreatureLookSet Cached;

	uint32 Mix(uint32 X)
	{
		X ^= X >> 16;
		X *= 0x7FEB352Du;
		X ^= X >> 15;
		X *= 0x846CA68Bu;
		X ^= X >> 16;
		return X;
	}

	TSoftObjectPtr<UAnimSequenceBase> Anim(const FString& Path)
	{
		return Path.IsEmpty() ? TSoftObjectPtr<UAnimSequenceBase>() : TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(Path));
	}

	TArray<TSoftObjectPtr<UAnimSequenceBase>> Anims(const TArray<FString>& Paths)
	{
		TArray<TSoftObjectPtr<UAnimSequenceBase>> Out;
		for (const FString& Path : Paths)
		{
			if (!Path.IsEmpty())
			{
				Out.Add(Anim(Path));
			}
		}
		return Out;
	}

	/** [x, y, z], or Default when the list is empty. False when it has any other length. */
	bool ReadTriple(const TArray<float>& Values, const FVector& Default, FVector& Out)
	{
		Out = Values.Num() == 3 ? FVector(Values[0], Values[1], Values[2]) : Default;
		return Values.Num() == 3 || Values.IsEmpty();
	}

	bool ReadProp(const FDACreaturePropJson& In, FDACreatureProp& Out)
	{
		FVector Turn = FVector::ZeroVector;
		const bool bTriples = ReadTriple(In.Grip, FVector(0.5), Out.Grip) && ReadTriple(In.Location, FVector::ZeroVector, Out.Location)
			&& ReadTriple(In.Rotation, FVector::ZeroVector, Turn);
		if (!bTriples || In.Mesh.IsEmpty())
		{
			return false;
		}
		Out.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(In.Mesh));
		Out.Socket = In.Socket.IsEmpty() ? NAME_None : FName(*In.Socket);
		Out.Rotation = FRotator(Turn.X, Turn.Y, Turn.Z);
		Out.Scale = In.Scale > 0.f ? In.Scale : 1.f;
		return true;
	}

	template <typename T>
	const T* PickWeighted(const TArray<T>& Items, uint32 Seed)
	{
		int64 Total = 0;
		for (const T& Item : Items)
		{
			Total += FMath::Max(0, Item.Weight);
		}
		if (Total <= 0)
		{
			return nullptr;
		}
		int64 Left = static_cast<int64>(Mix(Seed) % static_cast<uint32>(Total));
		for (const T& Item : Items)
		{
			Left -= FMath::Max(0, Item.Weight);
			if (Left < 0)
			{
				return &Item;
			}
		}
		return nullptr;
	}
}

FTransform FDACreatureProp::GetRelativeTransform(const FBox& MeshBounds) const
{
	const FVector GripPoint = MeshBounds.IsValid ? MeshBounds.Min + MeshBounds.GetSize() * Grip : FVector::ZeroVector;
	return FTransform(Rotation, Location - Rotation.RotateVector(GripPoint * Scale), FVector(Scale));
}

TSoftObjectPtr<UAnimSequenceBase> FDACreatureLook::FindAttackAnim(FName AttackName) const
{
	if (const TSoftObjectPtr<UAnimSequenceBase>* Found = AttackAnims.Find(AttackName))
	{
		return *Found;
	}
	if (const TSoftObjectPtr<UAnimSequenceBase>* Any = AttackAnims.Find(TEXT("*")))
	{
		return *Any;
	}
	return TSoftObjectPtr<UAnimSequenceBase>();
}

bool FDACreatureLook::Dress(USkeletalMeshComponent& Body) const
{
	// A pack that was never copied in is normal: keep the placeholder without a load warning per animal.
	if (Mesh.IsNull() || !FPackageName::DoesPackageExist(Mesh.GetLongPackageName()))
	{
		return false;
	}
	USkeletalMesh* MeshAsset = Mesh.LoadSynchronous();
	if (!MeshAsset)
	{
		UE_LOG(LogDAEncounters, Warning, TEXT("%s: creature mesh %s did not load (is the pack in Content?)."), *GetNameSafe(Body.GetOwner()), *Mesh.ToString());
		return false;
	}
	TArray<UMaterialInterface*> Loaded;
	for (const TSoftObjectPtr<UMaterialInterface>& Material : Materials)
	{
		UMaterialInterface* Asset = Material.LoadSynchronous();
		if (!Asset && bNeedsMaterials)
		{
			UE_LOG(LogDAEncounters, Warning, TEXT("%s: creature material %s did not load, and %s must not be worn without it."),
				*GetNameSafe(Body.GetOwner()), *Material.ToString(), *Mesh.ToString());
			return false;
		}
		Loaded.Add(Asset);
	}
	Body.SetSkeletalMesh(MeshAsset);
	Body.SetRelativeLocationAndRotation(FVector(0.f, 0.f, MeshHeight), FRotator(0.f, MeshYaw, 0.f));
	Body.SetRelativeScale3D(FVector(Scale));
	for (int32 Slot = 0; Slot < Loaded.Num(); ++Slot)
	{
		if (Loaded[Slot])
		{
			Body.SetMaterial(Slot, Loaded[Slot]);
		}
	}
	return true;
}

FDALocomotionSet FDACreatureLook::LoadLocomotion() const
{
	FDALocomotionSet Set;
	for (const TSoftObjectPtr<UAnimSequenceBase>& Idle : IdleAnims)
	{
		if (UAnimSequenceBase* Clip = Idle.LoadSynchronous())
		{
			Set.Idles.Add(Clip);
		}
	}
	Set.Walk = WalkAnim.LoadSynchronous();
	Set.Run = RunAnim.LoadSynchronous();
	Set.WalkSpeed = WalkAnimSpeed;
	Set.RunSpeed = RunAnimSpeed;
	return Set;
}

bool FDACreatureLooks::ParseJson(const FString& Json, FDACreatureLookSet& Out, FString& OutError)
{
	using namespace DACreatureLooksPrivate;
	Out = FDACreatureLookSet();
	FDACreatureLooksFileJson File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &File, 0, 0))
	{
		OutError = TEXT("Creature looks data is not a JSON object with Creatures and Birds arrays.");
		return false;
	}
	for (const FDACreatureEntryJson& Entry : File.Creatures)
	{
		if (Entry.Id.IsEmpty())
		{
			OutError = TEXT("A creature entry has no Id.");
			return false;
		}
		TArray<FDACreatureLook>& Looks = Out.Creatures.FindOrAdd(FName(*Entry.Id));
		for (const FDACreatureLookJson& In : Entry.Looks)
		{
			if (In.Mesh.IsEmpty() && In.Props.IsEmpty())
			{
				OutError = FString::Printf(TEXT("A look for %s has no Mesh and no Props."), *Entry.Id);
				return false;
			}
			if (In.bNeedsMaterials && In.Materials.IsEmpty())
			{
				OutError = FString::Printf(TEXT("A look for %s needs its materials but lists none."), *Entry.Id);
				return false;
			}
			FDACreatureLook Look;
			Look.Weight = In.Weight;
			if (!In.Mesh.IsEmpty())
			{
				Look.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(In.Mesh));
			}
			for (const FString& Piece : In.Outfit)
			{
				if (!Piece.IsEmpty())
				{
					Look.Outfit.Add(TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Piece)));
				}
			}
			for (const FDACreaturePropJson& PropIn : In.Props)
			{
				FDACreatureProp Prop;
				if (!ReadProp(PropIn, Prop))
				{
					OutError = FString::Printf(TEXT("A prop for %s needs a Mesh, and Grip, Location and Rotation of three numbers each."), *Entry.Id);
					return false;
				}
				Look.Props.Add(MoveTemp(Prop));
			}
			for (const FString& Material : In.Materials)
			{
				Look.Materials.Add(Material.IsEmpty() ? TSoftObjectPtr<UMaterialInterface>() : TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Material)));
			}
			Look.bNeedsMaterials = In.bNeedsMaterials;
			Look.IdleAnims = Anims(In.IdleAnims);
			Look.WalkAnim = Anim(In.WalkAnim);
			Look.RunAnim = Anim(In.RunAnim);
			Look.WalkAnimSpeed = FMath::Max(1.f, In.WalkAnimSpeed);
			Look.RunAnimSpeed = FMath::Max(1.f, In.RunAnimSpeed);
			for (const TPair<FString, FString>& Attack : In.AttackAnims)
			{
				Look.AttackAnims.Add(FName(*Attack.Key), Anim(Attack.Value));
			}
			Look.DeathAnim = Anim(In.DeathAnim);
			Look.MeshHeight = In.MeshHeight;
			Look.MeshYaw = In.MeshYaw;
			Look.Scale = In.Scale > 0.f ? In.Scale : 1.f;
			Look.CapsuleRadius = FMath::Max(0.f, In.CapsuleRadius);
			Look.CapsuleHalfHeight = FMath::Max(0.f, In.CapsuleHalfHeight);
			Look.Acceleration = FMath::Max(10.f, In.Acceleration);
			Look.Braking = FMath::Max(10.f, In.Braking);
			Look.TurnRate = FMath::Max(10.f, In.TurnRate);
			Looks.Add(MoveTemp(Look));
		}
	}
	for (const FDABirdLookJson& In : File.Birds)
	{
		if (In.Mesh.IsEmpty() || In.FlyAnim.IsEmpty())
		{
			OutError = FString::Printf(TEXT("Bird %s needs at least a Mesh and a FlyAnim."), *In.Id);
			return false;
		}
		FDABirdLook Bird;
		Bird.Id = In.Id.IsEmpty() ? NAME_None : FName(*In.Id);
		Bird.Weight = In.Weight;
		Bird.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(In.Mesh));
		Bird.IdleAnims = Anims(In.IdleAnims);
		Bird.WalkAnim = Anim(In.WalkAnim);
		Bird.TakeOffAnim = Anim(In.TakeOffAnim);
		Bird.FlyAnim = Anim(In.FlyAnim);
		Bird.GlideAnim = Anim(In.GlideAnim);
		Bird.LandAnim = Anim(In.LandAnim);
		Bird.MeshYaw = In.MeshYaw;
		Bird.Scale = In.Scale > 0.f ? In.Scale : 1.f;
		Out.Birds.Add(MoveTemp(Bird));
	}
	return true;
}

const FDACreatureLookSet& FDACreatureLooks::Get()
{
	using namespace DACreatureLooksPrivate;
	if (!bLoaded)
	{
		bLoaded = true;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/CreatureLooks.json");
		FString Json;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			UE_LOG(LogDAEncounters, Log, TEXT("Creature looks: %s not found; animals keep their actor's own look."), *Path);
		}
		else
		{
			FString Error;
			if (!ParseJson(Json, Cached, Error))
			{
				UE_LOG(LogDAEncounters, Error, TEXT("Creature looks: %s: %s"), *Path, *Error);
				Cached = FDACreatureLookSet();
			}
		}
	}
	return Cached;
}

void FDACreatureLooks::ResetCache()
{
	DACreatureLooksPrivate::bLoaded = false;
	DACreatureLooksPrivate::Cached = FDACreatureLookSet();
}

const FDACreatureLook* FDACreatureLooks::Pick(const FDACreatureLookSet& Set, FName CreatureId, uint32 Seed)
{
	const TArray<FDACreatureLook>* Looks = Set.Creatures.Find(CreatureId);
	return Looks ? DACreatureLooksPrivate::PickWeighted(*Looks, Seed) : nullptr;
}

const FDABirdLook* FDACreatureLooks::PickBird(const FDACreatureLookSet& Set, uint32 Seed)
{
	return DACreatureLooksPrivate::PickWeighted(Set.Birds, Seed);
}
