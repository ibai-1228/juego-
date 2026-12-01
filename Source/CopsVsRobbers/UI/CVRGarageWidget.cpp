#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "UI/CVRPreviewStage.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Core/CVRPlayerState.h"
#include "Rules/CVRVehicleTuning.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/TextureRenderTarget2D.h"

#define LOCTEXT_NAMESPACE "CVRGarage"

void UCVRGarageWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Stage = ACVRPreviewStage::SpawnFor(GetWorld());
	Refresh();
}

void UCVRGarageWidget::NativeDestruct()
{
	if (Stage) Stage->Destroy();
	Stage = nullptr;
	Super::NativeDestruct();
}

FText UCVRGarageWidget::GetTitle() const
{
	return LOCTEXT("Title", "GARAJE");
}

static FText SlotName(ECVRVehicleUpgradeSlot S)
{
	switch (S)
	{
	case ECVRVehicleUpgradeSlot::Engine:       return LOCTEXT("Engine", "Motor");
	case ECVRVehicleUpgradeSlot::Acceleration: return LOCTEXT("Accel", "Aceleración");
	case ECVRVehicleUpgradeSlot::TopSpeed:     return LOCTEXT("Top", "Velocidad punta");
	case ECVRVehicleUpgradeSlot::Brakes:       return LOCTEXT("Brakes", "Frenos");
	case ECVRVehicleUpgradeSlot::Tires:        return LOCTEXT("Tires", "Neumáticos");
	case ECVRVehicleUpgradeSlot::Suspension:   return LOCTEXT("Susp", "Suspensión");
	case ECVRVehicleUpgradeSlot::Armor:        return LOCTEXT("Armor", "Blindaje");
	default:                                   return FText::GetEmpty();
	}
}

void UCVRGarageWidget::Populate(UVerticalBox* InBody)
{
	const UCVRCatalogSubsystem* Cat = Catalog();
	ACVRPlayerState* PS = CVRPS();
	ACVRPlayerController* PC = CVRPC();
	if (!Cat || !PS || !PC) return;

	// Vehículos propios del bando actual
	TArray<FName> Mine;
	for (const FName& Id : Cat->GetItemIds(ECVRItemCategory::Vehicle, MyTeam()))
	{
		if (PS->OwnsItem(Id)) Mine.Add(Id);
	}
	if (Mine.Num() == 0)
	{
		CVRUI::Add(InBody, CVRUI::Text(WidgetTree, LOCTEXT("None", "Todavía no tienes vehículos de este bando. Cómpralos en la Tienda."), 18, CVRUI::Color::TextDim), 0.f);
		return;
	}
	if (!Mine.Contains(SelectedVehicle)) SelectedVehicle = Mine.Contains(PS->GetSelectedVehicle()) ? PS->GetSelectedVehicle() : Mine[0];

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	CVRUI::Add(InBody, Columns, 0.f, true);

	// 1) Lista
	UVerticalBox* List = WidgetTree->ConstructWidget<UVerticalBox>();
	for (const FName& Id : Mine)
	{
		const FCVRShopItem* Item = Cat->FindItem(Id);
		const bool bInUse = PS->GetSelectedVehicle() == Id;
		CVRUI::Add(List, UCVRButton::Make(WidgetTree,
			bInUse ? FText::Format(LOCTEXT("InUse", "{0}  (en uso)"), Item->DisplayName) : Item->DisplayName,
			[this, Id]() { SelectedVehicle = Id; Refresh(); },
			Id == SelectedVehicle ? CVRUI::Color::Accent * 0.6f : CVRUI::Color::PanelLight, 17), 8.f);
	}
	USizeBox* ListBox = WidgetTree->ConstructWidget<USizeBox>();
	ListBox->SetWidthOverride(300.f);
	ListBox->SetContent(List);
	CVRUI::Add(Columns, ListBox, 16.f);

	FCVRVehicleConfig Config;
	if (!PS->GetVehicleConfig(SelectedVehicle, Config)) Config.VehicleId = SelectedVehicle;
	const FCVRShopItem* Vehicle = Cat->FindItem(SelectedVehicle);
	const FCVRShopItem* Paint = Cat->FindItem(Config.Paint);
	const FCVRShopItem* Rims = Cat->FindItem(Config.Rims);

	// 2) Vista previa + valoraciones
	UVerticalBox* Mid = WidgetTree->ConstructWidget<UVerticalBox>();
	if (Stage && Stage->ShowItem(Vehicle))
	{
		Stage->SetPaint(Paint ? &Paint->Color : nullptr, Rims ? &Rims->Color : nullptr);
		UImage* Img = WidgetTree->ConstructWidget<UImage>();
		Img->SetBrushResourceObject(Stage->GetRenderTarget());
		USizeBox* ImgBox = WidgetTree->ConstructWidget<USizeBox>();
		ImgBox->SetWidthOverride(560.f);
		ImgBox->SetHeightOverride(315.f);
		ImgBox->SetContent(Img);
		CVRUI::Add(Mid, ImgBox, 12.f);
	}
	CVRUI::Add(Mid, CVRUI::Text(WidgetTree, Vehicle->DisplayName, 28, CVRUI::Color::Text, true), 8.f);
	const FCVRVehicleRatings R = Cat->GetVehicleRatings(Config);
	auto RatingRow = [&](const FText& Name, int32 Value)
	{
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* L = WidgetTree->ConstructWidget<USizeBox>();
		L->SetWidthOverride(150.f);
		L->SetContent(CVRUI::Text(WidgetTree, Name, 15, CVRUI::Color::Text));
		CVRUI::Add(H, L, 8.f);
		CVRUI::Add(H, CVRUI::Bar(WidgetTree, Value / 100.f), 8.f, true);
		CVRUI::Add(H, CVRUI::Text(WidgetTree, FText::AsNumber(Value), 15, CVRUI::Color::TextDim), 0.f);
		CVRUI::Add(Mid, H, 4.f);
	};
	RatingRow(LOCTEXT("RSpd", "Velocidad"), R.Speed);
	RatingRow(LOCTEXT("RAcc", "Aceleración"), R.Acceleration);
	RatingRow(LOCTEXT("RHan", "Manejo"), R.Handling);
	RatingRow(LOCTEXT("RBrk", "Frenada"), R.Braking);
	RatingRow(LOCTEXT("RDur", "Resistencia"), R.Durability);
	CVRUI::Add(Mid, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("TopSpeed", "Velocidad punta: {0} km/h"), FMath::RoundToInt(R.TopSpeedKmh)), 15, CVRUI::Color::TextDim), 12.f);
	if (PS->GetSelectedVehicle() != SelectedVehicle)
	{
		const FName Id = SelectedVehicle;
		CVRUI::Add(Mid, UCVRButton::Make(WidgetTree, LOCTEXT("Use", "USAR ESTE VEHÍCULO"), [PC, Id]() { PC->Server_SelectVehicle(Id); }, CVRUI::Color::Good * 0.6f), 0.f);
	}
	CVRUI::Add(Columns, CVRUI::Panel(WidgetTree, Mid), 16.f);

	// 3) Mejoras y estética
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>();
	CVRUI::Add(Right, CVRUI::Text(WidgetTree, LOCTEXT("Upgrades", "MEJORAS"), 20, CVRUI::Color::Accent, true), 8.f);
	for (int32 s = int32(ECVRVehicleUpgradeSlot::Engine); s <= int32(ECVRVehicleUpgradeSlot::Armor); ++s)
	{
		const ECVRVehicleUpgradeSlot SlotType = static_cast<ECVRVehicleUpgradeSlot>(s);
		const int32 Level = Config.GetLevel(SlotType);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* NameBox = WidgetTree->ConstructWidget<USizeBox>();
		NameBox->SetWidthOverride(170.f);
		NameBox->SetContent(CVRUI::Text(WidgetTree, SlotName(SlotType), 16, CVRUI::Color::Text, true));
		CVRUI::Add(Row, NameBox, 8.f);
		FString Dots;
		for (int32 l = 1; l <= CVR::MaxUpgradeLevel; ++l) Dots += l <= Level ? TEXT("■ ") : TEXT("□ ");
		CVRUI::Add(Row, CVRUI::Text(WidgetTree, FText::FromString(Dots), 18, CVRUI::Color::Accent), 12.f);

		if (Level >= CVR::MaxUpgradeLevel)
		{
			CVRUI::Add(Row, CVRUI::Text(WidgetTree, LOCTEXT("Max", "Máximo"), 15, CVRUI::Color::Good), 0.f);
		}
		else
		{
			const int32 Next = Level + 1;
			const int64 Price = Cat->GetUpgradePrice(SelectedVehicle, SlotType, Next);
			const int32 ReqLevel = UCVRCatalogSubsystem::GetUpgradeRequiredLevel(Next);
			if (PS->GetPlayerLevel() < ReqLevel)
			{
				CVRUI::Add(Row, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("NeedLvl", "Nivel {0} requerido"), ReqLevel), 15, CVRUI::Color::Bad), 0.f);
			}
			else
			{
				const FName Id = SelectedVehicle;
				const bool bAfford = PS->GetBank() >= Price;
				CVRUI::Add(Row, UCVRButton::Make(WidgetTree, FText::Format(LOCTEXT("Buy", "MEJORAR  {0}"), CVRUI::Money(Price)),
					[PC, Id, SlotType]() { PC->Server_UpgradeVehicle(Id, SlotType); },
					bAfford ? CVRUI::Color::PanelLight : CVRUI::Color::Bad * 0.35f, 15), 0.f);
			}
		}
		CVRUI::Add(Right, Row, 6.f);
	}

	CVRUI::Add(Right, CVRUI::Spacer(WidgetTree, 12.f), 0.f);
	CVRUI::Add(Right, CVRUI::Text(WidgetTree, LOCTEXT("Style", "ESTÉTICA (artículos comprados)"), 20, CVRUI::Color::Accent, true), 8.f);
	bool bAnyCosmetic = false;
	for (ECVRItemCategory C : { ECVRItemCategory::VehiclePaint, ECVRItemCategory::VehicleWheels, ECVRItemCategory::VehicleCosmetic })
	{
		for (const FName& ItemId : Cat->GetItemIds(C, MyTeam()))
		{
			if (!PS->OwnsItem(ItemId)) continue;
			bAnyCosmetic = true;
			const FCVRShopItem* Item = Cat->FindItem(ItemId);
			const bool bEquipped = Config.Paint == ItemId || Config.Rims == ItemId || Config.Cosmetics.Contains(ItemId);
			const FName Id = SelectedVehicle;
			CVRUI::Add(Right, UCVRButton::Make(WidgetTree,
				bEquipped ? FText::Format(LOCTEXT("Equipped", "✔ {0}"), Item->DisplayName) : Item->DisplayName,
				[PC, Id, ItemId]() { PC->Server_EquipVehicleItem(Id, ItemId); },
				bEquipped ? CVRUI::Color::Good * 0.45f : CVRUI::Color::PanelLight, 15), 6.f);
		}
	}
	if (!bAnyCosmetic)
	{
		CVRUI::Add(Right, CVRUI::Text(WidgetTree, LOCTEXT("NoStyle", "Compra pinturas, llantas y accesorios en la Tienda."), 15, CVRUI::Color::TextDim), 0.f);
	}
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->AddChild(Right);
	CVRUI::Add(Columns, CVRUI::Panel(WidgetTree, Scroll), 0.f, true);
}

#undef LOCTEXT_NAMESPACE
