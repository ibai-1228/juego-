#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerState.h"
#include "Online/CVRSessionSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"

#define LOCTEXT_NAMESPACE "CVRTeamSelect"

FText UCVRTeamSelectWidget::GetTitle() const
{
	return LOCTEXT("Title", "SELECCIONA TU BANDO");
}

bool UCVRTeamSelectWidget::ShowsBackButton() const
{
	// Al entrar en una partida sin bando no hay a dónde volver.
	const ACVRPlayerController* PC = CVRPC();
	return PC && (PC->IsMenuWorld() || PC->GetPawn());
}

void UCVRTeamSelectWidget::Populate(UVerticalBox* InBody)
{
	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	CVRUI::Add(Columns, BuildTeamColumn(ECVRTeam::Police), 24.f, true);
	CVRUI::Add(Columns, BuildTeamColumn(ECVRTeam::Robbers), 0.f, true);
	CVRUI::Add(InBody, Columns, 0.f, true);
}

UWidget* UCVRTeamSelectWidget::BuildTeamColumn(ECVRTeam Team)
{
	const bool bPolice = Team == ECVRTeam::Police;
	const FLinearColor Col = CVRUI::TeamColor(Team);
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();

	CVRUI::Add(V, CVRUI::Text(WidgetTree, bPolice ? LOCTEXT("P", "POLICÍAS") : LOCTEXT("R", "LADRONES"), 34, Col, true), 4.f);
	if (const ACVRGameState* GS = GetWorld() ? GetWorld()->GetGameState<ACVRGameState>() : nullptr)
	{
		if (!GS->bIsMenuWorld)
		{
			CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Count", "{0} jugadores en este bando"), GS->CountTeam(Team)), 15, CVRUI::Color::TextDim), 12.f);
		}
	}
	CVRUI::Add(V, CVRUI::Text(WidgetTree, bPolice
		? LOCTEXT("PInfo", "Mantén el orden en la ciudad. Recibe avisos de delitos por radio, persigue a los sospechosos y deténlos. Cada detención te da todo el botín que llevaban encima más una recompensa por estrella; tus compañeros cobran por asistencia.")
		: LOCTEXT("RInfo", "Planifica y ejecuta atracos, escapa de la policía y blanquea el botín en el piso franco. Cuanto mayor el golpe, más estrellas y más dura la persecución. Si te detienen, pierdes todo lo que llevas encima."),
		16, CVRUI::Color::Text), 16.f);

	CVRUI::Add(V, CVRUI::Text(WidgetTree, bPolice ? LOCTEXT("PFun", "FUNCIONES") : LOCTEXT("RAct", "ACTIVIDADES"), 18, CVRUI::Color::Accent, true), 6.f);
	const TArray<FText> Lines = bPolice
		? TArray<FText>{ LOCTEXT("p1", "• Patrullas con sirena y luces de emergencia"), LOCTEXT("p2", "• Avisos de atracos, disparos y robos de coche"),
			LOCTEXT("p3", "• Estado de las persecuciones en el HUD"), LOCTEXT("p4", "• Táser para inmovilizar y esposar (mantén E)"),
			LOCTEXT("p5", "• Recompensas por detención y por asistencia") }
		: TArray<FText>{ LOCTEXT("r1", "• Tiendas 24h y gasolineras (fácil)"), LOCTEXT("r2", "• Electrónica y joyerías (media)"),
			LOCTEXT("r3", "• Museo y banco (difícil, requiere herramientas)"), LOCTEXT("r4", "• Robo de vehículos y huida"),
			LOCTEXT("r5", "• Blanqueo en el piso franco con 0 estrellas") };
	for (const FText& L : Lines) CVRUI::Add(V, CVRUI::Text(WidgetTree, L, 15, CVRUI::Color::Text), 2.f);
	CVRUI::Add(V, CVRUI::Spacer(WidgetTree, 12.f), 0.f);

	// Vehículos y equipamiento salen del catálogo: siempre coinciden con lo que hay en la tienda.
	auto ListFrom = [&](const FText& Heading, const TArray<ECVRItemCategory>& Cats)
	{
		CVRUI::Add(V, CVRUI::Text(WidgetTree, Heading, 18, CVRUI::Color::Accent, true), 6.f);
		const UCVRCatalogSubsystem* Cat = Catalog();
		if (!Cat) return;
		for (ECVRItemCategory C : Cats)
		{
			for (const FName& Id : Cat->GetItemIds(C, Team))
			{
				const FCVRShopItem* Item = Cat->FindItem(Id);
				if (!Item || Item->Team != Team) continue;
				const FText Price = Item->Price == 0 ? LOCTEXT("Free", "incluido") : CVRUI::Money(Item->Price);
				CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("ItemLine", "• {0}  —  {1}  ·  nivel {2}"),
					Item->DisplayName, Price, Item->RequiredLevel), 15, CVRUI::Color::Text), 2.f);
			}
		}
		CVRUI::Add(V, CVRUI::Spacer(WidgetTree, 10.f), 0.f);
	};
	ListFrom(LOCTEXT("Vehicles", "VEHÍCULOS DISPONIBLES"), { ECVRItemCategory::Vehicle });
	ListFrom(LOCTEXT("Gear", "EQUIPAMIENTO"), { ECVRItemCategory::Weapon, ECVRItemCategory::Tool });

	CVRUI::Add(V, UCVRButton::Make(WidgetTree, bPolice ? LOCTEXT("JoinP", "UNIRSE A LA POLICÍA") : LOCTEXT("JoinR", "UNIRSE A LOS LADRONES"),
		[this, Team]()
		{
			ACVRPlayerController* PC = CVRPC();
			if (!PC) return;
			if (UCVRSessionSubsystem* S = GetGameInstance()->GetSubsystem<UCVRSessionSubsystem>()) S->SetPreferredTeam(Team);
			PC->Server_SelectTeam(Team);
			// En el menú no hay personaje que aparezca: se vuelve al menú directamente.
			if (PC->IsMenuWorld()) PC->CloseScreen();
		}, Col * 0.7f, 22), 0.f);

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->AddChild(V);
	return CVRUI::Panel(WidgetTree, Scroll, CVRUI::Color::Panel, 24.f);
}

#undef LOCTEXT_NAMESPACE
