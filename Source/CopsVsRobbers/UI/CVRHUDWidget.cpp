#include "UI/CVRHUDWidget.h"
#include "UI/CVRUIKit.h"
#include "Characters/CVRCharacter.h"
#include "Characters/CVRHealthComponent.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerController.h"
#include "Core/CVRPlayerState.h"
#include "Vehicles/CVRVehicle.h"
#include "Weapons/CVRWeapon.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#define LOCTEXT_NAMESPACE "CVRHUD"

namespace
{
	UOverlaySlot* Place(UOverlay* O, UWidget* W, EHorizontalAlignment H, EVerticalAlignment V, const FMargin& Pad)
	{
		UOverlaySlot* S = O->AddChildToOverlay(W);
		S->SetHorizontalAlignment(H);
		S->SetVerticalAlignment(V);
		S->SetPadding(Pad);
		return S;
	}

	UWidget* Sized(UWidgetTree* T, UWidget* W, float Width, float Height = 0.f)
	{
		USizeBox* S = T->ConstructWidget<USizeBox>();
		S->SetWidthOverride(Width);
		if (Height > 0.f) S->SetHeightOverride(Height);
		S->SetContent(W);
		return S;
	}
}

TSharedRef<SWidget> UCVRHUDWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
		UOverlay* Gameplay = WidgetTree->ConstructWidget<UOverlay>();
		GameplayRoot = Gameplay;
		Place(Root, Gameplay, HAlign_Fill, VAlign_Fill, FMargin(0.f));

		// Arriba a la izquierda: bando, nivel, XP
		UVerticalBox* TL = WidgetTree->ConstructWidget<UVerticalBox>();
		TeamText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 18, CVRUI::Color::Text, true);
		LevelText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 15, CVRUI::Color::Text);
		XPBar = CVRUI::Bar(WidgetTree, 0.f);
		CVRUI::Add(TL, TeamText, 2.f);
		CVRUI::Add(TL, LevelText, 4.f);
		CVRUI::Add(TL, Sized(WidgetTree, XPBar, 220.f, 6.f), 0.f);
		Place(Gameplay, CVRUI::Panel(WidgetTree, TL, CVRUI::Color::Panel * FLinearColor(1, 1, 1, 0.7f), 12.f), HAlign_Left, VAlign_Top, FMargin(32.f));

		// Arriba a la derecha: dinero, estrellas, hora
		UVerticalBox* TR = WidgetTree->ConstructWidget<UVerticalBox>();
		StarsText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 30, CVRUI::Color::Accent, true);
		BankText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 20, CVRUI::Color::Good, true);
		CarriedText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 18, CVRUI::Color::Accent, true);
		ClockText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 15, CVRUI::Color::TextDim);
		for (UTextBlock* T : { StarsText.Get(), BankText.Get(), CarriedText.Get(), ClockText.Get() })
		{
			T->SetJustification(ETextJustify::Right);
			T->SetAutoWrapText(false);
			CVRUI::Add(TR, T, 2.f);
		}
		Place(Gameplay, TR, HAlign_Right, VAlign_Top, FMargin(32.f));

		// Centro abajo: aviso de interacción + progreso
		UVerticalBox* BC = WidgetTree->ConstructWidget<UVerticalBox>();
		PromptText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 20, CVRUI::Color::Text, true);
		PromptText->SetJustification(ETextJustify::Center);
		InteractBar = CVRUI::Bar(WidgetTree, 0.f);
		CVRUI::Add(BC, PromptText, 6.f);
		CVRUI::Add(BC, Sized(WidgetTree, InteractBar, 320.f, 8.f), 0.f);
		Place(Gameplay, BC, HAlign_Center, VAlign_Bottom, FMargin(0.f, 0.f, 0.f, 140.f));

		// Abajo a la derecha: arma/munición o velocidad, y vida
		UVerticalBox* BR = WidgetTree->ConstructWidget<UVerticalBox>();
		StatusText = CVRUI::Text(WidgetTree, FText::GetEmpty(), 24, CVRUI::Color::Text, true);
		StatusText->SetJustification(ETextJustify::Right);
		StatusText->SetAutoWrapText(false);
		HealthBar = CVRUI::Bar(WidgetTree, 1.f, CVRUI::Color::Good);
		CVRUI::Add(BR, StatusText, 6.f);
		CVRUI::Add(BR, Sized(WidgetTree, HealthBar, 260.f, 10.f), 0.f);
		Place(Gameplay, BR, HAlign_Right, VAlign_Bottom, FMargin(32.f));

		// Izquierda: radio policial y persecuciones (solo policía)
		PoliceBox = WidgetTree->ConstructWidget<UVerticalBox>();
		Place(Gameplay, Sized(WidgetTree, PoliceBox, 360.f), HAlign_Left, VAlign_Center, FMargin(32.f, 0.f));

		// Derecha: notificaciones (también visibles en menús)
		NotesBox = WidgetTree->ConstructWidget<UVerticalBox>();
		Place(Root, Sized(WidgetTree, NotesBox, 420.f), HAlign_Right, VAlign_Center, FMargin(32.f, 120.f, 32.f, 0.f));

		WidgetTree->RootWidget = Root;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible); // nunca bloquea clics
	return Super::RebuildWidget();
}

void UCVRHUDWidget::AddNotification(const FText& Message, bool bPoliceRadio)
{
	Notes.Add({ Message, GetWorld() ? float(GetWorld()->GetTimeSeconds()) : 0.f, bPoliceRadio });
	if (Notes.Num() > 6) Notes.RemoveAt(0);
	bNotesDirty = true;
}

void UCVRHUDWidget::UpdateNotifications()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const int32 Before = Notes.Num();
	Notes.RemoveAll([Now](const FNote& N) { return Now - N.Time > 6.f; });
	if (!bNotesDirty && Notes.Num() == Before) return;
	bNotesDirty = false;

	NotesBox->ClearChildren();
	for (const FNote& N : Notes)
	{
		UTextBlock* T = CVRUI::Text(WidgetTree, N.bRadio ? FText::Format(LOCTEXT("RadioNote", "RADIO · {0}"), N.Text) : N.Text, 17,
			N.bRadio ? CVRUI::Color::Police : CVRUI::Color::Text, N.bRadio);
		CVRUI::Add(NotesBox, CVRUI::Panel(WidgetTree, T, CVRUI::Color::Panel, 10.f), 6.f);
	}
}

void UCVRHUDWidget::UpdatePolicePanel()
{
	PoliceBox->ClearChildren();
	const ACVRPlayerController* PC = Cast<ACVRPlayerController>(GetOwningPlayer());
	const ACVRPlayerState* MyPS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const ACVRGameState* GS = GetWorld()->GetGameState<ACVRGameState>();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!MyPS || !GS || !Me || MyPS->GetTeam() != ECVRTeam::Police) return;

	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	CVRUI::Add(V, CVRUI::Text(WidgetTree, LOCTEXT("Pursuits", "PERSECUCIONES ACTIVAS"), 16, CVRUI::Color::Police, true), 6.f);
	bool bAny = false;
	for (const APlayerState* P : GS->PlayerArray)
	{
		const ACVRPlayerState* R = Cast<ACVRPlayerState>(P);
		if (!R || R->GetTeam() != ECVRTeam::Robbers || R->GetWantedLevel() == 0) continue;
		bAny = true;
		const APawn* RP = R->GetPawn();
		const FText Dist = RP ? FText::Format(LOCTEXT("M", "{0} m"), FMath::RoundToInt(FVector::Dist(RP->GetActorLocation(), Me->GetActorLocation()) / 100.f))
			: LOCTEXT("Unknown", "posición desconocida");
		CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Suspect", "{0}  {1}  ·  {2}  ·  lleva {3}"),
			FText::FromString(R->GetPlayerName()), FText::FromString(FString::ChrN(R->GetWantedLevel(), TEXT('★'))), Dist,
			CVRUI::Money(R->GetCarriedCash())), 14, CVRUI::Color::Text), 2.f);
	}
	if (!bAny) CVRUI::Add(V, CVRUI::Text(WidgetTree, LOCTEXT("NoPursuit", "Sin sospechosos buscados"), 14, CVRUI::Color::TextDim), 2.f);

	const TArray<FCVRReceivedAlert>& Alerts = PC->GetReceivedAlerts();
	if (Alerts.Num() > 0)
	{
		CVRUI::Add(V, CVRUI::Spacer(WidgetTree, 8.f), 0.f);
		CVRUI::Add(V, CVRUI::Text(WidgetTree, LOCTEXT("Radio", "RADIO"), 16, CVRUI::Color::Police, true), 6.f);
		for (int32 i = Alerts.Num() - 1; i >= FMath::Max(0, Alerts.Num() - 4); --i)
		{
			const FCVRReceivedAlert& A = Alerts[i];
			const int32 Ago = FMath::RoundToInt(GetWorld()->GetTimeSeconds() - A.ReceivedAt);
			const int32 Meters = FMath::RoundToInt(FVector::Dist(A.Alert.Location, Me->GetActorLocation()) / 100.f);
			CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Alert", "{0}  ·  {1} m  ·  hace {2} s"), A.Alert.Description, Meters, Ago),
				14, A.Alert.Severity >= 3 ? CVRUI::Color::Bad : CVRUI::Color::Text), 2.f);
		}
	}
	CVRUI::Add(PoliceBox, CVRUI::Panel(WidgetTree, V, CVRUI::Color::Panel * FLinearColor(1, 1, 1, 0.75f), 12.f), 0.f);
}

void UCVRHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateNotifications();

	ACVRPlayerController* PC = Cast<ACVRPlayerController>(GetOwningPlayer());
	const ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const bool bShowGameplay = PS && PC->GetPawn() && PC->GetOpenScreen() == ECVRScreen::None;
	GameplayRoot->SetVisibility(bShowGameplay ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShowGameplay) return;

	const ECVRTeam Team = PS->GetTeam();
	TeamText->SetText(Team == ECVRTeam::Police ? LOCTEXT("TP", "POLICÍA") : LOCTEXT("TR", "LADRÓN"));
	TeamText->SetColorAndOpacity(FSlateColor(CVRUI::TeamColor(Team)));
	LevelText->SetText(FText::Format(LOCTEXT("Lvl", "Nivel {0}"), PS->GetPlayerLevel()));
	XPBar->SetPercent(PS->GetLevelProgress());

	const int32 Stars = PS->GetWantedLevel();
	StarsText->SetText(Team == ECVRTeam::Robbers
		? FText::FromString(FString::ChrN(Stars, TEXT('★')) + FString::ChrN(ACVRPlayerState::MaxWantedLevel - Stars, TEXT('☆')))
		: FText::GetEmpty());
	BankText->SetText(FText::Format(LOCTEXT("Bank", "Banco {0}"), CVRUI::Money(PS->GetBank())));
	CarriedText->SetText(PS->GetCarriedCash() > 0 ? FText::Format(LOCTEXT("Carried", "Botín encima {0}"), CVRUI::Money(PS->GetCarriedCash())) : FText::GetEmpty());
	if (const ACVRGameState* GS = GetWorld()->GetGameState<ACVRGameState>())
	{
		const int32 Minutes = FMath::FloorToInt(GS->TimeOfDayMinutes);
		ClockText->SetText(FText::FromString(FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60)));
	}

	// Personaje (a pie) o vehículo
	APawn* Pawn = PC->GetPawn();
	ACVRCharacter* Char = Cast<ACVRCharacter>(Pawn);
	if (const ACVRVehicle* Veh = Cast<ACVRVehicle>(Pawn))
	{
		StatusText->SetText(FText::Format(LOCTEXT("Speed", "{0} km/h"), FMath::RoundToInt(FMath::Abs(Veh->GetSpeedKmh()))));
		const UCVRHealthComponent* H = Veh->FindComponentByClass<UCVRHealthComponent>();
		HealthBar->SetPercent(H ? H->GetHealthPercent() : 1.f);
		Char = Veh->GetDriver();
	}
	else if (Char)
	{
		const ACVRWeapon* W = Char->GetCurrentWeapon();
		StatusText->SetText(W && Char->IsWeaponDrawn()
			? FText::Format(LOCTEXT("Ammo", "{0}   {1} / {2}"), W->DisplayName, W->GetAmmoInMag(), W->GetReserveAmmo())
			: FText::GetEmpty());
		HealthBar->SetPercent(Char->GetHealth() ? Char->GetHealth()->GetHealthPercent() : 1.f);
	}

	const bool bOnFoot = Cast<ACVRCharacter>(Pawn) != nullptr;
	PromptText->SetText(bOnFoot && Char ? Char->GetFocusPrompt() : FText::GetEmpty());
	const float Progress = Char ? Char->GetInteractProgress() : 0.f;
	InteractBar->SetVisibility(Progress > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	InteractBar->SetPercent(Progress);

	PoliceRefreshAccum += InDeltaTime;
	if (PoliceRefreshAccum >= 0.5f)
	{
		PoliceRefreshAccum = 0.f;
		UpdatePolicePanel();
	}
}

#undef LOCTEXT_NAMESPACE
