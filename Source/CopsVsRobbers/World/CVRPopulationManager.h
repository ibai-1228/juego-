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
	/** Patrullas IA: clase del coche, modelo del catálogo y cuántas hay como máximo.
	 *  Cada policía humano conectado reduce en 2 las patrullas IA. */
	UPROPERTY(EditAnywhere, Category = "Police") TSubclassOf<ACVRVehicle> PoliceNPCClass;
	UPROPERTY(EditAnywhere, Category = "Police") FName PoliceNPCArchetype = "Veh_Pol_Patrol";
	UPROPERTY(EditAnywhere, Category = "Police") int32 MaxNPCPolice = 4;
	UPROPERTY(EditAnywhere, Category = "Ring") float SpawnMinDistance = 4000.f;
	UPROPERTY(EditAnywhere, Category = "Ring") float SpawnMaxDistance = 9000.f;
	UPROPERTY(EditAnywhere, Category = "Ring") float DespawnDistance = 12000.f;

private:
	void UpdatePopulation();
	void GetPlayerLocations(TArray<FVector>& Out) const;
	bool IsNearAnyPlayer(const FVector& P, const TArray<FVector>& Players, float Dist) const;

	TArray<TWeakObjectPtr<ACVRPedestrian>> Pedestrians;
	TArray<TWeakObjectPtr<ACVRVehicle>> Traffic;
	TArray<TWeakObjectPtr<ACVRVehicle>> NPCPolice;
	ACVRVehicle* SpawnOnRandomLane(TSubclassOf<ACVRVehicle> Class, const TArray<FVector>& Players);
	TArray<TWeakObjectPtr<ACVRTrafficLane>> Lanes;
	FTimerHandle UpdateTimer;
};
