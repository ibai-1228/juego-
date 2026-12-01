#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CVRInteractable.generated.h"

class ACVRCharacter;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UCVRInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Cualquier cosa con la que se pueda interactuar: atracos, vehículos, ladrones (arresto),
 * compañeros caídos (reanimar), armerías, pisos francos...
 * El personaje gestiona el "mantener pulsado" en el servidor; el objeto solo define reglas.
 */
class COPSVSROBBERS_API ICVRInteractable
{
	GENERATED_BODY()

public:
	virtual bool CanInteract(const ACVRCharacter* By) const = 0;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const = 0;
	/** 0 = instantáneo. */
	virtual float GetInteractDuration(const ACVRCharacter* By) const { return 0.f; }
	/** Distancia máxima a la que debe mantenerse el jugador durante la interacción. */
	virtual float GetInteractRange() const { return 250.f; }
	virtual void OnInteractStarted(ACVRCharacter* By) {}
	virtual void OnInteractCompleted(ACVRCharacter* By) = 0;
	virtual void OnInteractCancelled(ACVRCharacter* By) {}
};
