// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DACombatFeedback.h"
#include "AbilitySystemComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Combat/DACombatFeedbackComponent.h"
#include "Combat/DACombatHit.h"
#include "Combat/DACombatSettings.h"
#include "DAAbilitySystemComponent.h"
#include "DAAttributeSet.h"
#include "DAPlayerState.h"
#include "Engine/World.h"
#include "FXSystemAsset.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"

FDACombatFeedback::FOnServerFeedback FDACombatFeedback::OnServerFeedback;

namespace DACombatFeedbackPrivate
{
	/** Height above the middle of the body where a blow with no traced point is drawn. */
	constexpr double ChestHeight = 35.0;

	FDAFeedbackEffect MakeEffect(const TCHAR* Effect, float Scale, const TCHAR* Sound = nullptr, float Volume = 1.f, float Pitch = 1.f)
	{
		FDAFeedbackEffect Out;
		Out.Effect = TSoftObjectPtr<UFXSystemAsset>(FSoftObjectPath(Effect));
		Out.Scale = Scale;
		if (Sound)
		{
			Out.Sound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(Sound));
		}
		Out.Volume = Volume;
		Out.Pitch = Pitch;
		return Out;
	}

	EDABodySurface SurfaceOf(const UAbilitySystemComponent& ASC)
	{
		const UDAAbilitySystemComponent* Fighter = Cast<UDAAbilitySystemComponent>(&ASC);
		return Fighter ? Fighter->GetBodySurface() : EDABodySurface::Flesh;
	}

	/** Null if the slot is empty or the asset isn't on this machine. */
	const UDACombatFeedbackDataAsset* FindFeedbackAsset(const TSoftObjectPtr<UDACombatFeedbackDataAsset>& Slot)
	{
		if (const UDACombatFeedbackDataAsset* Loaded = Slot.Get())
		{
			return Loaded;
		}
		// Asked for on every hit, so a missing asset is looked for on disk once, not each time.
		static FSoftObjectPath Tried;
		const FSoftObjectPath Path = Slot.ToSoftObjectPath();
		if (Path.IsNull() || Path == Tried)
		{
			return nullptr;
		}
		Tried = Path;
		if (!FPackageName::DoesPackageExist(Path.GetLongPackageName()))
		{
			return nullptr;
		}
		UDACombatFeedbackDataAsset* Asset = Slot.LoadSynchronous();
		if (Asset && !GIsEditor)
		{
			Asset->AddToRoot(); // Nothing else holds it in a game. The editor keeps its own assets, and must be able to delete them.
		}
		return Asset;
	}

	void SetCurve(FRuntimeFloatCurve& Curve, std::initializer_list<FVector2f> Keys)
	{
		FRichCurve* Rich = Curve.GetRichCurve();
		for (const FVector2f& Key : Keys)
		{
			Rich->AddKey(Key.X, Key.Y);
		}
	}
}

FDACombatFeedbackSettings::FDACombatFeedbackSettings()
	: Unarmed(EDAShakeTier::Light, EDAShakeTier::Light, 0.f, 0.2f, false)
	, Dagger(EDAShakeTier::Light, EDAShakeTier::Light, 0.f, 0.25f, true)
	, Sword(EDAShakeTier::Light, EDAShakeTier::Medium, 0.3f, 0.65f, true)
	, Axe(EDAShakeTier::Medium, EDAShakeTier::Heavy, 0.5f, 1.f, true)
	, Spear(EDAShakeTier::Light, EDAShakeTier::Medium, 0.25f, 0.6f, true)
	, Bow(EDAShakeTier::Light, EDAShakeTier::Medium, 0.f, 0.2f, false)
	, Staff(EDAShakeTier::Medium, EDAShakeTier::Heavy, 0.4f, 0.9f, false)
	, Other(EDAShakeTier::Medium, EDAShakeTier::Heavy, 0.35f, 0.9f, true)
{
	using DACombatFeedbackPrivate::MakeEffect;
	// Owned packs that already sit in Content on the PC. None is in git: without them these slots stay quiet.
	const TCHAR* Sparks = TEXT("/Game/A_Surface_Footstep/Niagara_FX/ParticleSystems/PSN_Sparks_Surface.PSN_Sparks_Surface");
	const TCHAR* Dirt = TEXT("/Game/A_Surface_Footstep/Niagara_FX/ParticleSystems/PSN_Dirt_Surface.PSN_Dirt_Surface");
	const TCHAR* Dust = TEXT("/Game/A_Surface_Footstep/Niagara_FX/ParticleSystems/PSN_General1_Surface.PSN_General1_Surface");
	const TCHAR* Chips = TEXT("/Game/A_Surface_Footstep/Niagara_FX/ParticleSystems/PSN_Gravel_Surface.PSN_Gravel_Surface");
	// No pack has a sword clash: a pick on stone stands in for metal, an axe on a trunk for wood.
	const TCHAR* Clang = TEXT("/Game/EasyBuildingSystem/Audio/Sounds/Interactions/Mining/SC_Pickaxe_Hit.SC_Pickaxe_Hit");
	const TCHAR* Thud = TEXT("/Game/EasyBuildingSystem/Audio/Sounds/Interactions/Chopping/SC_Hatchet_Hit.SC_Hatchet_Hit");

	Blood = MakeEffect(TEXT("/Game/Realistic_Starter_VFX_Pack_Vol2/Particles/Blood/P_Blood_Splat_Cone.P_Blood_Splat_Cone"), 1.f);
	BoneChips = MakeEffect(Chips, 0.8f);
	WoodChips = MakeEffect(Dust, 0.8f, Thud, 0.7f);
	HitSparks = MakeEffect(Sparks, 0.7f, Clang, 0.5f, 1.1f);
	GuardClang = MakeEffect(Sparks, 1.f, Clang);
	GuardThud = MakeEffect(Dust, 0.6f, Thud, 0.8f, 0.8f);
	ParryClang = MakeEffect(Sparks, 1.5f, Clang, 1.2f, 1.3f);
	GroundDust = MakeEffect(Dirt, 1.f);

	// Light snaps and is gone, medium dies away evenly, heavy swells for a moment and rolls on.
	using DACombatFeedbackPrivate::SetCurve;
	SetCurve(LightShake.StrengthOverTime, { { 0.f, 1.f }, { 0.3f, 0.35f }, { 1.f, 0.f } });
	SetCurve(MediumShake.StrengthOverTime, { { 0.f, 1.f }, { 0.5f, 0.4f }, { 1.f, 0.f } });
	SetCurve(HeavyShake.StrengthOverTime, { { 0.f, 0.8f }, { 0.12f, 1.f }, { 0.55f, 0.45f }, { 1.f, 0.f } });

	// Made from Data/Combat/DamageNumbers.csv by scripts/editor/build_combat_feedback.py.
	DamageNumberTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/DarkAge/Combat/DT_DamageNumbers.DT_DamageNumbers")));
}

const FDACombatFeedbackSettings& FDACombatFeedbackSettings::Get()
{
	const UDACombatSettings* Project = GetDefault<UDACombatSettings>();
	const UDACombatFeedbackDataAsset* Asset = DACombatFeedbackPrivate::FindFeedbackAsset(Project->FeedbackAsset);
	return Asset ? Asset->Settings : Project->Feedback;
}

const FDAFeedbackEffect& FDACombatFeedbackSettings::GetEffect(EDAFeedbackEffect Which) const
{
	switch (Which)
	{
	case EDAFeedbackEffect::Blood: return Blood;
	case EDAFeedbackEffect::BoneChips: return BoneChips;
	case EDAFeedbackEffect::WoodChips: return WoodChips;
	case EDAFeedbackEffect::HitSparks: return HitSparks;
	case EDAFeedbackEffect::GuardClang: return GuardClang;
	case EDAFeedbackEffect::GuardThud: return GuardThud;
	case EDAFeedbackEffect::ParryClang: return ParryClang;
	case EDAFeedbackEffect::GroundDust: return GroundDust;
	}
	return GroundDust;
}

const FDAShakeTierSettings* FDACombatFeedbackSettings::GetShake(EDAShakeTier Tier) const
{
	switch (Tier)
	{
	case EDAShakeTier::None: return nullptr;
	case EDAShakeTier::Light: return &LightShake;
	case EDAShakeTier::Medium: return &MediumShake;
	case EDAShakeTier::Heavy: return &HeavyShake;
	}
	return nullptr;
}

const FDAWeaponFeedback& FDACombatFeedbackSettings::GetWeapon(const TOptional<EDAWeaponKind>& Kind) const
{
	if (!Kind.IsSet())
	{
		return Other;
	}
	switch (Kind.GetValue())
	{
	case EDAWeaponKind::Unarmed: return Unarmed;
	case EDAWeaponKind::Dagger: return Dagger;
	case EDAWeaponKind::Sword: return Sword;
	case EDAWeaponKind::Axe: return Axe;
	case EDAWeaponKind::Spear: return Spear;
	case EDAWeaponKind::Bow: return Bow;
	case EDAWeaponKind::Staff: return Staff;
	}
	return Other;
}

FDADamageNumberStyle FDACombatFeedbackSettings::GetNumberStyle(const TOptional<EDADamageType>& Type) const
{
	// Rows go by name, so a new damage type needs only a row.
	const UDataTable* Table = DamageNumberTable.Get();
	if (Table && Table->GetRowStruct() && Table->GetRowStruct()->IsChildOf(FDADamageNumberRow::StaticStruct()))
	{
		const FName RowName = Type.IsSet()
			? FName(*StaticEnum<EDADamageType>()->GetNameStringByValue(static_cast<int64>(Type.GetValue()))) : FName(TEXT("Other"));
		if (const FDADamageNumberRow* Row = Table->FindRow<FDADamageNumberRow>(RowName, TEXT("Damage numbers"), /*bWarnIfRowMissing*/ false))
		{
			return FDADamageNumberStyle(Row->Colour, Row->Motion, Row->SizeScale);
		}
	}
	if (!Type.IsSet())
	{
		return OtherNumber;
	}
	switch (Type.GetValue())
	{
	case EDADamageType::Slash: return SlashNumber;
	case EDADamageType::Pierce: return PierceNumber;
	case EDADamageType::Blunt: return BluntNumber;
	case EDADamageType::Arcane: return ArcaneNumber;
	case EDADamageType::Fire:
	case EDADamageType::Cold:
	case EDADamageType::Rot: return OtherNumber;
	}
	return OtherNumber;
}

FDACombatFeedbackRules::FEffectList FDACombatFeedbackRules::SelectEffects(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings)
{
	FEffectList Effects;
	switch (Hit.Kind)
	{
	case EDAHitFeedbackKind::Ground:
		Effects.Add(EDAFeedbackEffect::GroundDust);
		return Effects;
	case EDAHitFeedbackKind::Parried:
		Effects.Add(Hit.bMetal ? EDAFeedbackEffect::ParryClang : EDAFeedbackEffect::GuardThud);
		return Effects;
	case EDAHitFeedbackKind::Blocked:
		Effects.Add(Hit.bMetal ? EDAFeedbackEffect::GuardClang : EDAFeedbackEffect::GuardThud);
		return Effects;
	case EDAHitFeedbackKind::GuardBroken:
		// The guard caught it and gave way: the rest of the blow goes on into the body.
		Effects.Add(Hit.bMetal ? EDAFeedbackEffect::GuardClang : EDAFeedbackEffect::GuardThud);
		break;
	case EDAHitFeedbackKind::Hit:
	case EDAHitFeedbackKind::PostureBroken:
	case EDAHitFeedbackKind::Executed:
		if (Settings.bArmourSparks && Hit.bMetal && Hit.bMetalArmour && Hit.Surface == EDABodySurface::Flesh)
		{
			Effects.Add(EDAFeedbackEffect::HitSparks);
		}
		break;
	}

	switch (Hit.Surface)
	{
	case EDABodySurface::Flesh:
	case EDABodySurface::Hide:
		if (Settings.bBlood)
		{
			Effects.Add(EDAFeedbackEffect::Blood);
		}
		break;
	case EDABodySurface::Bone:
		Effects.Add(EDAFeedbackEffect::BoneChips);
		break;
	case EDABodySurface::Wood:
		Effects.Add(EDAFeedbackEffect::WoodChips);
		break;
	}
	return Effects;
}

float FDACombatFeedbackRules::EffectScale(EDAFeedbackEffect Which, const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings)
{
	return FMath::Max(0.f, Settings.EffectIntensity * Settings.GetEffect(Which).Scale
		* (Hit.bHeavy ? Settings.HeavyEffectScale : 1.f)
		* (Hit.bCritical ? Settings.CriticalEffectScale : 1.f));
}

EDAShakeTier FDACombatFeedbackRules::SelectShake(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings)
{
	const FDAWeaponFeedback& Weapon = Settings.GetWeapon(Hit.GetWeapon());
	const EDAShakeTier Own = Hit.bHeavy ? Weapon.HeavyShake : Weapon.LightShake;
	switch (Hit.Kind)
	{
	case EDAHitFeedbackKind::Hit:
	case EDAHitFeedbackKind::Blocked:
		return Own;
	case EDAHitFeedbackKind::Parried:
		return Settings.ParryShake;
	case EDAHitFeedbackKind::GuardBroken:
	case EDAHitFeedbackKind::PostureBroken:
	case EDAHitFeedbackKind::Executed:
		return FMath::Max(Own, Settings.BreakShake);
	case EDAHitFeedbackKind::Ground:
		// An arrow in the dirt shakes nothing.
		return Hit.bHeavy && Hit.bMelee ? Own : EDAShakeTier::None;
	}
	return EDAShakeTier::None;
}

float FDACombatFeedbackRules::ShakeScale(const FDAHitFeedback& Hit, bool bIsTarget, bool bIsAttacker, float Distance, const FDACombatFeedbackSettings& Settings)
{
	float Scale = 0.f;
	if (bIsTarget)
	{
		Scale = Settings.TargetShakeScale;
	}
	else if (bIsAttacker)
	{
		Scale = Hit.bMelee ? Settings.AttackerShakeScale : 0.f;
	}
	else if (Settings.BystanderShakeRadius > 0.f)
	{
		Scale = Settings.BystanderShakeScale * FMath::Clamp(1.f - Distance / Settings.BystanderShakeRadius, 0.f, 1.f);
	}
	return FMath::Max(0.f, Scale * Settings.ShakeIntensity * (Hit.Kind == EDAHitFeedbackKind::Blocked ? Settings.BlockedShakeScale : 1.f));
}

float FDACombatFeedbackRules::ShakeStrength(float Elapsed, const FDAShakeTierSettings& Tier)
{
	if (Elapsed < 0.f || Elapsed >= Tier.Duration)
	{
		return 0.f;
	}
	const float Alpha = Elapsed / Tier.Duration;
	const FRichCurve* Curve = Tier.StrengthOverTime.GetRichCurveConst();
	return Curve && Curve->GetNumKeys() > 0 ? FMath::Max(0.f, Curve->Eval(Alpha)) : FMath::Square(1.f - Alpha);
}

FVector FDACombatFeedbackRules::ShakeOffset(float Elapsed, const FDAShakeTierSettings& Tier)
{
	const float Phase = 2.f * UE_PI * Tier.Frequency * Elapsed;
	// Three rates that don't divide each other, so the view wanders instead of swinging along one line.
	return FVector(FMath::Sin(Phase), FMath::Sin(Phase * 0.83f + 1.7f), FMath::Sin(Phase * 0.61f + 3.9f)) * ShakeStrength(Elapsed, Tier);
}

float FDACombatFeedbackRules::BlowWeight(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings)
{
	const FDAWeaponFeedback& Weapon = Settings.GetWeapon(Hit.GetWeapon());
	const float FromWeapon = Hit.bHeavy ? Weapon.HeavyWeight : Weapon.LightWeight;
	const float FromDamage = FMath::Min(1.f, Hit.HealthPercent / (100.f * FMath::Max(0.01f, Settings.HeaviestDamageHealthShare)));
	return FMath::Clamp(FMath::Lerp(FromWeapon, FromDamage, Settings.DamageShareOfWeight), 0.f, 1.f);
}

float FDACombatFeedbackRules::HitStopSeconds(const FDAHitFeedback& Hit, const FDACombatFeedbackSettings& Settings)
{
	if (!Settings.bHitStop || !Hit.bMelee || Hit.Kind == EDAHitFeedbackKind::Ground)
	{
		return 0.f;
	}
	float Seconds = 0.f;
	if (Hit.Kind == EDAHitFeedbackKind::Parried)
	{
		Seconds = Settings.ParryHitStop;
	}
	else if (!Settings.GetWeapon(Hit.GetWeapon()).bHitStop)
	{
		return 0.f;
	}
	else if (Hit.bCritical && Hit.Kind != EDAHitFeedbackKind::Blocked)
	{
		Seconds = Settings.CriticalHitStop;
	}
	else
	{
		Seconds = FMath::Lerp(Settings.LightestHitStop, Settings.HeaviestHitStop, BlowWeight(Hit, Settings));
	}
	return FMath::Clamp(Seconds * Settings.HitStopScale, 0.f, Settings.MaxHitStop);
}

double FDACombatFeedbackRules::ExtendHitStop(double Start, double End, double Now, float Seconds, float MaxSeconds)
{
	return FMath::Min(FMath::Max(End, Now + Seconds), Start + MaxSeconds);
}

float FDACombatFeedbackRules::CriticalSize(float Multiplier, const FDACombatFeedbackSettings& Settings)
{
	const float Size = 1.f + FMath::Max(0.f, Multiplier - 1.f) * Settings.CriticalSizeGrowth;
	return FMath::Min(FMath::Max(Size, Settings.MinCriticalSizeScale), Settings.MaxCriticalSizeScale);
}

FDADamageNumberStyle FDACombatFeedbackRules::NumberStyle(const FDAHitFeedback& Hit, bool bTaken, const FDACombatFeedbackSettings& Settings)
{
	FDADamageNumberStyle Style = Settings.GetNumberStyle(Hit.GetDamageType());
	if (Hit.bCritical)
	{
		Style.SizeScale *= CriticalSize(Hit.CriticalMultiplier, Settings);
	}
	if (bTaken && Settings.bRecolourDamageTaken)
	{
		Style.Colour = Settings.TakenColour;
	}
	else if (Hit.bCritical && Settings.bRecolourCriticals)
	{
		Style.Colour = Settings.CriticalColour;
	}
	return Style;
}

FVector2D FDACombatFeedbackRules::NumberOffset(EDADamageNumberMotion Motion, float Alpha, float Side)
{
	Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
	switch (Motion)
	{
	case EDADamageNumberMotion::Rise:
		return FVector2D(0.0, 1.0 - FMath::Square(1.0 - Alpha));
	case EDADamageNumberMotion::Arc:
		// Quickly up to its full height, then slower back down to where it started.
		return FVector2D(Side * 0.6 * Alpha, 1.0 - FMath::Square(Alpha < 0.35f ? 1.0 - Alpha / 0.35 : (Alpha - 0.35) / 0.65));
	case EDADamageNumberMotion::Still:
		break;
	}
	return FVector2D::ZeroVector;
}

float FDACombatFeedbackRules::NumberOpacity(float Alpha)
{
	return FMath::Clamp((1.f - Alpha) / 0.4f, 0.f, 1.f);
}

bool FDACombatFeedbackRules::SeesNumber(bool bIsTarget, bool bIsAttacker, const FDACombatFeedbackSettings& Settings)
{
	if (!Settings.bDamageNumbers)
	{
		return false;
	}
	switch (Settings.NumberAudience)
	{
	case EDADamageNumberAudience::Attacker: return bIsAttacker;
	case EDADamageNumberAudience::AttackerAndTarget: return bIsAttacker || bIsTarget;
	case EDADamageNumberAudience::Everyone: return true;
	}
	return false;
}

FVector FDACombatFeedbackRules::ImpactPoint(const FVector& TargetLocation, float TargetRadius, const FVector& Origin, bool bOnGuard, const FHitResult* Traced)
{
	// A sweep that starts inside the body has no real impact point, and a guard is met in front of the body.
	if (Traced && !bOnGuard && !Traced->bStartPenetrating && !Traced->ImpactPoint.IsNearlyZero())
	{
		return Traced->ImpactPoint;
	}
	const FVector Towards = (Origin - TargetLocation).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	return TargetLocation + Towards * (TargetRadius + (bOnGuard ? 20.0 : 0.0)) + FVector(0.0, 0.0, DACombatFeedbackPrivate::ChestHeight);
}

void FDACombatFeedback::ServerSendHit(const UAbilitySystemComponent& SourceASC, const UAbilitySystemComponent& TargetASC,
	const FDACombatHit& Hit, EDACombatHitOutcome Outcome, float Damage, bool bCritical, float CriticalMultiplier)
{
	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	AActor* Target = TargetASC.GetAvatarActor();
	UWorld* World = Target ? Target->GetWorld() : nullptr;
	if (!Settings.bEnabled || !World || !TargetASC.IsOwnerActorAuthoritative())
	{
		return;
	}

	FDAHitFeedback Feedback;
	switch (Outcome)
	{
	case EDACombatHitOutcome::NoTarget:
	case EDACombatHitOutcome::Avoided:
		return;
	case EDACombatHitOutcome::Parried: Feedback.Kind = EDAHitFeedbackKind::Parried; break;
	case EDACombatHitOutcome::Blocked: Feedback.Kind = EDAHitFeedbackKind::Blocked; break;
	case EDACombatHitOutcome::GuardBroken: Feedback.Kind = EDAHitFeedbackKind::GuardBroken; break;
	case EDACombatHitOutcome::PostureBroken: Feedback.Kind = EDAHitFeedbackKind::PostureBroken; break;
	case EDACombatHitOutcome::Executed: Feedback.Kind = EDAHitFeedbackKind::Executed; break;
	case EDACombatHitOutcome::Hit:
		if (Damage <= 0.f)
		{
			return; // Where the season's rules let players do each other no harm, nobody bleeds either.
		}
		Feedback.Kind = EDAHitFeedbackKind::Hit;
		break;
	}

	const bool bOnGuard = Outcome == EDACombatHitOutcome::Parried || Outcome == EDACombatHitOutcome::Blocked || Outcome == EDACombatHitOutcome::GuardBroken;
	const FVector TargetLocation = Target->GetActorLocation();
	Feedback.Location = FDACombatFeedbackRules::ImpactPoint(TargetLocation, Target->GetSimpleCollisionRadius(), Hit.Origin, bOnGuard,
		Hit.HitResult.IsSet() ? &Hit.HitResult.GetValue() : nullptr);
	Feedback.Normal = (Hit.Origin - TargetLocation).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::UpVector);
	Feedback.Attacker = SourceASC.GetAvatarActor();
	Feedback.Target = Target;
	Feedback.bHasWeapon = Hit.WeaponKind.IsSet();
	Feedback.Weapon = Hit.WeaponKind.Get(EDAWeaponKind::Unarmed);
	Feedback.bHasDamageType = Hit.DamageType.IsSet();
	Feedback.DamageType = Hit.DamageType.Get(EDADamageType::Blunt);
	Feedback.Surface = DACombatFeedbackPrivate::SurfaceOf(TargetASC);
	Feedback.bHeavy = Hit.bHeavy;
	Feedback.bMelee = Hit.bMelee;
	Feedback.bCritical = bCritical;
	Feedback.CriticalMultiplier = bCritical ? CriticalMultiplier : 1.f;
	const float FullHealth = TargetASC.GetNumericAttribute(UDAAttributeSet::GetMaxHealthAttribute());
	if (Damage > 0.f && FullHealth > 0.f)
	{
		Feedback.HealthPercent = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(100.f * Damage / FullHealth), 1, 100));
	}

	Feedback.bMetal = Settings.GetWeapon(Hit.WeaponKind).bMetal;
	if (!Hit.WeaponKind.IsSet())
	{
		// Enemies have no weapon class: people and skeletons carry iron, animals and roots don't.
		const EDABodySurface Attacker = DACombatFeedbackPrivate::SurfaceOf(SourceASC);
		Feedback.bMetal &= Attacker == EDABodySurface::Flesh || Attacker == EDABodySurface::Bone;
	}
	FGameplayTagContainer TargetTags;
	TargetASC.GetOwnedGameplayTags(TargetTags);
	const EDAArmourClass Armour = FDAWeaponRules::ArmourFromTags(TargetTags);
	Feedback.bMetalArmour = Armour == EDAArmourClass::Mail || Armour == EDAArmourClass::Plate;
	// A scratch still shows as 1, never as nothing.
	Feedback.Damage = Damage > 0.f ? FMath::Max(1, FMath::RoundToInt(Damage)) : 0;
	Send(*World, Feedback);
}

void FDACombatFeedback::ServerSendGround(AActor* Attacker, const FVector& Location, const FVector& Normal,
	const TOptional<EDAWeaponKind>& Weapon, bool bHeavy, bool bMelee)
{
	UWorld* World = Attacker ? Attacker->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client || !FDACombatFeedbackSettings::Get().bEnabled)
	{
		return;
	}
	FDAHitFeedback Feedback;
	Feedback.Kind = EDAHitFeedbackKind::Ground;
	Feedback.Location = Location;
	Feedback.Normal = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	Feedback.Attacker = Attacker;
	Feedback.bHasWeapon = Weapon.IsSet();
	Feedback.Weapon = Weapon.Get(EDAWeaponKind::Unarmed);
	Feedback.bHeavy = bHeavy;
	Feedback.bMelee = bMelee;
	Send(*World, Feedback);
}

void FDACombatFeedback::ServerSendGroundBelow(AActor* Attacker, const FVector& Point, const TOptional<EDAWeaponKind>& Weapon, bool bHeavy, bool bMelee)
{
	const UWorld* World = Attacker ? Attacker->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	FHitResult Ground;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(DAFeedbackGround), false, Attacker);
	if (World->LineTraceSingleByObjectType(Ground, Point + FVector(0.0, 0.0, 100.0), Point - FVector(0.0, 0.0, 350.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		ServerSendGround(Attacker, Ground.ImpactPoint, Ground.ImpactNormal, Weapon, bHeavy, bMelee);
	}
}

void FDACombatFeedback::Send(UWorld& World, const FDAHitFeedback& Feedback)
{
	OnServerFeedback.Broadcast(&World, Feedback);

	const FDACombatFeedbackSettings& Settings = FDACombatFeedbackSettings::Get();
	for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Player = It->Get();
		const ADAPlayerState* PlayerState = Player ? Player->GetPlayerState<ADAPlayerState>() : nullptr;
		UDACombatFeedbackComponent* Receiver = PlayerState ? PlayerState->GetCombatFeedbackComponent() : nullptr;
		if (!Receiver)
		{
			continue;
		}
		const APawn* Pawn = Player->GetPawn();
		const bool bIsTarget = Pawn && Pawn == Feedback.Target.Get();
		const bool bIsAttacker = Pawn && Pawn == Feedback.Attacker.Get();
		if (!bIsTarget && !bIsAttacker)
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
			if (FVector::DistSquared(ViewLocation, Feedback.Location) > FMath::Square(static_cast<double>(Settings.MaxViewDistance)))
			{
				continue;
			}
		}
		FDAHitFeedback Seen = Feedback;
		if (!FDACombatFeedbackRules::SeesNumber(bIsTarget, bIsAttacker, Settings))
		{
			Seen.Damage = 0;
		}
		if (!bIsTarget && !bIsAttacker && Settings.bHitStopOnlyOwnFights)
		{
			Seen.HealthPercent = 0;
		}
		Receiver->ClientHitFeedback(Seen);
	}
}
