#include "World/CVRGarage.h"
#include "Characters/CVRCharacter.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Vehicles/CVRVehicle.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"

#define LOCTEXT_NAMESPACE "CVRGarage"

TMap<TWeakObjectPtr<APlayerState>, TWeakObjectPtr<ACVRVehicle>> ACVRGarage::ActiveVehicles;

ACVRGarage::ACVRGarage()
{
	bReplicates = true;
	InteractBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	InteractBox->SetBoxExtent(FVector(60.f));
	InteractBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractBox->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
	RootComponent = InteractBox;

	SpawnPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("SpawnPoint"));
	SpawnPoint->SetupAttachment(RootComponent);
	SpawnPoint->SetRelativeLocation(FVector(600.f, 0.f, 50.f));
}

bool ACVRGarage::CanInteract(const ACVRCharacter* By) const
{
	return By && (Team == ECVRTeam::None || Team == By->GetTeam());
}

FText ACVRGarage::GetInteractPrompt(const ACVRCharacter* By) const
{
	return LOCTEXT("Garage", "Sacar mi vehículo");
}

void ACVRGarage::OnInteractCompleted(ACVRCharacter* By)
{
	ACVRPlayerState* PS = By->GetPlayerState<ACVRPlayerState>();
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	if (!PS || !Catalog) return;

	auto Usable = [&](FName Id)
	{
		const FCVRShopItem* Item = Catalog->FindItem(Id);
		return Item && Item->Category == ECVRItemCategory::Vehicle && PS->OwnsItem(Id)
			&& (Item->Team == ECVRTeam::None || Item->Team == PS->GetTeam());
	};

	// 1) El elegido en el garaje; 2) si no vale, el primero gratuito de su bando.
	FName VehicleId = PS->GetSelectedVehicle();
	if (!Usable(VehicleId))
	{
		VehicleId = NAME_None;
		for (const FName& Id : Catalog->GetItemIds(ECVRItemCategory::Vehicle, PS->GetTeam()))
		{
			const FCVRShopItem* Item = Catalog->FindItem(Id);
			if (Usable(Id) && Item->Price == 0) { VehicleId = Id; break; }
		}
	}

	const FCVRShopItem* Item = Catalog->FindItem(VehicleId);
	UClass* VehicleClass = Item ? Item->ActorClass.LoadSynchronous() : nullptr;
	if (!VehicleClass || !VehicleClass->IsChildOf<ACVRVehicle>())
	{
		VehicleClass = PS->GetTeam() == ECVRTeam::Police ? DefaultPoliceVehicle.Get() : DefaultRobberVehicle.Get();
	}
	if (!VehicleClass)
	{
		if (auto* PC = Cast<ACVRPlayerController>(By->GetController())) PC->Client_Notify(LOCTEXT("NoClass", "Este garaje no tiene vehículos configurados."));
		return;
	}

	if (TWeakObjectPtr<ACVRVehicle>* Old = ActiveVehicles.Find(PS))
	{
		if (Old->IsValid() && !(*Old)->GetDriver()) (*Old)->Destroy();
	}

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	ACVRVehicle* V = GetWorld()->SpawnActor<ACVRVehicle>(VehicleClass, SpawnPoint->GetComponentTransform(), P);
	if (!V)
	{
		if (auto* PC = Cast<ACVRPlayerController>(By->GetController())) PC->Client_Notify(LOCTEXT("Blocked", "La salida del garaje está bloqueada."));
		return;
	}
	V->SetOwnerPlayer(PS);
	if (!VehicleId.IsNone())
	{
		V->ApplyArchetype(VehicleId);
		FCVRVehicleConfig Config;
		if (PS->GetVehicleConfig(VehicleId, Config)) V->ApplyConfig(Config);
	}
	ActiveVehicles.Add(PS, V);
}

#undef LOCTEXT_NAMESPACE
