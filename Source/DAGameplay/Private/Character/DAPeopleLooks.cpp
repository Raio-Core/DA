// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Character/DAPeopleLooks.h"
#include "Character/DAPeopleSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"

UDAPeopleSettings::UDAPeopleSettings()
{
	const FString Home = TEXT("/Game/DarkAge/Characters/People/");
	Skin = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Home + TEXT("M_DA_Skin.M_DA_Skin")));
	Eyes = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Home + TEXT("M_DA_Eyes.M_DA_Eyes")));
	Hidden = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Home + TEXT("M_DA_Hidden.M_DA_Hidden")));
	DemoMaterials = { TEXT("M_Character_DEMO") };
	SkinTones = {
		FLinearColor(0.56f, 0.34f, 0.24f), FLinearColor(0.50f, 0.29f, 0.19f), FLinearColor(0.61f, 0.39f, 0.29f),
		FLinearColor(0.42f, 0.23f, 0.14f), FLinearColor(0.31f, 0.16f, 0.09f), FLinearColor(0.15f, 0.07f, 0.04f) };
	HairColours = {
		FLinearColor(0.020f, 0.012f, 0.008f), FLinearColor(0.055f, 0.028f, 0.014f), FLinearColor(0.110f, 0.058f, 0.026f),
		FLinearColor(0.260f, 0.160f, 0.070f), FLinearColor(0.170f, 0.050f, 0.018f), FLinearColor(0.300f, 0.290f, 0.270f) };
	EyeColours = {
		FLinearColor(0.090f, 0.045f, 0.018f), FLinearColor(0.055f, 0.026f, 0.012f), FLinearColor(0.120f, 0.200f, 0.300f),
		FLinearColor(0.110f, 0.160f, 0.070f), FLinearColor(0.170f, 0.190f, 0.200f) };
}

namespace DAPeopleLooksPrivate
{
	FLinearColor Pick(const TArray<FLinearColor>& From, const FRandomStream& Random, const FLinearColor& Fallback)
	{
		return From.IsEmpty() ? Fallback : From[Random.RandHelper(From.Num())];
	}

	bool IsDemo(const UMaterialInterface* Worn, const TArray<FString>& DemoMaterials)
	{
		const UMaterial* Base = Worn ? Worn->GetMaterial() : nullptr;
		return Base && DemoMaterials.Contains(Base->GetName());
	}
}

void FDAPeopleLooks::DressBody(USkeletalMeshComponent& Body, uint32 Seed)
{
	using namespace DAPeopleLooksPrivate;
	const USkeletalMesh* Mesh = Body.GetSkeletalMeshAsset();
	if (!Mesh || Body.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDAPeopleSettings* Settings = GetDefault<UDAPeopleSettings>();
	const TArray<FSkeletalMaterial>& Slots = Mesh->GetMaterials();
	bool bDressed = false;
	bool bHasEyeSlots = false;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		// The mesh's own material decides, so dressing the same body twice does the same thing.
		if (!IsDemo(Slots[Index].MaterialInterface, Settings->DemoMaterials))
		{
			continue;
		}
		const FString Slot = Slots[Index].MaterialSlotName.ToString();
		bHasEyeSlots |= Slot.Contains(TEXT("Eye"));
		const bool bHidden = Slot.Contains(TEXT("Eye_AO")) || Slot.Contains(TEXT("Eyelash")) || Slot.Contains(TEXT("Eyebrow"));
		const TSoftObjectPtr<UMaterialInterface>& Wanted = bHidden ? Settings->Hidden
			: Slot.Contains(TEXT("Eye")) ? Settings->Eyes
			: Settings->Skin;
		if (UMaterialInterface* Material = Wanted.LoadSynchronous())
		{
			Body.SetMaterial(Index, Material);
			bDressed = true;
		}
	}
	if (!bDressed)
	{
		return;
	}
	const FRandomStream Random(static_cast<int32>(HashCombineFast(Seed, 0x5EEDu)));
	const FLinearColor Skin = Pick(Settings->SkinTones, Random, FLinearColor(0.5f, 0.3f, 0.2f));
	const FLinearColor Hair = Pick(Settings->HairColours, Random, FLinearColor(0.05f, 0.03f, 0.015f));
	const FLinearColor Eye = Pick(Settings->EyeColours, Random, FLinearColor(0.09f, 0.045f, 0.02f));
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	Body.SetCustomPrimitiveDataFloat(0, static_cast<float>(Bounds.Origin.Z + Bounds.BoxExtent.Z) - Settings->HeadBelowTop);
	Body.SetCustomPrimitiveDataVector3(1, FVector(Skin.R, Skin.G, Skin.B));
	Body.SetCustomPrimitiveDataVector3(4, FVector(Hair.R, Hair.G, Hair.B));
	Body.SetCustomPrimitiveDataVector3(7, FVector(Eye.R, Eye.G, Eye.B));
	// The women's body keeps its eyes in the head's own slot, so the skin has to paint them.
	Body.SetCustomPrimitiveDataFloat(10, bHasEyeSlots ? 0.f : 1.f);
}
