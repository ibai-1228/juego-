#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/CVRPlayerController.h"
#include "Core/CVRTypes.h"
#include "CVRScreens.generated.h"

class UVerticalBox;
class UTextBlock;
class UImage;
class UEditableTextBox;
class ACVRPlayerState;
class UCVRCatalogSubsystem;
class ACVRPreviewStage;

/**
 * Base de todas las pantallas. La interfaz se construye en C++ (RebuildWidget) y se
 * vuelve a rellenar (Refresh) cuando cambian los datos replicados del jugador.
 */
UCLASS(Abstract)
class COPSVSROBBERS_API UCVRScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	ECVRScreen ScreenType = ECVRScreen::None;
	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	virtual FText GetTitle() const { return FText::GetEmpty(); }
	virtual void Populate(UVerticalBox* InBody) {}
	virtual bool ShowsBackButton() const { return true; }
	virtual bool ShowsHeaderMoney() const { return true; }

	UFUNCTION() void HandleProfileChanged() { Refresh(); }

	ACVRPlayerController* CVRPC() const { return Cast<ACVRPlayerController>(GetOwningPlayer()); }
	ACVRPlayerState* CVRPS() const;
	const UCVRCatalogSubsystem* Catalog() const;
	ECVRTeam MyTeam() const;
	void Back();

	UPROPERTY() TObjectPtr<UVerticalBox> Body;
	UPROPERTY() TObjectPtr<UTextBlock> HeaderInfo;
	bool bBoundToPlayerState = false;
};

/** Menú principal y menú de pausa (mismo widget, distintas opciones). */
UCLASS()
class COPSVSROBBERS_API UCVRMenuWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

protected:
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;
	virtual bool ShowsBackButton() const override { return false; }

private:
	bool bShowPlayOptions = false;
	UPROPERTY() TObjectPtr<UEditableTextBox> AddressBox;
};

UCLASS()
class COPSVSROBBERS_API UCVRTeamSelectWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

protected:
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;
	virtual bool ShowsBackButton() const override;

private:
	UWidget* BuildTeamColumn(ECVRTeam Team);
};

/** Tienda (y, en modo Customization, personalización del personaje) con vista previa 3D. */
UCLASS()
class COPSVSROBBERS_API UCVRShopWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;

private:
	struct FGroup { FText Name; TArray<ECVRItemCategory> Categories; };
	TArray<FGroup> Groups() const;
	bool IsCustomization() const { return ScreenType == ECVRScreen::Customization; }
	UWidget* BuildDetails(FName ItemId);

	int32 GroupIndex = 0;
	FName SelectedItem = NAME_None;
	UPROPERTY() TObjectPtr<ACVRPreviewStage> Stage;
};

UCLASS()
class COPSVSROBBERS_API UCVRGarageWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;

private:
	FName SelectedVehicle = NAME_None;
	UPROPERTY() TObjectPtr<ACVRPreviewStage> Stage;
};

UCLASS()
class COPSVSROBBERS_API UCVRStatsWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

protected:
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;
};

UCLASS()
class COPSVSROBBERS_API UCVRSettingsWidget : public UCVRScreenWidget
{
	GENERATED_BODY()

protected:
	virtual FText GetTitle() const override;
	virtual void Populate(UVerticalBox* InBody) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void PopulateControls(UVerticalBox* InBody);
	void PopulateGraphics(UVerticalBox* InBody);
	bool TryCaptureKey(const FKey& Key);

	bool bGraphicsTab = false;
	FName ListeningAction = NAME_None;
	FText LastRebindMessage;
};
