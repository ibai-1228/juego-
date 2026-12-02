#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CVRHealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCVROnHealthChanged, float, Health, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCVROnHealthDepleted, AController*, DamageInstigator);

/** Vida + blindaje. Se usa en personajes y vehículos. */
UCLASS(ClassGroup = (CVR), meta = (BlueprintSpawnableComponent))
class COPSVSROBBERS_API UCVRHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCVRHealthComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Servidor. Devuelve el daño aplicado a la vida. */
	float ApplyDamage(float Amount, AController* DamageInstigator);
	void Heal(float Amount);
	void ResetHealth();
	void SetArmor(float NewArmor);

	UFUNCTION(BlueprintPure) float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure) float GetArmor() const { return Armor; }
	UFUNCTION(BlueprintPure) float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	UFUNCTION(BlueprintPure) bool IsDepleted() const { return Health <= 0.f; }

	UPROPERTY(BlueprintAssignable) FCVROnHealthChanged OnHealthChanged;
	UPROPERTY(BlueprintAssignable) FCVROnHealthDepleted OnHealthDepleted;

	UPROPERTY(EditDefaultsOnly, Category = "Health") float MaxHealth = 100.f;
	UPROPERTY(EditDefaultsOnly, Category = "Health") float MaxArmor = 100.f;
	/** Fracción del daño que absorbe el blindaje mientras quede. */
	UPROPERTY(EditDefaultsOnly, Category = "Health") float ArmorAbsorption = 0.6f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(ReplicatedUsing = OnRep_Health) float Health = 100.f;
	UPROPERTY(Replicated) float Armor = 0.f;

	UFUNCTION() void OnRep_Health(float OldHealth);
};
