#include "World/CVRPopulationManager.h"
#include "World/CVRPedestrian.h"
#include "Vehicles/CVRVehicle.h"
#include "Vehicles/CVRTrafficLane.h"
#include "Components/SplineComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "AI/NavigationSystemBase.h"
#include "NavigationSystem.h"
#include "Core/CVRGameState.h"
#include "TimerManager.h"

ACVRPopulationManager::ACVRPopulationManager()
{
	bReplicates = false; // solo servidor; lo generado se replica por sí mismo
}

void ACVRPopulationManager::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	for (TActorIterator<ACVRTrafficLane> It(GetWorld()); It; ++It) Lanes.Add(*It);
	GetWorldTimerManager().SetTimer(UpdateTimer, this, &ACVRPopulationManager::UpdatePopulation, 1.f, true);
}

void ACVRPopulationManager::GetPlayerLocations(TArray<FVector>& Out) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* P = It->Get() ? It->Get()->GetPawn() : nullptr) Out.Add(P->GetActorLocation());
	}
}

bool ACVRPopulationManager::IsNearAnyPlayer(const FVector& P, const TArray<FVector>& Players, float Dist) const
{
	const float D2 = Dist * Dist;
	for (const FVector& L : Players) { if (FVector::DistSquared(L, P) < D2) return true; }
	return false;
}

void ACVRPopulationManager::UpdatePopulation()
{
	TArray<FVector> Players;
	GetPlayerLocations(Players);
	if (Players.Num() == 0) return;

	// Retirar lo que quedó lejos de todos.
	Pedestrians.RemoveAll([&](const TWeakObjectPtr<ACVRPedestrian>& P)
	{
		if (!P.IsValid()) return true;
		if (!IsNearAnyPlayer(P->GetActorLocation(), Players, DespawnDistance)) { P->Destroy(); return true; }
		return false;
	});
	Traffic.RemoveAll([&](const TWeakObjectPtr<ACVRVehicle>& V)
	{
		if (!V.IsValid()) return true;
		if (V->GetDriver()) return true; // un jugador lo ha robado: ya no es tráfico
		if (!IsNearAnyPlayer(V->GetActorLocation(), Players, DespawnDistance)) { V->Destroy(); return true; }
		return false;
	});

	// Generar peatones en el anillo (máx. 4 por segundo para repartir el coste).
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	for (int32 i = 0; i < 4 && Nav && PedestrianClasses.Num() && Pedestrians.Num() < MaxPedestrians; ++i)
	{
		const FVector Center = Players[FMath::RandRange(0, Players.Num() - 1)];
		const FVector Offset = FVector(FMath::RandPointInCircle(1.f), 0.f).GetSafeNormal() * FMath::FRandRange(SpawnMinDistance, SpawnMaxDistance);
		FNavLocation Loc;
		if (!Nav->ProjectPointToNavigation(Center + Offset, Loc, FVector(500.f, 500.f, 2000.f))) continue;
		if (IsNearAnyPlayer(Loc.Location, Players, SpawnMinDistance)) continue;

		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		TSubclassOf<ACVRPedestrian> Cls = PedestrianClasses[FMath::RandRange(0, PedestrianClasses.Num() - 1)];
		if (ACVRPedestrian* Ped = GetWorld()->SpawnActor<ACVRPedestrian>(Cls, Loc.Location + FVector(0, 0, 100), FRotator(0, FMath::FRandRange(0.f, 360.f), 0), SP))
		{
			Pedestrians.Add(Ped);
		}
	}

	// Generar tráfico sobre carriles que caen en el anillo.
	for (int32 i = 0; i < 2 && TrafficClasses.Num() && Traffic.Num() < MaxTrafficVehicles; ++i)
	{
		if (ACVRVehicle* V = SpawnOnRandomLane(TrafficClasses[FMath::RandRange(0, TrafficClasses.Num() - 1)], Players)) Traffic.Add(V);
	}

	// Patrullas IA (no se retiran mientras persiguen a alguien).
	NPCPolice.RemoveAll([&](const TWeakObjectPtr<ACVRVehicle>& V)
	{
		if (!V.IsValid() || V->GetDriver() || !V->bNPCPolice) return true;
		if (!V->IsPursuing() && !IsNearAnyPlayer(V->GetActorLocation(), Players, DespawnDistance)) { V->Destroy(); return true; }
		return false;
	});
	const ACVRGameState* GS = GetWorld()->GetGameState<ACVRGameState>();
	const int32 HumanPolice = GS ? GS->CountTeam(ECVRTeam::Police) : 0;
	const int32 WantedPolice = FMath::Max(0, MaxNPCPolice - 2 * HumanPolice);
	if (PoliceNPCClass && NPCPolice.Num() < WantedPolice)
	{
		if (ACVRVehicle* V = SpawnOnRandomLane(PoliceNPCClass, Players))
		{
			V->bNPCPolice = true;
			if (!PoliceNPCArchetype.IsNone()) V->ApplyArchetype(PoliceNPCArchetype);
			NPCPolice.Add(V);
		}
	}
}

ACVRVehicle* ACVRPopulationManager::SpawnOnRandomLane(TSubclassOf<ACVRVehicle> Class, const TArray<FVector>& Players)
{
	if (!Class || Lanes.Num() == 0) return nullptr;
	ACVRTrafficLane* Lane = Lanes[FMath::RandRange(0, Lanes.Num() - 1)].Get();
	if (!Lane) return nullptr;
	const float Dist = FMath::FRandRange(0.f, Lane->Spline->GetSplineLength());
	const FTransform T = Lane->Spline->GetTransformAtDistanceAlongSpline(Dist, ESplineCoordinateSpace::World);
	const FVector Loc = T.GetLocation() + FVector(0, 0, 80);
	if (!IsNearAnyPlayer(Loc, Players, SpawnMaxDistance) || IsNearAnyPlayer(Loc, Players, SpawnMinDistance)) return nullptr;

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	ACVRVehicle* V = GetWorld()->SpawnActor<ACVRVehicle>(Class, Loc, T.Rotator(), SP);
	if (V) V->SetTrafficLane(Lane);
	return V;
}
