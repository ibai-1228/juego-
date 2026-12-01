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

	/** Garaje (lo usará el menú de la Fase 9). */
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_UpgradeVehicle(FName VehicleId, ECVRVehicleUpgradeSlot Slot);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_EquipVehicleItem(FName VehicleId, FName ItemId);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_SelectVehicle(FName VehicleId);

	/** Consola: "CVR_Mejorar Veh_Patrol Engine", "CVR_Comprar Paint_MatteBlack", "CVR_Vehiculo Veh_Patrol". */
	UFUNCTION(Exec) void CVR_Mejorar(FName VehicleId, const FString& Slot);
	UFUNCTION(Exec) void CVR_Comprar(FName ItemId) { Server_BuyItem(ItemId); }
	UFUNCTION(Exec) void CVR_Vehiculo(FName VehicleId) { Server_SelectVehicle(VehicleId); }
	UFUNCTION(Exec) void CVR_Equipar(FName VehicleId, FName ItemId) { Server_EquipVehicleItem(VehicleId, ItemId); }

	/** Solo en el editor: "CVR_DevDinero 50000 2000" (dinero y XP de prueba). No existe en el juego empaquetado. */
	UFUNCTION(Exec) void CVR_DevDinero(int32 Money, int32 XP);
	UFUNCTION(Server, Reliable) void Server_DevGrant(int32 Money, int32 XP);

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
