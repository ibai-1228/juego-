#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rules/CVRTrafficRules.h"
#include "CVRTrafficLight.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Semáforo de un cruce. El estado se calcula con el reloj del servidor (CVR::LightStateFor),
 * así que todos los jugadores ven lo mismo sin replicar nada. El tráfico IA lo consulta
 * al acercarse al final de su carril.
 */
UCLASS()
class COPSVSROBBERS_API ACVRTrafficLight : public AActor
{
	GENERATED_BODY()

public:
	ACVRTrafficLight();
	virtual void Tick(float DeltaSeconds) override;

	/** true si el tráfico que circula por el eje X (o Y) puede pasar (verde). En ámbar solo pasa quien está muy cerca. */
	bool IsGreenFor(bool bAxisX) const;
	CVR::ELightState GetStateFor(bool bAxisX) const;

	UPROPERTY(EditAnywhere, Category = "Semaforo") float GreenSeconds = 12.f;
	UPROPERTY(EditAnywhere, Category = "Semaforo") float YellowSeconds = 3.f;
	UPROPERTY(EditAnywhere, Category = "Semaforo") float AllRedSeconds = 1.5f;
	/** Desfase para que no cambien todos los cruces a la vez. */
	UPROPERTY(EditAnywhere, Category = "Semaforo") float CycleOffset = 0.f;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PoleX;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PoleY;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> LampX;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> LampY;

private:
	double Now() const;
	static FLinearColor ColorOf(CVR::ELightState S);
};
