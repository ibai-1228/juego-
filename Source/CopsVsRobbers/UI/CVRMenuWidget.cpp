#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "Core/CVRPlayerState.h"
#include "Online/CVRSessionSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "CVRMenu"

FText UCVRMenuWidget::GetTitle() const
{
	return ScreenType == ECVRScreen::MainMenu ? LOCTEXT("Main", "POLICÍAS VS LADRONES") : LOCTEXT("Pause", "PAUSA");
}

void UCVRMenuWidget::Populate(UVerticalBox* InBody)
{
	ACVRPlayerController* PC = CVRPC();
	UCVRSessionSubsystem* Session = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCVRSessionSubsystem>() : nullptr;
	const bool bMain = ScreenType == ECVRScreen::MainMenu;
	if (!PC) return;

	const ECVRTeam Team = bMain && Session ? Session->GetPreferredTeam() : MyTeam();
	CVRUI::Add(InBody, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Team", "Bando: {0}"),
		Team == ECVRTeam::Police ? LOCTEXT("Police", "POLICÍA") : LOCTEXT("Robbers", "LADRONES")), 22, CVRUI::TeamColor(Team), true), 24.f);

	USizeBox* Column = WidgetTree->ConstructWidget<USizeBox>();
	Column->SetWidthOverride(460.f);
	UVerticalBox* Buttons = WidgetTree->ConstructWidget<UVerticalBox>();
	Column->SetContent(Buttons);
	CVRUI::Add(InBody, Column, 0.f);

	auto Btn = [&](const FText& Label, TFunction<void()> Fn, const FLinearColor& Tint = CVRUI::Color::PanelLight)
	{
		CVRUI::Add(Buttons, UCVRButton::Make(WidgetTree, Label, MoveTemp(Fn), Tint, 22), 10.f);
	};

	if (bMain)
	{
		Btn(LOCTEXT("Play", "JUGAR"), [this]() { bShowPlayOptions = !bShowPlayOptions; Refresh(); }, CVRUI::Color::Accent * 0.6f);
		if (bShowPlayOptions && Session)
		{
			Btn(LOCTEXT("Solo", "   UN JUGADOR"), [Session]() { Session->StartSinglePlayer(); });
			Btn(LOCTEXT("Host", "   CREAR PARTIDA (los demás se unen a tu IP)"), [Session]() { Session->HostGame(); });
			UHorizontalBox* Join = WidgetTree->ConstructWidget<UHorizontalBox>();
			AddressBox = WidgetTree->ConstructWidget<UEditableTextBox>();
			AddressBox->SetHintText(LOCTEXT("IP", "Dirección IP (p. ej. 192.168.1.20)"));
			CVRUI::Add(Join, AddressBox, 8.f, true);
			CVRUI::Add(Join, UCVRButton::Make(WidgetTree, LOCTEXT("Join", "UNIRSE"), [this, Session]()
			{
				if (AddressBox) Session->JoinGame(AddressBox->GetText().ToString());
			}), 0.f);
			CVRUI::Add(Buttons, Join, 10.f);
		}
		Btn(LOCTEXT("TeamSel", "SELECCIONAR EQUIPO"), [PC]() { PC->OpenScreen(ECVRScreen::TeamSelect); });
	}
	else
	{
		Btn(LOCTEXT("Resume", "CONTINUAR"), [PC]() { PC->CloseScreen(); }, CVRUI::Color::Accent * 0.6f);
		Btn(LOCTEXT("ChangeTeam", "CAMBIAR DE EQUIPO"), [PC]() { PC->OpenScreen(ECVRScreen::TeamSelect); });
	}

	Btn(LOCTEXT("Garage", "GARAJE"), [PC]() { PC->OpenScreen(ECVRScreen::Garage); });
	Btn(LOCTEXT("Shop", "TIENDA"), [PC]() { PC->OpenScreen(ECVRScreen::Shop); });
	Btn(LOCTEXT("Custom", "PERSONALIZACIÓN"), [PC]() { PC->OpenScreen(ECVRScreen::Customization); });
	Btn(LOCTEXT("Stats", "ESTADÍSTICAS"), [PC]() { PC->OpenScreen(ECVRScreen::Stats); });
	Btn(LOCTEXT("Settings", "CONFIGURACIÓN"), [PC]() { PC->OpenScreen(ECVRScreen::Settings); });

	if (!bMain && Session)
	{
		Btn(LOCTEXT("ToMenu", "VOLVER AL MENÚ PRINCIPAL"), [Session]() { Session->ReturnToMainMenu(); });
	}
	Btn(LOCTEXT("Quit", "SALIR DEL JUEGO"), [PC]()
	{
		UKismetSystemLibrary::QuitGame(PC, PC, EQuitPreference::Quit, false);
	}, CVRUI::Color::Bad * 0.5f);
}

#undef LOCTEXT_NAMESPACE
