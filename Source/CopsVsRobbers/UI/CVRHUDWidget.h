#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CVRHUDWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UVerticalBox;
class UWidget;

/** HUD de juego construido en C++. Se actualiza en NativeTick leyendo el estado replicado. */
UCLASS()
class COPSVSROBBERS_API UCVRHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void AddNotification(const FText& Message, bool bPoliceRadio);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void UpdateNotifications();
	void UpdatePolicePanel();

	struct FNote { FText Text; float Time; bool bRadio; };
	TArray<FNote> Notes;
	bool bNotesDirty = false;
	float PoliceRefreshAccum = 0.f;

	UPROPERTY() TObjectPtr<UWidget> GameplayRoot;
	UPROPERTY() TObjectPtr<UTextBlock> TeamText;
	UPROPERTY() TObjectPtr<UTextBlock> LevelText;
	UPROPERTY() TObjectPtr<UProgressBar> XPBar;
	UPROPERTY() TObjectPtr<UTextBlock> BankText;
	UPROPERTY() TObjectPtr<UTextBlock> CarriedText;
	UPROPERTY() TObjectPtr<UTextBlock> StarsText;
	UPROPERTY() TObjectPtr<UTextBlock> ClockText;
	UPROPERTY() TObjectPtr<UTextBlock> PromptText;
	UPROPERTY() TObjectPtr<UProgressBar> InteractBar;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY() TObjectPtr<UVerticalBox> NotesBox;
	UPROPERTY() TObjectPtr<UVerticalBox> PoliceBox;
};
