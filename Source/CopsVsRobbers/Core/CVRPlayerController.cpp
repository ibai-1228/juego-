#include "Core/CVRPlayerController.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerState.h"
#include "Economy/CVREconomySubsystem.h"
#include "Input/CVRInputSubsystem.h"
#include "UI/CVRScreens.h"
#include "UI/CVRHUDWidget.h"
#include "UI/CVRHackWidget.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"

// ============================================================ Interfaz

void ACVRPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;

	HUDWidget = CreateWidget<UCVRHUDWidget>(this, UCVRHUDWidget::StaticClass());
	// Por encima de las pantallas (para ver avisos en la tienda); no bloquea clics.
	if (HUDWidget) HUDWidget->AddToViewport(20);

	if (IsMenuWorld()) OpenScreen(ECVRScreen::MainMenu);
	else ApplyInputModeForScreen();
}

bool ACVRPlayerController::IsMenuWorld() const
{
	const ACVRGameState* GS = GetWorld() ? GetWorld()->GetGameState<ACVRGameState>() : nullptr;
	return GS && GS->bIsMenuWorld;
}

TSubclassOf<UCVRScreenWidget> ACVRPlayerController::ClassFor(ECVRScreen Screen) const
{
	switch (Screen)
	{
	case ECVRScreen::MainMenu:
	case ECVRScreen::PauseMenu:     return UCVRMenuWidget::StaticClass();
	case ECVRScreen::TeamSelect:    return UCVRTeamSelectWidget::StaticClass();
	case ECVRScreen::Shop:          return UCVRShopWidget::StaticClass();
	case ECVRScreen::Garage:        return UCVRGarageWidget::StaticClass();
	case ECVRScreen::Customization: return UCVRShopWidget::StaticClass(); // tienda en modo personaje
	case ECVRScreen::Stats:         return UCVRStatsWidget::StaticClass();
	case ECVRScreen::Settings:      return UCVRSettingsWidget::StaticClass();
	default:                        return nullptr;
	}
}

void ACVRPlayerController::OpenScreen(ECVRScreen Screen)
{
	if (!IsLocalController()) return;
	if (OpenScreenWidget)
	{
		OpenScreenWidget->RemoveFromParent();
		OpenScreenWidget = nullptr;
	}
	OpenScreenType = ECVRScreen::None;

	if (TSubclassOf<UCVRScreenWidget> Class = ClassFor(Screen))
	{
		OpenScreenWidget = CreateWidget<UCVRScreenWidget>(this, Class);
		if (OpenScreenWidget)
		{
			OpenScreenWidget->ScreenType = Screen;
			OpenScreenWidget->AddToViewport(10);
			OpenScreenType = Screen;
		}
	}
	ApplyInputModeForScreen();
}

void ACVRPlayerController::CloseScreen()
{
	const ECVRScreen Was = OpenScreenType;
	if (IsMenuWorld())
	{
		OpenScreen(ECVRScreen::MainMenu); // en el mapa de menú siempre se vuelve a él
		return;
	}
	const bool bSubScreen = Was != ECVRScreen::PauseMenu && Was != ECVRScreen::Hack && Was != ECVRScreen::None
		&& Was != ECVRScreen::TeamSelect;
	OpenScreen(bSubScreen && GetPawn() ? ECVRScreen::PauseMenu : ECVRScreen::None);
	// Sin personaje (aún no ha elegido bando) la selección de equipo no se puede cerrar.
	if (!GetPawn() && OpenScreenType == ECVRScreen::None && !IsMenuWorld()) OpenScreen(ECVRScreen::TeamSelect);
}

void ACVRPlayerController::ApplyInputModeForScreen()
{
	if (OpenScreenWidget)
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(OpenScreenWidget->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
		// El juego no se pausa (multijugador); solo se ignora el movimiento.
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
		ResetIgnoreMoveInput();
		ResetIgnoreLookInput();
	}
}

void ACVRPlayerController::OpenHackMinigame(AActor* HeistTarget, float TimeLimit)
{
	OpenScreen(ECVRScreen::None);
	UCVRHackWidget* Hack = CreateWidget<UCVRHackWidget>(this, UCVRHackWidget::StaticClass());
	if (!Hack) return;
	Hack->Setup(HeistTarget, TimeLimit);
	Hack->ScreenType = ECVRScreen::Hack;
	Hack->AddToViewport(10);
	OpenScreenWidget = Hack;
	OpenScreenType = ECVRScreen::Hack;
	ApplyInputModeForScreen();
}

void ACVRPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	const ULocalPlayer* LP = GetLocalPlayer();
	UCVRInputSubsystem* In = LP ? LP->GetSubsystem<UCVRInputSubsystem>() : nullptr;
	if (EIC && In) EIC->BindAction(In->GetAction("Pause"), ETriggerEvent::Started, this, &ACVRPlayerController::Input_Pause);
}

void ACVRPlayerController::SetPawn(APawn* InPawn)
{
	Super::SetPawn(InPawn);
	// SetPawn se ejecuta en servidor y cliente: al aparecer tras elegir bando se cierra la selección.
	if (InPawn && IsLocalController() && OpenScreenType == ECVRScreen::TeamSelect) CloseScreen();
}

void ACVRPlayerController::Input_Pause()
{
	if (IsMenuWorld()) return; // el menú principal ya está abierto
	if (OpenScreenType == ECVRScreen::None) OpenScreen(ECVRScreen::PauseMenu);
	else CloseScreen();
}

// ============================================================ RPCs

void ACVRPlayerController::Server_SelectTeam_Implementation(ECVRTeam Team)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->HandleTeamSelection(this, Team);
}

void ACVRPlayerController::Server_BuyItem_Implementation(FName ItemId)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->HandlePurchase(this, ItemId);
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

void ACVRPlayerController::Server_EquipCharacterItem_Implementation(FName ItemId)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->HandleEquipCharacterItem(this, ItemId);
}

void ACVRPlayerController::Client_ShowTeamSelection_Implementation()
{
	OpenScreen(ECVRScreen::TeamSelect);
}

void ACVRPlayerController::Client_ReceivePoliceAlert_Implementation(const FCVRPoliceAlert& Alert)
{
	FCVRReceivedAlert& R = ReceivedAlerts.AddDefaulted_GetRef();
	R.Alert = Alert;
	R.ReceivedAt = GetWorld()->GetTimeSeconds();
	if (ReceivedAlerts.Num() > 8) ReceivedAlerts.RemoveAt(0);
	if (HUDWidget) HUDWidget->AddNotification(Alert.Description, true);
	OnPoliceAlert(Alert);
}

void ACVRPlayerController::Client_Notify_Implementation(const FText& Message)
{
	if (HUDWidget) HUDWidget->AddNotification(Message, false);
	OnNotify(Message);
}

void ACVRPlayerController::Client_OpenShop_Implementation()
{
	OpenScreen(ECVRScreen::Shop);
}

// ============================================================ Consola

void ACVRPlayerController::CVR_Equipo(const FString& Team)
{
	if (Team.StartsWith(TEXT("Pol"), ESearchCase::IgnoreCase)) Server_SelectTeam(ECVRTeam::Police);
	else if (Team.StartsWith(TEXT("Lad"), ESearchCase::IgnoreCase) || Team.StartsWith(TEXT("Rob"), ESearchCase::IgnoreCase)) Server_SelectTeam(ECVRTeam::Robbers);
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
