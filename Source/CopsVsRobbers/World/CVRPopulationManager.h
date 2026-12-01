#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CVRPopulationManager.generated.h"

class ACVRPedestrian;
class ACVRVehicle;
class ACVRTrafficLane;

/**
 * Mantiene la ciudad viva alrededor de los jugadores: genera y retira peatones y tráfico
 * en un anillo alrededor de cada jugador (fuera de la vista) con límites de rendimiento.
 * Colocar uno por mapa.
 */
UCLASS()
class COPSVSROBBERS_API ACVRPopulationManager : public AActor
{
	GENERATED_BODY()

public:
	ACVRPopulationManager();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Pedestrians") TArray<TSubclassOf<ACVRPedestrian>> PedestrianClasses;
	UPROPERTY(EditAnywhere, Category = "Pedestrians") int32 MaxPedestrians = 80;
	UPROPERTY(EditAnywhere, Category = "Traffic") TArray<TSubclassOf<ACVRVehicle>> TrafficClasses;
	UPROPERTY(EditAnywhere, Category = "Traffic") int32 MaxTrafficVehicles = 40;
	UPROPERTY(EditAnywhere, Category = "Ring") float SpawnMinDistance = 4000.f;
	UPROPERTY(EditAnywhere, Category = "Ring") float SpawnMaxDistance = 9000.f;
	UPROPERTY(EditAnywhere, Category = "Ring") float DespawnDistance = 12000.f;

private:
	void UpdatePopulation();
	void GetPlayerLocations(TArray<FVector>& Out) const;
	bool IsNearAnyPlayer(const FVector& P, const TArray<FVector>& Players, float Dist) const;

	TArray<TWeakObjectPtr<ACVRPedestrian>> Pedestrians;
	TArray<TWeakObjectPtr<ACVRVehicle>> Traffic;
	TArray<TWeakObjectPtr<ACVRTrafficLane>> Lanes;
	FTimerHandle UpdateTimer;
};
