// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DAAmbientBird.generated.h"

class UAnimSequenceBase;
class USkeletalMeshComponent;
struct FDABirdLook;

UENUM(BlueprintType)
enum class EDAAmbientBirdState : uint8
{
	Grounded,
	Flying,
};

/**
 * One crow (or other bird) of scenery: sits, pecks, struts about, takes off when someone comes near, flies off and
 * lands elsewhere. Exists only on the machine that spawned it (UDAAmbientWildlifeSubsystem); never replicated, never
 * hit by anything. Moved directly along a curve, no physics or movement component.
 */
UCLASS(NotBlueprintable)
class DAENCOUNTERS_API ADAAmbientBird : public AActor
{
	GENERATED_BODY()

public:
	ADAAmbientBird();

	/** Dresses the bird. False if the mesh did not load. */
	bool InitLook(const FDABirdLook& Look, uint32 Seed);

	/** Flies from where it is to End along an arc FlyHeight high, then lands there, or (bLand false) disappears. */
	void FlyTo(const FVector& End, bool bLand);

	EDAAmbientBirdState GetState() const { return State; }

	/** World time it may next take off on its own (set by the subsystem when it lands). */
	double GroundedUntil = 0.0;

	virtual void Tick(float DeltaSeconds) override;

private:
	void TickGrounded(double Now);
	void TickFlying(float DeltaSeconds, double Now);
	void Play(UAnimSequenceBase* Clip, bool bLoop, bool bRandomStart = false);
	void Land(double Now);

	UPROPERTY(VisibleAnywhere, Category = "Bird")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> IdleAnims;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> WalkAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> TakeOffAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> FlyAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> GlideAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> LandAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> CurrentClip;

	EDAAmbientBirdState State = EDAAmbientBirdState::Grounded;
	uint32 Roll = 1;

	// Grounded
	FVector StrollTarget = FVector::ZeroVector;
	bool bStrolling = false;
	double NextChoiceAt = 0.0;

	// Flying
	FVector FlightStart = FVector::ZeroVector;
	FVector FlightEnd = FVector::ZeroVector;
	float FlightSeconds = 1.f;
	float FlightTime = 0.f;
	float FlightArc = 0.f;
	bool bLandAtEnd = true;
	bool bPlayedLand = false;
	double TakeOffEndsAt = 0.0;
};
