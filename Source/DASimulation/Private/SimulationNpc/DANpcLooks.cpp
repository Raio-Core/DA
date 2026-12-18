// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "SimulationNpc/DANpcLooks.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "DASimulation.h"
#include "Engine/SkeletalMesh.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DANpcLooksPrivate
{
	bool bLoaded = false;
	TArray<FDANpcLookRule> FileRules;
	TArray<FDANpcLookRule> AllRules;

	uint64 Mix(uint64 Z)
	{
		Z += 0x9E3779B97F4A7C15ull;
		Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
		Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
		return Z ^ (Z >> 31);
	}

	EDANpcLookSex ToLookSex(EDANpcSex Sex)
	{
		return Sex == EDANpcSex::Male ? EDANpcLookSex::Male : EDANpcLookSex::Female;
	}

	bool ParseSex(const FString& Text, EDANpcLookSex& Out)
	{
		if (Text.IsEmpty() || Text.Equals(TEXT("Any"), ESearchCase::IgnoreCase)) { Out = EDANpcLookSex::Any; return true; }
		if (Text.Equals(TEXT("Female"), ESearchCase::IgnoreCase)) { Out = EDANpcLookSex::Female; return true; }
		if (Text.Equals(TEXT("Male"), ESearchCase::IgnoreCase)) { Out = EDANpcLookSex::Male; return true; }
		return false;
	}

	/** A look with no Mesh of its own takes the file's Body: mesh, animation and placement. */
	FDANpcLookJson WithBody(const FDANpcLookJson& In, const FDANpcLookBodyJson& Body)
	{
		if (!In.Mesh.IsEmpty() || Body.Mesh.IsEmpty())
		{
			return In;
		}
		FDANpcLookJson Out = In;
		static_cast<FDANpcLookBodyJson&>(Out) = Body;
		return Out;
	}

	FDANpcBodyLook ToLook(const FDANpcLookJson& In, EDANpcLookSex Sex, const FString& BodyToken)
	{
		auto Fill = [&BodyToken](const FString& Path) { return BodyToken.IsEmpty() ? Path : Path.Replace(TEXT("{Body}"), *BodyToken); };
		auto Anim = [&Fill](const FString& Path)
		{
			return Path.IsEmpty() ? TSoftObjectPtr<UAnimSequenceBase>() : TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(Fill(Path)));
		};
		FDANpcBodyLook Look;
		Look.Sex = Sex;
		Look.Weight = In.Weight;
		if (!In.Mesh.IsEmpty())
		{
			Look.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Fill(In.Mesh)));
		}
		if (!In.AnimClass.IsEmpty())
		{
			Look.AnimClass = TSoftClassPtr<UAnimInstance>(FSoftObjectPath(Fill(In.AnimClass)));
		}
		Look.IdleAnim = Anim(In.IdleAnim);
		Look.WalkAnim = Anim(In.WalkAnim);
		Look.RunAnim = Anim(In.RunAnim);
		Look.WalkAnimSpeed = FMath::Max(1.f, In.WalkAnimSpeed);
		Look.RunAnimSpeed = FMath::Max(1.f, In.RunAnimSpeed);
		Look.bSetMeshPlacement = In.SetMeshPlacement;
		Look.MeshHeight = In.MeshHeight;
		Look.MeshYaw = In.MeshYaw;
		for (const FString& Piece : In.Outfit)
		{
			if (!Piece.IsEmpty())
			{
				Look.Outfit.Add(TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Fill(Piece))));
			}
		}
		return Look;
	}

	bool UsesBodyToken(const FDANpcLookJson& In)
	{
		for (const FString* Path : { &In.Mesh, &In.AnimClass, &In.IdleAnim, &In.WalkAnim, &In.RunAnim })
		{
			if (Path->Contains(TEXT("{Body}")))
			{
				return true;
			}
		}
		return In.Outfit.ContainsByPredicate([](const FString& Piece) { return Piece.Contains(TEXT("{Body}")); });
	}

	/** 3 = faction and trade, 2 = trade, 1 = faction, 0 = catch-all, -1 = does not match. */
	int32 Specificity(const FDANpcLookRule& Rule, FName Faction, FName Role)
	{
		const FName RuleFaction = FDANpcLooks::NormalizeFaction(Rule.Faction);
		if (!RuleFaction.IsNone() && RuleFaction != Faction)
		{
			return -1;
		}
		if (!Rule.Role.IsNone() && Rule.Role != Role)
		{
			return -1;
		}
		return (Rule.Role.IsNone() ? 0 : 2) + (RuleFaction.IsNone() ? 0 : 1);
	}

	/** Weighted pick among Looks that fit Sex (or among all, if none fit). Null if every weight is 0. */
	const FDANpcBodyLook* Pick(const TArray<FDANpcBodyLook>& Looks, EDANpcLookSex Sex, uint64 Roll)
	{
		auto Fits = [Sex](const FDANpcBodyLook& Look) { return Look.Weight > 0 && (Look.Sex == EDANpcLookSex::Any || Look.Sex == Sex); };
		const bool bAnyFits = Looks.ContainsByPredicate(Fits);
		int64 Total = 0;
		for (const FDANpcBodyLook& Look : Looks)
		{
			if (Look.Weight > 0 && (!bAnyFits || Fits(Look)))
			{
				Total += Look.Weight;
			}
		}
		if (Total <= 0)
		{
			return nullptr;
		}
		int64 Left = static_cast<int64>(Roll % static_cast<uint64>(Total));
		for (const FDANpcBodyLook& Look : Looks)
		{
			if (Look.Weight > 0 && (!bAnyFits || Fits(Look)))
			{
				Left -= Look.Weight;
				if (Left < 0)
				{
					return &Look;
				}
			}
		}
		return nullptr;
	}
}

FName FDANpcLooks::NormalizeFaction(FName Faction)
{
	if (Faction.IsNone())
	{
		return NAME_None;
	}
	FString Text = Faction.ToString();
	Text.RemoveFromStart(TEXT("Faction_"));
	return FName(*Text);
}

bool FDANpcLooks::ParseJson(const FString& Json, TArray<FDANpcLookRule>& OutRules, FString& OutError)
{
	using namespace DANpcLooksPrivate;
	OutRules.Reset();
	FDANpcLookFileJson File;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &File, 0, 0))
	{
		OutError = TEXT("NPC looks data is not a JSON object with a Rules array.");
		return false;
	}
	for (const FDANpcLookRuleJson& InRule : File.Rules)
	{
		FDANpcLookRule Rule;
		Rule.Faction = InRule.Faction.IsEmpty() ? NAME_None : FName(*InRule.Faction);
		Rule.Role = InRule.Role.IsEmpty() ? NAME_None : FName(*InRule.Role);
		for (const FDANpcLookJson& RawLook : InRule.Looks)
		{
			const FDANpcLookJson InLook = WithBody(RawLook, File.Body);
			EDANpcLookSex Sex;
			if (!ParseSex(InLook.Sex, Sex))
			{
				OutError = FString::Printf(TEXT("Look in rule %s/%s has Sex \"%s\"; use Any, Female or Male."), *InRule.Faction, *InRule.Role, *InLook.Sex);
				return false;
			}
			if (Sex == EDANpcLookSex::Any && UsesBodyToken(InLook))
			{
				Rule.Looks.Add(ToLook(InLook, EDANpcLookSex::Female, File.FemaleBody));
				Rule.Looks.Add(ToLook(InLook, EDANpcLookSex::Male, File.MaleBody));
			}
			else
			{
				Rule.Looks.Add(ToLook(InLook, Sex, Sex == EDANpcLookSex::Male ? File.MaleBody : File.FemaleBody));
			}
		}
		if (Rule.Looks.Num() > 0)
		{
			OutRules.Add(MoveTemp(Rule));
		}
	}
	return true;
}

void FDANpcLooks::ResetCache()
{
	DANpcLooksPrivate::bLoaded = false;
	DANpcLooksPrivate::FileRules.Reset();
	DANpcLooksPrivate::AllRules.Reset();
}

const TArray<FDANpcLookRule>& FDANpcLooks::GetRules()
{
	using namespace DANpcLooksPrivate;
	if (!bLoaded)
	{
		bLoaded = true;
		const FString Path = FPaths::ProjectContentDir() / TEXT("DarkAge/Data/NpcLooks.json");
		FString Json;
		if (FFileHelper::LoadFileToString(Json, *Path))
		{
			FString Error;
			if (!ParseJson(Json, FileRules, Error))
			{
				UE_LOG(LogDASimulation, Error, TEXT("NPC looks: %s: %s NPCs use the default bodies."), *Path, *Error);
			}
		}
		else
		{
			UE_LOG(LogDASimulation, Log, TEXT("NPC looks: %s not found; NPCs use the default bodies."), *Path);
		}
		// Settings first: at equal specificity the first matching rule wins.
		AllRules = GetDefault<UDASimulationSettings>()->LookRules;
		AllRules.Append(FileRules);
	}
	return AllRules;
}

FDANpcResolvedLook FDANpcLooks::Resolve(const TArray<FDANpcLookRule>& Rules, const TArray<FDANpcBodyLook>& DefaultBodies,
	int64 NpcId, FName Faction, FName Role, EDANpcSex Sex)
{
	using namespace DANpcLooksPrivate;
	const FName NormalFaction = NormalizeFaction(Faction);
	const EDANpcLookSex LookSex = ToLookSex(Sex);

	const FDANpcLookRule* Best = nullptr;
	int32 BestScore = -1;
	for (const FDANpcLookRule& Rule : Rules)
	{
		const int32 Score = Specificity(Rule, NormalFaction, Role);
		if (Score > BestScore)
		{
			Best = &Rule;
			BestScore = Score;
		}
	}

	const uint64 Seed = Mix(static_cast<uint64>(NpcId));
	const FDANpcBodyLook* Look = Best ? Pick(Best->Looks, LookSex, Seed) : nullptr;
	if (!Look || Look->Mesh.IsNull())
	{
		// Clothes (if any) over the default body for this sex.
		FDANpcResolvedLook Result = DefaultBody(DefaultBodies, NpcId, Sex);
		if (Look)
		{
			Result.Outfit = Look->Outfit;
			if (!Look->AnimClass.IsNull())
			{
				Result.AnimClass = Look->AnimClass;
			}
		}
		return Result;
	}
	FDANpcResolvedLook Result;
	Result.TakeBody(*Look);
	Result.Outfit = Look->Outfit;
	return Result;
}

FDANpcResolvedLook FDANpcLooks::DefaultBody(const TArray<FDANpcBodyLook>& DefaultBodies, int64 NpcId, EDANpcSex Sex)
{
	using namespace DANpcLooksPrivate;
	// A second roll from the ID, so body and outfit don't vary together.
	FDANpcResolvedLook Result;
	if (const FDANpcBodyLook* Body = Pick(DefaultBodies, ToLookSex(Sex), Mix(Mix(static_cast<uint64>(NpcId)))))
	{
		Result.TakeBody(*Body);
	}
	return Result;
}

void FDANpcResolvedLook::TakeBody(const FDANpcBodyLook& Look)
{
	Mesh = Look.Mesh;
	AnimClass = Look.AnimClass;
	IdleAnim = Look.IdleAnim;
	WalkAnim = Look.WalkAnim;
	RunAnim = Look.RunAnim;
	WalkAnimSpeed = Look.WalkAnimSpeed;
	RunAnimSpeed = Look.RunAnimSpeed;
	bSetMeshPlacement = Look.bSetMeshPlacement;
	MeshHeight = Look.MeshHeight;
	MeshYaw = Look.MeshYaw;
}
