#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CVRPedestrian.generated.h"

/** Peatón IA: pasea por la NavMesh y huye de disparos, atracos y coches a toda velocidad. */
UCLASS()
class COPSVSROBBERS_API ACVRPedestrian : public ACharacter
{
	GENERATED_BODY()

public:
	ACVRPedestrian();
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	void Panic(const FVector& ThreatLocation);
	UFUNCTION(BlueprintPure) bool IsPanicking() const { return bPanicking; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly) float WalkSpeed = 140.f;
	UPROPERTY(EditDefaultsOnly) float RunSpeed = 520.f;
	UPROPERTY(EditDefaultsOnly) float WanderRadius = 2500.f;
	UPROPERTY(EditDefaultsOnly) float PanicDuration = 12.f;
	UPROPERTY(EditDefaultsOnly) float MaxHealth = 60.f;

	UPROPERTY(ReplicatedUsing = OnRep_Panicking) bool bPanicking = false;
	UFUNCTION() void OnRep_Panicking();
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	UFUNCTION() void OnRep_Dead();

	/** BP: gritos, animación de agacharse / huir. */
	UFUNCTION(BlueprintImplementableEvent) void OnPanicChanged(bool bNowPanicking);
	UFUNCTION(BlueprintImplementableEvent) void OnKilled();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void Wander();
	void EndPanic();
	FTimerHandle WanderTimer;
	FTimerHandle PanicTimer;
	float Health = 0.f;
};
