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

void ACVRPlayerController::CVR_Equipo(const FString& Team)
{
	if (Team.StartsWith(TEXT("Pol"), ESearchCase::IgnoreCase)) Server_SelectTeam(ECVRTeam::Police);
	else if (Team.StartsWith(TEXT("Lad"), ESearchCase::IgnoreCase) || Team.StartsWith(TEXT("Rob"), ESearchCase::IgnoreCase)) Server_SelectTeam(ECVRTeam::Robbers);
}
