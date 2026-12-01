#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Characters/CVRCharacter.h"
#include "Weapons/CVRWeapon.h"
#include "CVRAnimInstance.generated.h"

/**
 * Base C++ del Animation Blueprint de los personajes (ABP_Police / ABP_Robber heredan de esta clase).
 * Calcula en C++ todas las variables que el grafo necesita, para que el AnimBP solo contenga
 * la máquina de estados y las mezclas (ver docs/ANIMATION.md).
 */
UCLASS()
class COPSVSROBBERS_API UCVRAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	// Locomoción
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion") float Speed = 0.f;
	/** -180..180: dirección del movimiento respecto a donde mira el personaje (blendspace de estrafeo). */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion") float Direction = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion") bool bIsInAir = false;
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion") bool bIsAccelerating = false;
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion") bool bIsSprinting = false;
	/** Inclinación lateral al girar corriendo (-1..1). */
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion") float Lean = 0.f;

	// Combate
	UPROPERTY(BlueprintReadOnly, Category = "Combat") bool bWeaponDrawn = false;
	UPROPERTY(BlueprintReadOnly, Category = "Combat") bool bAiming = false;
	UPROPERTY(BlueprintReadOnly, Category = "Combat") bool bReloading = false;
	UPROPERTY(BlueprintReadOnly, Category = "Combat") ECVRWeaponAnimType WeaponType = ECVRWeaponAnimType::Pistol;
	/** Aim offset: pitch/yaw del apuntado respecto al cuerpo. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat") float AimPitch = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Combat") float AimYaw = 0.f;

	// Estado
	UPROPERTY(BlueprintReadOnly, Category = "State") ECVRCharacterState CharacterState = ECVRCharacterState::Normal;
	UPROPERTY(BlueprintReadOnly, Category = "State") bool bInVehicle = false;
	UPROPERTY(BlueprintReadOnly, Category = "State") bool bIsDriver = false;

private:
	UPROPERTY() TObjectPtr<ACVRCharacter> Character;
	float LastYaw = 0.f;
};
