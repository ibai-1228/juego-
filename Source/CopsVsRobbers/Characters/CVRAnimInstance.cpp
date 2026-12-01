#include "Characters/CVRAnimInstance.h"
#include "Vehicles/CVRVehicle.h"
#include "GameFramework/CharacterMovementComponent.h"

void UCVRAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Character = Cast<ACVRCharacter>(TryGetPawnOwner());
	if (Character) LastYaw = Character->GetActorRotation().Yaw;
}

void UCVRAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!Character)
	{
		Character = Cast<ACVRCharacter>(TryGetPawnOwner());
		if (!Character) return;
	}

	const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	const FVector Velocity = Character->GetVelocity();
	const FRotator ActorRot = Character->GetActorRotation();

	Speed = Velocity.Size2D();
	bIsInAir = Move->IsFalling();
	bIsAccelerating = Move->GetCurrentAcceleration().SizeSquared() > KINDA_SMALL_NUMBER;
	bIsSprinting = Character->IsSprinting() && Speed > 10.f;
	Direction = Speed > 1.f ? FRotator::NormalizeAxis(Velocity.ToOrientationRotator().Yaw - ActorRot.Yaw) : 0.f;

	// Inclinación proporcional a la velocidad de giro, suavizada.
	const float YawDelta = FRotator::NormalizeAxis(ActorRot.Yaw - LastYaw);
	LastYaw = ActorRot.Yaw;
	const float TargetLean = DeltaSeconds > 0.f ? FMath::Clamp((YawDelta / DeltaSeconds) / 180.f, -1.f, 1.f) * (Speed / 600.f) : 0.f;
	Lean = FMath::FInterpTo(Lean, TargetLean, DeltaSeconds, 6.f);

	bWeaponDrawn = Character->IsWeaponDrawn();
	bAiming = Character->IsAiming();
	if (const ACVRWeapon* W = Character->GetCurrentWeapon())
	{
		WeaponType = W->AnimType;
		bReloading = W->IsReloading();
	}
	else
	{
		bReloading = false;
	}

	// GetBaseAimRotation usa el pitch replicado en los personajes de otros jugadores.
	const FRotator Aim = (Character->GetBaseAimRotation() - ActorRot).GetNormalized();
	AimPitch = FMath::Clamp(Aim.Pitch, -90.f, 90.f);
	AimYaw = FMath::Clamp(Aim.Yaw, -120.f, 120.f);

	CharacterState = Character->GetCharacterState();
	const ACVRVehicle* V = Character->GetVehicle();
	bInVehicle = V != nullptr;
	bIsDriver = V && V->GetDriver() == Character;
}
