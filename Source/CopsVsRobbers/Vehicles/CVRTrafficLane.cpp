#include "Vehicles/CVRTrafficLane.h"
#include "Components/SplineComponent.h"

ACVRTrafficLane::ACVRTrafficLane()
{
	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
}

ACVRTrafficLane* ACVRTrafficLane::PickNext() const
{
	TArray<ACVRTrafficLane*> Valid;
	for (ACVRTrafficLane* L : NextLanes) { if (L) Valid.Add(L); }
	return Valid.Num() ? Valid[FMath::RandRange(0, Valid.Num() - 1)] : nullptr;
}
