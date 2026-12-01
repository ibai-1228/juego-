#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "Core/CVRPlayerState.h"
#include "Rules/CVRProgressionRules.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#define LOCTEXT_NAMESPACE "CVRStats"

FText UCVRStatsWidget::GetTitle() const
{
	return LOCTEXT("Title", "ESTADÍSTICAS");
}

void UCVRStatsWidget::Populate(UVerticalBox* InBody)
{
	const ACVRPlayerState* PS = CVRPS();
	if (!PS) return;
	const FCVRPlayerStats& S = PS->GetStats();

	// Nivel y progreso
	const int32 Level = PS->GetPlayerLevel();
	CVRUI::Add(InBody, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Level", "Nivel {0}   ·   {1} XP"), Level, FText::AsNumber(PS->GetXP())), 26, CVRUI::Color::Text, true), 6.f);
	USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
	BarBox->SetWidthOverride(600.f);
	BarBox->SetHeightOverride(14.f);
	BarBox->SetContent(CVRUI::Bar(WidgetTree, PS->GetLevelProgress()));
	CVRUI::Add(InBody, BarBox, 4.f);
	if (Level < CVR::MaxLevel)
	{
		CVRUI::Add(InBody, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Next", "Siguiente nivel a {0} XP"), FText::AsNumber(CVR::XPForLevel(Level + 1))), 15, CVRUI::Color::TextDim), 24.f);
	}

	auto Section = [&](const FText& Title, const FLinearColor& Col, const TArray<TPair<FText, FText>>& Rows)
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
		CVRUI::Add(V, CVRUI::Text(WidgetTree, Title, 22, Col, true), 10.f);
		for (const TPair<FText, FText>& R : Rows)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
			CVRUI::Add(H, CVRUI::Text(WidgetTree, R.Key, 17, CVRUI::Color::TextDim), 12.f, true);
			CVRUI::Add(H, CVRUI::Text(WidgetTree, R.Value, 17, CVRUI::Color::Text, true), 0.f);
			CVRUI::Add(V, H, 6.f);
		}
		return CVRUI::Panel(WidgetTree, V, CVRUI::Color::Panel, 24.f);
	};
	auto N = [](int64 V) { return FText::AsNumber(V); };

	UHorizontalBox* Cols = WidgetTree->ConstructWidget<UHorizontalBox>();
	CVRUI::Add(Cols, Section(LOCTEXT("Police", "COMO POLICÍA"), CVRUI::Color::Police, {
		{ LOCTEXT("Arrests", "Detenciones"), N(S.Arrests) },
		{ LOCTEXT("Assists", "Asistencias en detenciones"), N(S.ArrestAssists) },
		{ LOCTEXT("Bounties", "Recompensas cobradas"), CVRUI::Money(S.TotalBounties) },
		{ LOCTEXT("Pursuit", "Tiempo en persecuciones"), FText::Format(LOCTEXT("Min", "{0} min"), FMath::FloorToInt(S.PursuitSeconds / 60.f)) },
		{ LOCTEXT("Revives", "Compañeros reanimados"), N(S.Revives) },
	}), 24.f, true);
	CVRUI::Add(Cols, Section(LOCTEXT("Robbers", "COMO LADRÓN"), CVRUI::Color::Robbers, {
		{ LOCTEXT("Heists", "Atracos completados"), N(S.HeistsCompleted) },
		{ LOCTEXT("Stolen", "Dinero robado"), CVRUI::Money(S.TotalStolen) },
		{ LOCTEXT("Laundered", "Dinero blanqueado"), CVRUI::Money(S.TotalLaundered) },
		{ LOCTEXT("Escapes", "Persecuciones evitadas"), N(S.PursuitsEscaped) },
		{ LOCTEXT("Arrested", "Veces detenido"), N(S.TimesArrested) },
	}), 0.f, true);
	CVRUI::Add(InBody, Cols, 0.f);
}

#undef LOCTEXT_NAMESPACE
