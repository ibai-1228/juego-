#include "UI/CVRPreviewStage.h"
#include "Vehicles/CVRVehicle.h"
#include "Weapons/CVRWeapon.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"

ACVRPreviewStage::ACVRPreviewStage()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(Root);

	StaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMesh"));
	StaticMesh->SetupAttachment(Pivot);
	StaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	SkeletalMesh->SetupAttachment(Pivot);
	SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->bCaptureEveryFrame = true;
	Capture->FOVAngle = 35.f;

	auto MakeLight = [this, Root](const TCHAR* Name, const FVector& Loc, float Intensity)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
		L->SetupAttachment(Root);
		L->SetRelativeLocation(Loc);
		L->SetIntensity(Intensity);
		L->SetAttenuationRadius(5000.f);
		L->SetCastShadows(false);
		return L;
	};
	KeyLight = MakeLight(TEXT("KeyLight"), FVector(-300.f, -400.f, 400.f), 60000.f);
	FillLight = MakeLight(TEXT("FillLight"), FVector(-300.f, 400.f, 150.f), 20000.f);
}

ACVRPreviewStage* ACVRPreviewStage::SpawnFor(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Lejos del mapa jugable, para que nada se interponga.
	ACVRPreviewStage* Stage = World->SpawnActor<ACVRPreviewStage>(FVector(0.f, 0.f, -200000.f), FRotator::ZeroRotator, P);
	if (Stage)
	{
		Stage->RenderTarget = UKismetRenderingLibrary::CreateRenderTarget2D(Stage, 1280, 720);
		Stage->Capture->TextureTarget = Stage->RenderTarget;
		Stage->Capture->ShowOnlyActors.Add(Stage);
	}
	return Stage;
}

bool ACVRPreviewStage::ShowItem(const FCVRShopItem* Item)
{
	StaticMesh->SetStaticMesh(nullptr);
	SkeletalMesh->SetSkeletalMeshAsset(nullptr);
	if (!Item) return false;

	USkeletalMesh* SK = nullptr;
	UStaticMesh* SM = nullptr;

	// Vehículos y armas: el modelo sale de su propia clase (así siempre coincide con el del juego).
	if (UClass* Cls = Item->ActorClass.LoadSynchronous())
	{
		if (const ACVRVehicle* V = Cast<ACVRVehicle>(Cls->GetDefaultObject())) SK = V->GetMesh()->GetSkeletalMeshAsset();
		if (const ACVRWeapon* W = Cast<ACVRWeapon>(Cls->GetDefaultObject())) SK = W->GetWeaponMesh()->GetSkeletalMeshAsset();
	}
	if (!SK)
	{
		UObject* Asset = Item->PreviewAsset.LoadSynchronous();
		SK = Cast<USkeletalMesh>(Asset);
		SM = Cast<UStaticMesh>(Asset);
	}

	if (SK)
	{
		SkeletalMesh->SetSkeletalMeshAsset(SK);
		Frame(SkeletalMesh);
		return true;
	}
	if (SM)
	{
		StaticMesh->SetStaticMesh(SM);
		Frame(StaticMesh);
		return true;
	}
	return false;
}

void ACVRPreviewStage::SetPaint(const FLinearColor* Body, const FLinearColor* Rims)
{
	for (int32 i = 0; i < SkeletalMesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = SkeletalMesh->CreateAndSetMaterialInstanceDynamic(i))
		{
			if (Body) MID->SetVectorParameterValue("BodyColor", *Body);
			if (Rims) MID->SetVectorParameterValue("RimColor", *Rims);
		}
	}
}

void ACVRPreviewStage::Frame(UPrimitiveComponent* Comp)
{
	// Centrar el modelo en el pivote y alejar la cámara según su tamaño.
	Comp->SetRelativeLocation(FVector::ZeroVector);
	const FBoxSphereBounds B = Comp->CalcBounds(Comp->GetComponentTransform());
	Comp->SetWorldLocation(Comp->GetComponentLocation() - (B.Origin - Pivot->GetComponentLocation()));
	const float Radius = FMath::Max(B.SphereRadius, 10.f);
	const float Distance = Radius / FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle * 0.5f)) * 1.05f;
	const FVector CamDir = FRotator(-15.f, 0.f, 0.f).Vector();
	Capture->SetWorldLocation(Pivot->GetComponentLocation() - CamDir * Distance);
	Capture->SetWorldRotation(CamDir.Rotation());
}

void ACVRPreviewStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Pivot->AddLocalRotation(FRotator(0.f, 25.f * DeltaSeconds, 0.f));
}
