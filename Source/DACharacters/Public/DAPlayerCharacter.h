// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACharacterBase.h"
#include "DAPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class DACHARACTERS_API ADAPlayerCharacter : public ADACharacterBase
{
	GENERATED_BODY()
	

private:
	
#pragma region Camera
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> ThirdPersonCamera;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera;
	
	/** Replicated so the server simulates the same rotation mode as the owning client (avoids movement corrections). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_InFirstPerson, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	bool bInFirstPerson = true;
	
#pragma endregion

#pragma region Input
	
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputMappingContext> DefaultMappingContext;
	
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> JumpAction;
	
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> MoveAction;
	
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> LookAction;
	
	UPROPERTY(EditAnywhere, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ToggleCameraPerspective;
	
#pragma endregion

protected:

	virtual void BeginPlay() override;
	
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void PlayerJump();
	void TogglePerspective();

	UFUNCTION(Server, Reliable)
	void ServerSetFirstPerson(bool bNewInFirstPerson);

	UFUNCTION()
	void OnRep_InFirstPerson();

	/** Applies rotation settings (all machines) and active camera (local only) for bInFirstPerson. */
	void ApplyPerspective();

#if !UE_BUILD_SHIPPING
	float DebugWalkTimeRemaining = 0.f;
	float DebugLogAccumulator = 0.f;
	float DebugAutoWalkDelay = 0.f;
	bool bDebugAutoWalkDone = false;
#endif
	
public:

	ADAPlayerCharacter();
	
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	/** Debug: walk forward for Seconds using normal (predicted) movement input. Console: DADebugWalk 2. No-op in Shipping. */
	UFUNCTION(Exec)
	void DADebugWalk(float Seconds = 2.f);

	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	FORCEINLINE UCameraComponent* GetThirdPersonCamera() const { return ThirdPersonCamera; }
	
};

