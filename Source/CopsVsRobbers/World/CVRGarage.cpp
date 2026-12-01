#include "World/CVRGarage.h"
#include "Characters/CVRCharacter.h"
#include "Core/CVRGameMode.h"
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
	return LOCTEXT("Garage", "[E] Sacar mi vehículo");
}

void ACVRGarage::OnInteractCompleted(ACVRCharacter* By)
{
	ACVRPlayerState* PS = By->GetPlayerState<ACVRPlayerState>();
	const ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>();
	if (!PS || !GM) return;

	// Elegir vehículo y personalización a partir de lo comprado.
	TSubclassOf<ACVRVehicle> VehicleClass = PS->GetTeam() == ECVRTeam::Police ? DefaultPoliceVehicle : DefaultRobberVehicle;
	FCVRVehicleLook Look;
	for (const FName& Id : PS->GetOwnedItems())
	{
		const FCVRShopItem* Item = GM->FindShopItem(Id);
		if (!Item || (Item->Team != ECVRTeam::None && Item->Team != PS->GetTeam())) continue;
		switch (Item->Category)
		{
		case ECVRItemCategory::Vehicle:
			if (UClass* C = Item->ActorClass.LoadSynchronous()) { if (C->IsChildOf<ACVRVehicle>()) VehicleClass = C; }
			break;
		case ECVRItemCategory::VehiclePaint: Look.PaintColor = Item->Color; Look.SkinId = Id; break;
		case ECVRItemCategory::VehicleUpgrade:
			if (Item->UpgradeSlot == ECVRVehicleUpgradeSlot::Engine) Look.EngineLevel = FMath::Max(Look.EngineLevel, Item->Value);
			if (Item->UpgradeSlot == ECVRVehicleUpgradeSlot::Armor)  Look.ArmorLevel = FMath::Max(Look.ArmorLevel, Item->Value);
			break;
		default: break;
		}
	}
	if (!VehicleClass) return;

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
	V->ApplyLook(Look);
	ActiveVehicles.Add(PS, V);
}

#undef LOCTEXT_NAMESPACE
