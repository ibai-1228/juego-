#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/CVRInteractable.h"
#include "CVRSafehouse.generated.h"

class UBoxComponent;

/**
 * Piso franco de los ladrones: aquí el botín pasa al banco. Exige 0 estrellas,
 * por lo que tras cada atraco hay que perder a la policía (persecución obligatoria).
 */
UCLASS()
class COPSVSROBBERS_API ACVRSafehouse : public AActor, public ICVRInteractable
{
	GENERATED_BODY()

public:
	ACVRSafehouse();

	virtual bool CanInteract(const ACVRCharacter* By) const override;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const override;
	virtual float GetInteractDuration(const ACVRCharacter* By) const override { return 2.f; }
	virtual void OnInteractCompleted(ACVRCharacter* By) override;
	virtual ECVRInteractKey GetInteractKey() const override { return ECVRInteractKey::Use; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> InteractBox;
	/** Comisión del blanqueo (0-1). */
	UPROPERTY(EditAnywhere) float LaunderingFee = 0.1f;
};
