#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/CVRTypes.h"
#include "CVRPlayerController.generated.h"

class UCVRScreenWidget;
class UCVRHUDWidget;

/** Pantallas de la interfaz (todas construidas en C++, carpeta UI/). */
UENUM(BlueprintType)
enum class ECVRScreen : uint8
{
	None,
	MainMenu,
	PauseMenu,
	TeamSelect,
	Shop,
	Garage,
	Customization,
	Stats,
	Settings,
	Hack
};

/** Aviso recibido por radio (policía), guardado en el cliente para el HUD. */
USTRUCT(BlueprintType)
struct FCVRReceivedAlert
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FCVRPoliceAlert Alert;
	UPROPERTY(BlueprintReadOnly) float ReceivedAt = 0.f;
};

UCLASS()
class COPSVSROBBERS_API ACVRPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void SetPawn(APawn* InPawn) override;

	// ------------------------------------------------------------ Interfaz (solo cliente local)
	UFUNCTION(BlueprintCallable, Category = "UI") void OpenScreen(ECVRScreen Screen);
	/** Cierra la pantalla actual y vuelve a la anterior lógica (menú principal / pausa / juego). */
	UFUNCTION(BlueprintCallable, Category = "UI") void CloseScreen();
	UFUNCTION(BlueprintPure, Category = "UI") ECVRScreen GetOpenScreen() const { return OpenScreenType; }
	UFUNCTION(BlueprintPure, Category = "UI") bool IsMenuWorld() const;
	void OpenHackMinigame(AActor* HeistTarget, float TimeLimit);

	const TArray<FCVRReceivedAlert>& GetReceivedAlerts() const { return ReceivedAlerts; }
	UCVRHUDWidget* GetHUDWidget() const { return HUDWidget; }

	// ------------------------------------------------------------ Peticiones al servidor
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_SelectTeam(ECVRTeam Team);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_BuyItem(FName ItemId);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_UpgradeVehicle(FName VehicleId, ECVRVehicleUpgradeSlot Slot);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_EquipVehicleItem(FName VehicleId, FName ItemId);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_SelectVehicle(FName VehicleId);
	UFUNCTION(BlueprintCallable, Server, Reliable) void Server_EquipCharacterItem(FName ItemId);

	// ------------------------------------------------------------ Del servidor a este cliente
	UFUNCTION(Client, Reliable) void Client_ShowTeamSelection();
	UFUNCTION(Client, Reliable) void Client_ReceivePoliceAlert(const FCVRPoliceAlert& Alert);
	UFUNCTION(Client, Reliable) void Client_Notify(const FText& Message);
	UFUNCTION(Client, Reliable) void Client_OpenShop();

	// ------------------------------------------------------------ Consola (pruebas)
	/** "CVR_Mejorar Veh_Pol_Patrol Engine", "CVR_Comprar Paint_MatteBlack", "CVR_Vehiculo Veh_Pol_Patrol". */
	UFUNCTION(Exec) void CVR_Mejorar(FName VehicleId, const FString& Slot);
	UFUNCTION(Exec) void CVR_Comprar(FName ItemId) { Server_BuyItem(ItemId); }
	UFUNCTION(Exec) void CVR_Vehiculo(FName VehicleId) { Server_SelectVehicle(VehicleId); }
	UFUNCTION(Exec) void CVR_Equipar(FName VehicleId, FName ItemId) { Server_EquipVehicleItem(VehicleId, ItemId); }
	/** "CVR_Equipo Policia" / "CVR_Equipo Ladrones". */
	UFUNCTION(Exec) void CVR_Equipo(const FString& Team);
	/** Solo en el editor: "CVR_DevDinero 50000 2000" (dinero y XP de prueba). No existe en el juego empaquetado. */
	UFUNCTION(Exec) void CVR_DevDinero(int32 Money, int32 XP);
	UFUNCTION(Server, Reliable) void Server_DevGrant(int32 Money, int32 XP);

protected:
	/** Eventos para quien quiera añadir efectos en Blueprint (sonido de radio, etc.). La UI ya funciona sin ellos. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI") void OnPoliceAlert(const FCVRPoliceAlert& Alert);
	UFUNCTION(BlueprintImplementableEvent, Category = "UI") void OnNotify(const FText& Message);

private:
	void Input_Pause();
	void ApplyInputModeForScreen();
	TSubclassOf<UCVRScreenWidget> ClassFor(ECVRScreen Screen) const;

	UPROPERTY() TObjectPtr<UCVRScreenWidget> OpenScreenWidget;
	UPROPERTY() TObjectPtr<UCVRHUDWidget> HUDWidget;
	ECVRScreen OpenScreenType = ECVRScreen::None;
	TArray<FCVRReceivedAlert> ReceivedAlerts;
};
