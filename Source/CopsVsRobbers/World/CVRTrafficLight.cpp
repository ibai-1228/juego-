#include "World/CVRTrafficLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/GameStateBase.h"
#include "UObject/ConstructorHelpers.h"

ACVRTrafficLight::ACVRTrafficLight()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto MakePole = [this](const TCHAR* Name, const FVector& Offset)
	{
		UStaticMeshComponent* P = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		P->SetupAttachment(Root);
		P->SetRelativeLocation(Offset + FVector(0.f, 0.f, 250.f));
		P->SetRelativeScale3D(FVector(0.15f, 0.15f, 5.f));
		P->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		return P;
	};
	// Postes en esquinas opuestas del cruce: uno regula el eje X y otro el eje Y.
	PoleX = MakePole(TEXT("PoleX"), FVector(-1400.f, 1400.f, 0.f));
	PoleY = MakePole(TEXT("PoleY"), FVector(1400.f, -1400.f, 0.f));
	if (Cylinder.Succeeded())
	{
		PoleX->SetStaticMesh(Cylinder.Object);
		PoleY->SetStaticMesh(Cylinder.Object);
	}

	auto MakeLamp = [this](const TCHAR* Name, UStaticMeshComponent* Pole)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
		L->SetupAttachment(Root);
		L->SetRelativeLocation(Pole->GetRelativeLocation() + FVector(0.f, 0.f, 260.f));
		L->SetIntensity(4000.f);
		L->SetAttenuationRadius(600.f);
		L->SetCastShadows(false);
		return L;
	};
	LampX = MakeLamp(TEXT("LampX"), PoleX);
	LampY = MakeLamp(TEXT("LampY"), PoleY);
}

double ACVRTrafficLight::Now() const
{
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

CVR::ELightState ACVRTrafficLight::GetStateFor(bool bAxisX) const
{
	CVR::FLightTiming T;
	T.Green = GreenSeconds;
	T.Yellow = YellowSeconds;
	T.AllRed = AllRedSeconds;
	return CVR::LightStateFor(Now(), bAxisX, T, CycleOffset);
}

bool ACVRTrafficLight::IsGreenFor(bool bAxisX) const
{
	return GetStateFor(bAxisX) == CVR::ELightState::Green;
}

FLinearColor ACVRTrafficLight::ColorOf(CVR::ELightState S)
{
	switch (S)
	{
	case CVR::ELightState::Green:  return FLinearColor(0.1f, 1.f, 0.2f);
	case CVR::ELightState::Yellow: return FLinearColor(1.f, 0.7f, 0.05f);
	default:                       return FLinearColor(1.f, 0.05f, 0.05f);
	}
}

void ACVRTrafficLight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer) return;
	LampX->SetLightColor(ColorOf(GetStateFor(true)));
	LampY->SetLightColor(ColorOf(GetStateFor(false)));
}
