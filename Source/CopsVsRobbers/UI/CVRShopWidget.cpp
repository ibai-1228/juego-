#include "UI/CVRScreens.h"
#include "UI/CVRUIKit.h"
#include "UI/CVRPreviewStage.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRPlayerState.h"
#include "Rules/CVRProgressionRules.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/TextureRenderTarget2D.h"

#define LOCTEXT_NAMESPACE "CVRShop"

void UCVRShopWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Stage = ACVRPreviewStage::SpawnFor(GetWorld());
	Refresh();
}

void UCVRShopWidget::NativeDestruct()
{
	if (Stage) Stage->Destroy();
	Stage = nullptr;
	Super::NativeDestruct();
}

FText UCVRShopWidget::GetTitle() const
{
	return IsCustomization() ? LOCTEXT("TitleC", "PERSONALIZACIÓN") : LOCTEXT("Title", "TIENDA");
}

TArray<UCVRShopWidget::FGroup> UCVRShopWidget::Groups() const
{
	using C = ECVRItemCategory;
	if (IsCustomization())
	{
		return {
			{ LOCTEXT("Outfit", "Ropa y uniformes"), { C::Uniform, C::Clothing } },
			{ LOCTEXT("Masks", "Máscaras"), { C::Mask } },
			{ LOCTEXT("Acc", "Accesorios y mochilas"), { C::Accessory, C::Backpack } },
			{ LOCTEXT("Look", "Apariencia"), { C::Appearance } },
			{ LOCTEXT("Vests", "Chalecos"), { C::Vest } },
		};
	}
	return {
		{ LOCTEXT("Vehicles", "Vehículos"), { C::Vehicle } },
		{ LOCTEXT("VehStyle", "Estética de vehículos"), { C::VehiclePaint, C::VehicleWheels, C::VehicleCosmetic } },
		{ LOCTEXT("Weapons", "Armas"), { C::Weapon, C::WeaponSkin, C::WeaponUpgrade } },
		{ LOCTEXT("Gear", "Equipamiento"), { C::Tool, C::Vest } },
	};
}

static CVR::ETeamReq ToReq(ECVRTeam T)
{
	return T == ECVRTeam::Police ? CVR::ETeamReq::Police : T == ECVRTeam::Robbers ? CVR::ETeamReq::Robbers : CVR::ETeamReq::Any;
}

void UCVRShopWidget::Populate(UVerticalBox* InBody)
{
	const UCVRCatalogSubsystem* Cat = Catalog();
	const ACVRPlayerState* PS = CVRPS();
	if (!Cat || !PS) return;

	const TArray<FGroup> AllGroups = Groups();
	GroupIndex = FMath::Clamp(GroupIndex, 0, AllGroups.Num() - 1);

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	CVRUI::Add(InBody, Columns, 0.f, true);

	// 1) Categorías
	UVerticalBox* Tabs = WidgetTree->ConstructWidget<UVerticalBox>();
	for (int32 i = 0; i < AllGroups.Num(); ++i)
	{
		CVRUI::Add(Tabs, UCVRButton::Make(WidgetTree, AllGroups[i].Name, [this, i]() { GroupIndex = i; SelectedItem = NAME_None; Refresh(); },
			i == GroupIndex ? CVRUI::Color::Accent * 0.7f : CVRUI::Color::PanelLight, 17), 8.f);
	}
	USizeBox* TabsBox = WidgetTree->ConstructWidget<USizeBox>();
	TabsBox->SetWidthOverride(260.f);
	TabsBox->SetContent(Tabs);
	CVRUI::Add(Columns, TabsBox, 16.f);

	// 2) Artículos de la categoría disponibles para el bando
	TArray<FName> Ids;
	for (ECVRItemCategory C : AllGroups[GroupIndex].Categories) Ids.Append(Cat->GetItemIds(C, MyTeam()));
	if (SelectedItem.IsNone() && Ids.Num() > 0) SelectedItem = Ids[0];

	UScrollBox* List = WidgetTree->ConstructWidget<UScrollBox>();
	if (Ids.Num() == 0)
	{
		List->AddChild(CVRUI::Text(WidgetTree, LOCTEXT("Empty", "No hay artículos en esta categoría para tu bando."), 16, CVRUI::Color::TextDim));
	}
	for (const FName& Id : Ids)
	{
		const FCVRShopItem* Item = Cat->FindItem(Id);
		const bool bOwned = PS->OwnsItem(Id);
		const FText Label = FText::Format(LOCTEXT("Row", "{0}   {1}"), Item->DisplayName,
			bOwned ? LOCTEXT("Owned", "✔") : (Item->Price == 0 ? LOCTEXT("Free", "GRATIS") : CVRUI::Money(Item->Price)));
		UCVRButton* B = UCVRButton::Make(WidgetTree, Label, [this, Id]() { SelectedItem = Id; Refresh(); },
			Id == SelectedItem ? CVRUI::Color::Accent * 0.55f : CVRUI::Color::PanelLight, 16);
		List->AddChild(B);
		List->AddChild(CVRUI::Spacer(WidgetTree, 6.f));
	}
	USizeBox* ListBox = WidgetTree->ConstructWidget<USizeBox>();
	ListBox->SetWidthOverride(420.f);
	ListBox->SetContent(List);
	CVRUI::Add(Columns, ListBox, 16.f);

	// 3) Detalle con vista previa
	CVRUI::Add(Columns, BuildDetails(SelectedItem), 0.f, true);
}

UWidget* UCVRShopWidget::BuildDetails(FName ItemId)
{
	const UCVRCatalogSubsystem* Cat = Catalog();
	ACVRPlayerState* PS = CVRPS();
	const FCVRShopItem* Item = Cat ? Cat->FindItem(ItemId) : nullptr;
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	if (!Item || !PS) return CVRUI::Panel(WidgetTree, V);

	// Vista previa 3D
	if (Stage && Stage->ShowItem(Item))
	{
		if (Item->Category == ECVRItemCategory::VehiclePaint) Stage->SetPaint(&Item->Color, nullptr);
		UImage* Img = WidgetTree->ConstructWidget<UImage>();
		Img->SetBrushResourceObject(Stage->GetRenderTarget());
		USizeBox* ImgBox = WidgetTree->ConstructWidget<USizeBox>();
		ImgBox->SetWidthOverride(640.f);
		ImgBox->SetHeightOverride(360.f);
		ImgBox->SetContent(Img);
		CVRUI::Add(V, ImgBox, 12.f);
	}
	else if (Item->Category == ECVRItemCategory::VehiclePaint || Item->Category == ECVRItemCategory::VehicleWheels)
	{
		// Pinturas y llantas: muestra del color.
		UImage* Swatch = WidgetTree->ConstructWidget<UImage>();
		Swatch->SetColorAndOpacity(Item->Color);
		USizeBox* SwatchBox = WidgetTree->ConstructWidget<USizeBox>();
		SwatchBox->SetWidthOverride(640.f);
		SwatchBox->SetHeightOverride(120.f);
		SwatchBox->SetContent(Swatch);
		CVRUI::Add(V, SwatchBox, 12.f);
	}

	CVRUI::Add(V, CVRUI::Text(WidgetTree, Item->DisplayName, 30, CVRUI::Color::Text, true), 4.f);
	CVRUI::Add(V, CVRUI::Text(WidgetTree, Item->Description, 16, CVRUI::Color::TextDim), 12.f);

	// Estadísticas
	if (Item->Category == ECVRItemCategory::Vehicle)
	{
		FCVRVehicleConfig Stock;
		Stock.VehicleId = ItemId;
		const FCVRVehicleRatings R = Cat->GetVehicleRatings(Stock);
		auto RatingRow = [&](const FText& Name, int32 Value)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>();
			USizeBox* L = WidgetTree->ConstructWidget<USizeBox>();
			L->SetWidthOverride(160.f);
			L->SetContent(CVRUI::Text(WidgetTree, Name, 15, CVRUI::Color::Text));
			CVRUI::Add(H, L, 8.f);
			CVRUI::Add(H, CVRUI::Bar(WidgetTree, Value / 100.f), 0.f, true);
			CVRUI::Add(V, H, 4.f);
		};
		RatingRow(LOCTEXT("Spd", "Velocidad"), R.Speed);
		RatingRow(LOCTEXT("Acc", "Aceleración"), R.Acceleration);
		RatingRow(LOCTEXT("Han", "Manejo"), R.Handling);
		RatingRow(LOCTEXT("Brk", "Frenada"), R.Braking);
		RatingRow(LOCTEXT("Dur", "Resistencia"), R.Durability);
		CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Top", "Velocidad punta: {0} km/h  ·  Plazas: {1}"),
			FMath::RoundToInt(R.TopSpeedKmh), FMath::RoundToInt(UCVRCatalogSubsystem::Stat(*Item, "Seats", 4.f))), 15, CVRUI::Color::TextDim), 12.f);
	}
	else
	{
		for (const TPair<FName, float>& S : Item->Stats)
		{
			CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Stat", "{0}: {1}"), FText::FromName(S.Key), FText::AsNumber(S.Value)), 15, CVRUI::Color::Text), 2.f);
		}
		if (Item->Stats.Num() > 0) CVRUI::Add(V, CVRUI::Spacer(WidgetTree, 10.f), 0.f);
	}

	// Requisitos (se comprueban con las mismas reglas que el servidor)
	const FCVRShopItem* Prereq = Cat->FindItem(Item->Prerequisite);
	CVR::FItemRequirements Req;
	Req.Price = Item->Price;
	Req.RequiredLevel = Item->RequiredLevel;
	Req.Team = ToReq(Item->Team);
	Req.bHasPrerequisite = Prereq != nullptr;
	Req.bOwnsPrerequisite = Prereq && PS->OwnsItem(Item->Prerequisite);
	CVR::FBuyerContext Buyer;
	Buyer.Level = PS->GetPlayerLevel();
	Buyer.Team = ToReq(PS->GetTeam());
	Buyer.Bank = PS->GetBank();
	Buyer.bAlreadyOwned = PS->OwnsItem(ItemId);
	const CVR::EPurchaseResult Check = CVR::CheckPurchase(Req, Buyer);

	CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Req", "Nivel requerido: {0} (tienes {1})"), Item->RequiredLevel, Buyer.Level), 15,
		Buyer.Level >= Item->RequiredLevel ? CVRUI::Color::Text : CVRUI::Color::Bad), 2.f);
	if (Prereq)
	{
		CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Pre", "Requiere: {0}"), Prereq->DisplayName), 15,
			Req.bOwnsPrerequisite ? CVRUI::Color::Text : CVRUI::Color::Bad), 2.f);
	}
	CVRUI::Add(V, CVRUI::Text(WidgetTree, FText::Format(LOCTEXT("Price", "Precio: {0}"), Item->Price == 0 ? LOCTEXT("FreeP", "gratis") : CVRUI::Money(Item->Price)), 22, CVRUI::Color::Accent, true), 12.f);

	ACVRPlayerController* PC = CVRPC();
	UHorizontalBox* Actions = WidgetTree->ConstructWidget<UHorizontalBox>();
	if (Check == CVR::EPurchaseResult::Ok)
	{
		CVRUI::Add(Actions, UCVRButton::Make(WidgetTree, LOCTEXT("Buy", "COMPRAR"), [PC, ItemId]() { PC->Server_BuyItem(ItemId); }, CVRUI::Color::Good * 0.6f, 20), 12.f);
	}
	else
	{
		FText Reason;
		switch (Check)
		{
		case CVR::EPurchaseResult::AlreadyOwned:        Reason = LOCTEXT("RO", "Ya lo tienes"); break;
		case CVR::EPurchaseResult::WrongTeam:           Reason = LOCTEXT("RT", "Solo para el otro bando"); break;
		case CVR::EPurchaseResult::LevelTooLow:         Reason = LOCTEXT("RL", "Nivel insuficiente"); break;
		case CVR::EPurchaseResult::MissingPrerequisite: Reason = LOCTEXT("RP", "Falta el artículo previo"); break;
		case CVR::EPurchaseResult::NotEnoughMoney:      Reason = LOCTEXT("RM", "Dinero insuficiente"); break;
		default: break;
		}
		CVRUI::Add(Actions, CVRUI::Text(WidgetTree, Reason, 18, Check == CVR::EPurchaseResult::AlreadyOwned ? CVRUI::Color::Good : CVRUI::Color::Bad, true), 16.f);
	}
	// Equipar (personaje) o ir al garaje (vehículos)
	if (Buyer.bAlreadyOwned && ACVRGameMode::IsCharacterCategory(Item->Category))
	{
		const bool bEquipped = PS->IsOutfitEquipped(ItemId);
		CVRUI::Add(Actions, UCVRButton::Make(WidgetTree, bEquipped ? LOCTEXT("Unequip", "QUITAR") : LOCTEXT("Equip", "EQUIPAR"),
			[PC, ItemId]() { PC->Server_EquipCharacterItem(ItemId); }, CVRUI::Color::PanelLight, 20), 12.f);
	}
	if (Buyer.bAlreadyOwned && (Item->Category == ECVRItemCategory::Vehicle || Item->Category == ECVRItemCategory::VehiclePaint
		|| Item->Category == ECVRItemCategory::VehicleWheels || Item->Category == ECVRItemCategory::VehicleCosmetic))
	{
		CVRUI::Add(Actions, UCVRButton::Make(WidgetTree, LOCTEXT("ToGarage", "IR AL GARAJE"), [PC]() { PC->OpenScreen(ECVRScreen::Garage); }), 12.f);
	}
	CVRUI::Add(V, Actions, 0.f);

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->AddChild(V);
	return CVRUI::Panel(WidgetTree, Scroll, CVRUI::Color::Panel, 24.f);
}

#undef LOCTEXT_NAMESPACE
