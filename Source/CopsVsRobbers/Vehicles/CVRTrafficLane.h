#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CVRTrafficLane.generated.h"

class USplineComponent;
class ACVRTrafficLight;

/** Carril de tráfico: spline + conexiones. Se dibujan a mano por la red de calles del mapa. */
UCLASS()
class COPSVSROBBERS_API ACVRTrafficLane : public AActor
{
	GENERATED_BODY()

public:
	ACVRTrafficLane();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USplineComponent> Spline;
	/** Carriles a los que se puede continuar al llegar al final (cruces). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly) TArray<TObjectPtr<ACVRTrafficLane>> NextLanes;
	/** Semáforo del cruce en el que termina el carril (opcional). */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly) TObjectPtr<ACVRTrafficLight> EndLight;
	/** El carril circula en el eje X (si no, en el Y): qué fase del semáforo le toca. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly) bool bAlongX = true;
	/** km/h */
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float SpeedLimitKmh = 50.f;

	ACVRTrafficLane* PickNext() const;
};
