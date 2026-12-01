#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/CVRTypes.h"
#include "Interaction/CVRInteractable.h"
#include "CVRSupplyStation.generated.h"

class UBoxComponent;

/** Armería de comisaría / traficante de armas: recarga munición y chaleco, abre la tienda. */
UCLASS()
class COPSVSROBBERS_API ACVRSupplyStation : public AActor, public ICVRInteractable
{
	GENERATED_BODY()

public:
	ACVRSupplyStation();

	virtual bool CanInteract(const ACVRCharacter* By) const override;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const override;
	virtual void OnInteractCompleted(ACVRCharacter* By) override;
	virtual ECVRInteractKey GetInteractKey() const override { return ECVRInteractKey::Use; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> InteractBox;
	UPROPERTY(EditAnywhere) ECVRTeam Team = ECVRTeam::Police;
	UPROPERTY(EditAnywhere) bool bOpensShop = true;
	UPROPERTY(EditAnywhere) float Cooldown = 30.f;

private:
	TMap<TWeakObjectPtr<APlayerState>, float> LastUse;
};
