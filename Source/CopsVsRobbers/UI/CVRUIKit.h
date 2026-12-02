#pragma once

#include "CoreMinimal.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/CheckBox.h"
#include "Components/ComboBoxString.h"
#include "Components/Slider.h"
#include "Core/CVRTypes.h"
#include "CVRUIKit.generated.h"

class UWidgetTree;
class UTextBlock;
class UVerticalBox;
class UHorizontalBox;
class UBorder;
class UPanelWidget;
class UProgressBar;

/**
 * Kit de interfaz construida en C++ (sin assets de UMG): controles con callbacks en C++,
 * paleta y funciones de construcción reutilizadas por todas las pantallas.
 */
namespace CVRUI
{
	namespace Color
	{
		const FLinearColor Background(0.012f, 0.016f, 0.024f, 0.92f);
		const FLinearColor Panel(0.035f, 0.045f, 0.065f, 0.95f);
		const FLinearColor PanelLight(0.07f, 0.085f, 0.11f, 1.f);
		const FLinearColor Text(0.92f, 0.94f, 0.97f, 1.f);
		const FLinearColor TextDim(0.55f, 0.6f, 0.68f, 1.f);
		const FLinearColor Accent(0.96f, 0.62f, 0.08f, 1.f);   // dorado
		const FLinearColor Police(0.12f, 0.42f, 0.98f, 1.f);
		const FLinearColor Robbers(0.92f, 0.22f, 0.15f, 1.f);
		const FLinearColor Good(0.25f, 0.8f, 0.4f, 1.f);
		const FLinearColor Bad(0.95f, 0.3f, 0.25f, 1.f);
	}

	FLinearColor TeamColor(ECVRTeam Team);
	FText Money(int64 Value);

	UTextBlock* Text(UWidgetTree* Tree, const FText& Value, int32 Size = 16, const FLinearColor& Col = Color::Text, bool bBold = false);
	UBorder* Panel(UWidgetTree* Tree, UWidget* Content, const FLinearColor& Col = Color::Panel, float Padding = 16.f);
	UProgressBar* Bar(UWidgetTree* Tree, float Percent, const FLinearColor& Col = Color::Accent);
	UWidget* Spacer(UWidgetTree* Tree, float Size);

	/** Añade a una caja vertical/horizontal con relleno y, opcionalmente, ocupando el espacio sobrante. */
	void Add(UPanelWidget* Box, UWidget* Child, float PadBottomOrRight = 8.f, bool bFill = false);
}

/** Botón con callback C++ (los delegados de UMG son dinámicos; esto evita un UFUNCTION por botón). */
UCLASS()
class COPSVSROBBERS_API UCVRButton : public UButton
{
	GENERATED_BODY()

public:
	static UCVRButton* Make(UWidgetTree* Tree, const FText& Label, TFunction<void()> OnClick,
		const FLinearColor& Tint = CVRUI::Color::PanelLight, int32 FontSize = 18);
	void SetLabel(const FText& Label);
	TFunction<void()> Callback;

private:
	UFUNCTION() void HandleClicked() { if (Callback) Callback(); }
	UPROPERTY() TObjectPtr<UTextBlock> LabelText;
};

UCLASS()
class COPSVSROBBERS_API UCVRCombo : public UComboBoxString
{
	GENERATED_BODY()

public:
	static UCVRCombo* Make(UWidgetTree* Tree, const TArray<FString>& Options, const FString& Selected, TFunction<void(const FString&)> OnChanged);
	TFunction<void(const FString&)> Callback;

private:
	UFUNCTION() void HandleChanged(FString Item, ESelectInfo::Type Type) { if (Type != ESelectInfo::Direct && Callback) Callback(Item); }
};

UCLASS()
class COPSVSROBBERS_API UCVRSlider : public USlider
{
	GENERATED_BODY()

public:
	static UCVRSlider* Make(UWidgetTree* Tree, float Min, float Max, float Value, TFunction<void(float)> OnChanged);
	TFunction<void(float)> Callback;

private:
	UFUNCTION() void HandleChanged(float V) { if (Callback) Callback(V); }
	UFUNCTION() void HandleReleased() { if (Callback) Callback(GetValue()); }
};

UCLASS()
class COPSVSROBBERS_API UCVRCheck : public UCheckBox
{
	GENERATED_BODY()

public:
	static UCVRCheck* Make(UWidgetTree* Tree, bool bChecked, TFunction<void(bool)> OnChanged);
	TFunction<void(bool)> Callback;

private:
	UFUNCTION() void HandleChanged(bool b) { if (Callback) Callback(b); }
};
