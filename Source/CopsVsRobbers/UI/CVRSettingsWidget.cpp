#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "Input/CVRInputSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "CVRSettings"

FText UCVRSettingsWidget::GetTitle() const
{
	return LOCTEXT("Title", "CONFIGURACIÓN");
}

static UCVRInputSubsystem* InputOf(const UUserWidget* W)
{
	const ULocalPlayer* LP = W->GetOwningLocalPlayer();
	return LP ? LP->GetSubsystem<UCVRInputSubsystem>() : nullptr;
}

void UCVRSettingsWidget::Populate(UVerticalBox* InBody)
{
	UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	CVRUI::Add(Tabs, UCVRButton::Make(WidgetTree, LOCTEXT("Controls", "CONTROLES"), [this]() { bGraphicsTab = false; ListeningAction = NAME_None; Refresh(); },
		!bGraphicsTab ? CVRUI::Color::Accent * 0.6f : CVRUI::Color::PanelLight), 10.f);
	CVRUI::Add(Tabs, UCVRButton::Make(WidgetTree, LOCTEXT("Graphics", "GRÁFICOS"), [this]() { bGraphicsTab = true; ListeningAction = NAME_None; Refresh(); },
		bGraphicsTab ? CVRUI::Color::Accent * 0.6f : CVRUI::Color::PanelLight), 0.f);
	CVRUI::Add(InBody, Tabs, 16.f);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	if (bGraphicsTab) PopulateGraphics(Content);
	else PopulateControls(Content);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->AddChild(Content);
	CVRUI::Add(InBody, CVRUI::Panel(WidgetTree, Scroll, CVRUI::Color::Panel, 24.f), 0.f, true);
}

static UHorizontalBox* LabeledRow(UWidgetTree* Tree, const FText& Label, UWidget* Control, float LabelWidth = 340.f)
{
	UHorizontalBox* H = Tree->ConstructWidget<UHorizontalBox>();
	USizeBox* L = Tree->ConstructWidget<USizeBox>();
	L->SetWidthOverride(LabelWidth);
	L->SetContent(CVRUI::Text(Tree, Label, 17, CVRUI::Color::Text));
	CVRUI::Add(H, L, 12.f);
	USizeBox* C = Tree->ConstructWidget<USizeBox>();
	C->SetWidthOverride(320.f);
	C->SetContent(Control);
	CVRUI::Add(H, C, 0.f);
	return H;
}

void UCVRSettingsWidget::PopulateControls(UVerticalBox* V)
{
	UCVRInputSubsystem* In = InputOf(this);
	if (!In) return;

	CVRUI::Add(V, LabeledRow(WidgetTree, FText::Format(LOCTEXT("Sens", "Sensibilidad del ratón ({0})"), FText::AsNumber(In->GetMouseSensitivity())),
		UCVRSlider::Make(WidgetTree, 0.1f, 5.f, In->GetMouseSensitivity(), [this, In](float Value) { In->SetMouseSensitivity(Value); Refresh(); })), 8.f);
	CVRUI::Add(V, LabeledRow(WidgetTree, LOCTEXT("Invert", "Invertir eje vertical"),
		UCVRCheck::Make(WidgetTree, In->GetInvertY(), [In](bool b) { In->SetInvertY(b); })), 16.f);

	if (!LastRebindMessage.IsEmpty()) CVRUI::Add(V, CVRUI::Text(WidgetTree, LastRebindMessage, 15, CVRUI::Color::Accent), 10.f);

	ECVRInputContext LastContext = ECVRInputContext::Vehicle;
	bool bFirst = true;
	for (const FCVRBindingRow& Row : In->GetBindings())
	{
		if (bFirst || Row.Context != LastContext)
		{
			CVRUI::Add(V, CVRUI::Text(WidgetTree, Row.Context == ECVRInputContext::OnFoot ? LOCTEXT("OnFoot", "A PIE") : LOCTEXT("Vehicle", "EN VEHÍCULO"),
				20, CVRUI::Color::Accent, true), 8.f);
			LastContext = Row.Context;
			bFirst = false;
		}
		const FName Action = Row.Action;
		const bool bListening = ListeningAction == Action;
		const FText KeyLabel = bListening ? LOCTEXT("Press", "Pulsa una tecla… (Esc cancela)")
			: (Row.bIsDefault ? Row.Key.GetDisplayName() : FText::Format(LOCTEXT("Custom", "{0}  *"), Row.Key.GetDisplayName()));
		CVRUI::Add(V, LabeledRow(WidgetTree, Row.DisplayName, UCVRButton::Make(WidgetTree, KeyLabel, [this, Action]()
		{
			ListeningAction = Action;
			LastRebindMessage = FText::GetEmpty();
			Refresh();
			SetKeyboardFocus();
		}, bListening ? CVRUI::Color::Accent * 0.6f : CVRUI::Color::PanelLight, 15)), 4.f);
	}
	CVRUI::Add(V, CVRUI::Spacer(WidgetTree, 12.f), 0.f);
	CVRUI::Add(V, UCVRButton::Make(WidgetTree, LOCTEXT("ResetAll", "RESTABLECER CONTROLES POR DEFECTO"), [this, In]()
	{
		In->ResetAllBindings();
		LastRebindMessage = LOCTEXT("ResetDone", "Controles restablecidos.");
		Refresh();
	}), 0.f);
}

bool UCVRSettingsWidget::TryCaptureKey(const FKey& Key)
{
	if (ListeningAction.IsNone()) return false;
	UCVRInputSubsystem* In = InputOf(this);
	if (Key == EKeys::Escape || !In)
	{
		ListeningAction = NAME_None;
		Refresh();
		return true;
	}
	FName Swapped;
	if (In->RebindAction(ListeningAction, Key, Swapped))
	{
		LastRebindMessage = Swapped.IsNone() ? FText::Format(LOCTEXT("Bound", "Asignada la tecla {0}."), Key.GetDisplayName())
			: FText::Format(LOCTEXT("Swapped", "Asignada {0}. La acción que la usaba ha recibido la tecla anterior."), Key.GetDisplayName());
	}
	else
	{
		LastRebindMessage = FText::Format(LOCTEXT("Invalid", "{0} no se puede asignar (reservada o no válida)."), Key.GetDisplayName());
	}
	ListeningAction = NAME_None;
	Refresh();
	return true;
}

FReply UCVRSettingsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (TryCaptureKey(InKeyEvent.GetKey())) return FReply::Handled();
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UCVRSettingsWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Permite asignar botones del ratón (el clic izquierdo que abrió la escucha ya se consumió).
	if (TryCaptureKey(InMouseEvent.GetEffectingButton())) return FReply::Handled();
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UCVRSettingsWidget::PopulateGraphics(UVerticalBox* V)
{
	UGameUserSettings* S = UGameUserSettings::GetGameUserSettings();
	if (!S) return;

	const TArray<FString> Qualities = { TEXT("Baja"), TEXT("Media"), TEXT("Alta"), TEXT("Épica"), TEXT("Cinemática") };
	const int32 Current = FMath::Clamp(S->GetOverallScalabilityLevel(), 0, 4);
	CVRUI::Add(V, LabeledRow(WidgetTree, LOCTEXT("Quality", "Calidad gráfica"),
		UCVRCombo::Make(WidgetTree, Qualities, Current >= 0 ? Qualities[Current] : TEXT("Alta"), [S, Qualities](const FString& Choice)
		{
			S->SetOverallScalabilityLevel(Qualities.IndexOfByKey(Choice));
			S->ApplySettings(false);
		})), 8.f);

	// Resoluciones soportadas por el monitor (incluye 21:9 / 32:9 si el monitor las ofrece).
	TArray<FIntPoint> Resolutions;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	TArray<FString> ResOptions;
	for (const FIntPoint& R : Resolutions) ResOptions.AddUnique(FString::Printf(TEXT("%d x %d"), R.X, R.Y));
	const FIntPoint CurRes = S->GetScreenResolution();
	const FString CurResText = FString::Printf(TEXT("%d x %d"), CurRes.X, CurRes.Y);
	ResOptions.AddUnique(CurResText);
	CVRUI::Add(V, LabeledRow(WidgetTree, LOCTEXT("Res", "Resolución"),
		UCVRCombo::Make(WidgetTree, ResOptions, CurResText, [S](const FString& Choice)
		{
			FString X, Y;
			if (Choice.Split(TEXT(" x "), &X, &Y))
			{
				S->SetScreenResolution(FIntPoint(FCString::Atoi(*X), FCString::Atoi(*Y)));
				S->ApplySettings(false);
			}
		})), 8.f);

	const TArray<FString> Modes = { TEXT("Pantalla completa"), TEXT("Ventana sin bordes"), TEXT("Ventana") };
	CVRUI::Add(V, LabeledRow(WidgetTree, LOCTEXT("Mode", "Modo de pantalla"),
		UCVRCombo::Make(WidgetTree, Modes, Modes[FMath::Clamp(int32(S->GetFullscreenMode()), 0, 2)], [S, Modes](const FString& Choice)
		{
			S->SetFullscreenMode(static_cast<EWindowMode::Type>(Modes.IndexOfByKey(Choice)));
			S->ApplySettings(false);
		})), 8.f);

	CVRUI::Add(V, LabeledRow(WidgetTree, LOCTEXT("VSync", "Sincronización vertical"),
		UCVRCheck::Make(WidgetTree, S->IsVSyncEnabled(), [S](bool b) { S->SetVSyncEnabled(b); S->ApplySettings(false); })), 8.f);

	const TArray<FString> Fps = { TEXT("30"), TEXT("60"), TEXT("120"), TEXT("144"), TEXT("165"), TEXT("240"), TEXT("Sin límite") };
	const float CurFps = S->GetFrameRateLimit();
	const FString CurFpsText = CurFps <= 0.f ? TEXT("Sin límite") : FString::FromInt(FMath::RoundToInt(CurFps));
	CVRUI::Add(V, LabeledRow(WidgetTree, LOCTEXT("Fps", "Límite de FPS"),
		UCVRCombo::Make(WidgetTree, Fps, Fps.Contains(CurFpsText) ? CurFpsText : TEXT("Sin límite"), [S](const FString& Choice)
		{
			S->SetFrameRateLimit(Choice.IsNumeric() ? FCString::Atof(*Choice) : 0.f);
			S->ApplySettings(false);
		})), 8.f);

	CVRUI::Add(V, LabeledRow(WidgetTree, FText::Format(LOCTEXT("Scale", "Escala de resolución 3D ({0} %)"), FMath::RoundToInt(S->GetResolutionScaleNormalized() * 100.f)),
		UCVRSlider::Make(WidgetTree, 0.f, 1.f, S->GetResolutionScaleNormalized(), [this, S](float Value)
		{
			S->SetResolutionScaleNormalized(Value);
			S->ApplySettings(false);
			Refresh();
		})), 16.f);

	CVRUI::Add(V, UCVRButton::Make(WidgetTree, LOCTEXT("Auto", "DETECTAR AJUSTES ÓPTIMOS"), [this, S]()
	{
		S->RunHardwareBenchmark();
		S->ApplyHardwareBenchmarkResults();
		Refresh();
	}), 0.f);
	CVRUI::Add(V, CVRUI::Text(WidgetTree, LOCTEXT("Saved", "Los cambios se aplican y guardan al momento."), 14, CVRUI::Color::TextDim), 0.f);
}

#undef LOCTEXT_NAMESPACE
