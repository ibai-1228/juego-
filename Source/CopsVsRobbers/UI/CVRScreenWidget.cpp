#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Core/CVRPlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#define LOCTEXT_NAMESPACE "CVRScreens"

TSharedRef<SWidget> UCVRScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		// Fondo a pantalla completa → [cabecera] [contenido] [pie]
		UVerticalBox* Frame = WidgetTree->ConstructWidget<UVerticalBox>();

		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
		CVRUI::Add(Header, CVRUI::Text(WidgetTree, GetTitle(), 40, CVRUI::Color::Text, true), 24.f, true);
		HeaderInfo = CVRUI::Text(WidgetTree, FText::GetEmpty(), 18, CVRUI::Color::Accent, true);
		HeaderInfo->SetAutoWrapText(false);
		if (ShowsHeaderMoney()) CVRUI::Add(Header, HeaderInfo, 0.f);
		CVRUI::Add(Frame, Header, 24.f);

		Body = WidgetTree->ConstructWidget<UVerticalBox>();
		CVRUI::Add(Frame, Body, 16.f, true);

		if (ShowsBackButton())
		{
			UHorizontalBox* Footer = WidgetTree->ConstructWidget<UHorizontalBox>();
			CVRUI::Add(Footer, UCVRButton::Make(WidgetTree, LOCTEXT("Back", "← VOLVER  [Esc]"), [this]() { Back(); }), 0.f);
			CVRUI::Add(Frame, Footer, 0.f);
		}

		UBorder* Root = CVRUI::Panel(WidgetTree, Frame, CVRUI::Color::Background, 0.f);
		Root->SetPadding(FMargin(56.f, 40.f));
		WidgetTree->RootWidget = Root;
		Populate(Body);
	}
	return Super::RebuildWidget();
}

void UCVRScreenWidget::Refresh()
{
	if (!Body) return;
	Body->ClearChildren();
	Populate(Body);
}

void UCVRScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
}

void UCVRScreenWidget::NativeDestruct()
{
	if (ACVRPlayerState* PS = CVRPS()) PS->OnEconomyChanged.RemoveDynamic(this, &UCVRScreenWidget::HandleProfileChanged);
	Super::NativeDestruct();
}

void UCVRScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ACVRPlayerState* PS = CVRPS();
	// El PlayerState puede llegar después que el widget en clientes remotos.
	if (PS && !bBoundToPlayerState)
	{
		PS->OnEconomyChanged.AddUniqueDynamic(this, &UCVRScreenWidget::HandleProfileChanged);
		bBoundToPlayerState = true;
		Refresh();
	}
	if (HeaderInfo && PS)
	{
		HeaderInfo->SetText(FText::Format(LOCTEXT("Header", "NIVEL {0}   ·   BANCO {1}"),
			PS->GetPlayerLevel(), CVRUI::Money(PS->GetBank())));
	}
}

FReply UCVRScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::P)
	{
		Back();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UCVRScreenWidget::Back()
{
	if (ACVRPlayerController* PC = CVRPC()) PC->CloseScreen();
}

ACVRPlayerState* UCVRScreenWidget::CVRPS() const
{
	return GetOwningPlayer() ? GetOwningPlayer()->GetPlayerState<ACVRPlayerState>() : nullptr;
}

const UCVRCatalogSubsystem* UCVRScreenWidget::Catalog() const
{
	return UCVRCatalogSubsystem::Get(GetOwningPlayer());
}

ECVRTeam UCVRScreenWidget::MyTeam() const
{
	const ACVRPlayerState* PS = CVRPS();
	return PS ? PS->GetTeam() : ECVRTeam::None;
}

#undef LOCTEXT_NAMESPACE
