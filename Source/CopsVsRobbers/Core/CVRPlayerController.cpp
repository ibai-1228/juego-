#include "Core/CVRPlayerController.h"
#include "Core/CVRGameMode.h"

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
