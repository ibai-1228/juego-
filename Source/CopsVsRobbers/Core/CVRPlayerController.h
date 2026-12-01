#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/CVRTypes.h"
#include "CVRPlayerController.generated.h"

UCLASS()
class COPSVSROBBERS_API ACVRPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** La UI de selección de bando llama a esto. */
	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_SelectTeam(ECVRTeam Team);

	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_BuyItem(FName ItemId);

	/** Consola: "CVR_Equipo Policia" / "CVR_Equipo Ladrones". */
	UFUNCTION(Exec)
	void CVR_Equipo(const FString& Team);

	UFUNCTION(Client, Reliable)
	void Client_ShowTeamSelection();

	UFUNCTION(Client, Reliable)
	void Client_ReceivePoliceAlert(const FCVRPoliceAlert& Alert);

	UFUNCTION(Client, Reliable)
	void Client_Notify(const FText& Message);

	UFUNCTION(Client, Reliable)
	void Client_OpenShop();

protected:
	/** Implementar en WBP: abrir menú de selección de equipo. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void ShowTeamSelectionUI();

	/** Implementar en WBP: radio policial + marcador en minimapa. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnPoliceAlert(const FCVRPoliceAlert& Alert);

	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void OnNotify(const FText& Message);

	/** WBP_Shop: lista DT_Shop filtrada por equipo y llama a Server_BuyItem. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI")
	void ShowShopUI();
};
