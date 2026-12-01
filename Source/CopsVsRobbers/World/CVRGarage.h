#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/CVRTypes.h"
#include "Interaction/CVRInteractable.h"
#include "CVRGarage.generated.h"

class UBoxComponent;
class UArrowComponent;
class ACVRVehicle;

/** Garaje / aparcamiento: saca el vehículo del jugador con su pintura y mejoras. */
UCLASS()
class COPSVSROBBERS_API ACVRGarage : public AActor, public ICVRInteractable
{
	GENERATED_BODY()

public:
	ACVRGarage();

	virtual bool CanInteract(const ACVRCharacter* By) const override;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const override;
	virtual void OnInteractCompleted(ACVRCharacter* By) override;
	virtual ECVRInteractKey GetInteractKey() const override { return ECVRInteractKey::Use; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> InteractBox;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UArrowComponent> SpawnPoint;
	/** None = garaje público. */
	UPROPERTY(EditAnywhere) ECVRTeam Team = ECVRTeam::None;
	UPROPERTY(EditAnywhere) TSubclassOf<ACVRVehicle> DefaultPoliceVehicle;
	UPROPERTY(EditAnywhere) TSubclassOf<ACVRVehicle> DefaultRobberVehicle;

private:
	/** Un vehículo personal por jugador: al pedir otro se retira el anterior. */
	static TMap<TWeakObjectPtr<APlayerState>, TWeakObjectPtr<ACVRVehicle>> ActiveVehicles;
};
