#include "Core/CVRPlayerController.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRPlayerState.h"
#include "Economy/CVREconomySubsystem.h"

void ACVRPlayerController::Server_SelectTeam_Implementation(ECVRTeam Team)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
	{
		GM->HandleTeamSelection(this, Team);
	}
}

void ACVRPlayerController::Server_BuyItem_Implementation(FName ItemId)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
	{
		GM->HandlePurchase(this, ItemId);
	}
}

void ACVRPlayerController::Client_ShowTeamSelection_Implementation()
{
	SetShowMouseCursor(true);
	SetInputMode(FInputModeGameAndUI());
	ShowTeamSelectionUI();
}

void ACVRPlayerController::Client_ReceivePoliceAlert_Implementation(const FCVRPoliceAlert& Alert)
{
	OnPoliceAlert(Alert);
}

void ACVRPlayerController::Client_Notify_Implementation(const FText& Message)
{
	OnNotify(Message);
}

void ACVRPlayerController::Client_OpenShop_Implementation()
{
	SetShowMouseCursor(true);
	SetInputMode(FInputModeGameAndUI());
	ShowShopUI();
}

void ACVRPlayerController::CVR_Equipo(const FString& Team)
{
	if (Team.StartsWith(TEXT("Pol"), ESearchCase::IgnoreCase)) Server_SelectTeam(ECVRTeam::Police);
	else if (Team.StartsWith(TEXT("Lad"), ESearchCase::IgnoreCase) || Team.StartsWith(TEXT("Rob"), ESearchCase::IgnoreCase)) Server_SelectTeam(ECVRTeam::Robbers);
}

void ACVRPlayerController::Server_UpgradeVehicle_Implementation(FName VehicleId, ECVRVehicleUpgradeSlot Slot)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->HandleVehicleUpgrade(this, VehicleId, Slot);
}

void ACVRPlayerController::Server_EquipVehicleItem_Implementation(FName VehicleId, FName ItemId)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->HandleEquipVehicleItem(this, VehicleId, ItemId);
}

void ACVRPlayerController::Server_SelectVehicle_Implementation(FName VehicleId)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->HandleSelectVehicle(this, VehicleId);
}

void ACVRPlayerController::CVR_Mejorar(FName VehicleId, const FString& Slot)
{
	const UEnum* Enum = StaticEnum<ECVRVehicleUpgradeSlot>();
	const int64 Value = Enum->GetValueByNameString(Slot);
	if (Value == INDEX_NONE || Value == int64(ECVRVehicleUpgradeSlot::None))
	{
		ClientMessage(TEXT("Ranuras: Engine Acceleration TopSpeed Brakes Tires Suspension Armor"));
		return;
	}
	Server_UpgradeVehicle(VehicleId, static_cast<ECVRVehicleUpgradeSlot>(Value));
}

void ACVRPlayerController::CVR_DevDinero(int32 Money, int32 XP)
{
	Server_DevGrant(Money, XP);
}

void ACVRPlayerController::Server_DevGrant_Implementation(int32 Money, int32 XP)
{
#if WITH_EDITOR
	ACVRPlayerState* PS = GetPlayerState<ACVRPlayerState>();
	UCVREconomySubsystem* Economy = GetWorld()->GetSubsystem<UCVREconomySubsystem>();
	if (!PS || !Economy || !GetWorld()->IsPlayInEditor()) return;
	if (Money > 0) Economy->DevGrant(PS, Money);
	if (XP > 0) PS->AwardXP(CVR::EXPEvent::HeistCompleted, XP);
#endif
}
