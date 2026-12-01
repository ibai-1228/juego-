#include "Catalog/CVRCatalogSubsystem.h"
#include "CopsVsRobbers.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

static_assert(int32(ECVRVehicleUpgradeSlot::Engine) - 1 == int32(CVR::EVehicleSlot::Engine)
	&& int32(ECVRVehicleUpgradeSlot::Armor) - 1 == int32(CVR::EVehicleSlot::Armor),
	"ECVRVehicleUpgradeSlot debe seguir el orden de CVR::EVehicleSlot");

UCVRCatalogSubsystem* UCVRCatalogSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UCVRCatalogSubsystem>() : nullptr;
}

void UCVRCatalogSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ShopTable = Cast<UDataTable>(ShopTablePath.TryLoad());
	if (!ShopTable)
	{
		UE_LOG(LogCVR, Error, TEXT("No se pudo cargar el catálogo %s (ejecuta Scripts/setup_sandbox.py)"), *ShopTablePath.ToString());
	}
}

const FCVRShopItem* UCVRCatalogSubsystem::FindItem(FName ItemId) const
{
	return ShopTable && !ItemId.IsNone() ? ShopTable->FindRow<FCVRShopItem>(ItemId, TEXT("Catalog"), false) : nullptr;
}

bool UCVRCatalogSubsystem::GetItem(FName ItemId, FCVRShopItem& OutItem) const
{
	if (const FCVRShopItem* I = FindItem(ItemId)) { OutItem = *I; return true; }
	return false;
}

TArray<FName> UCVRCatalogSubsystem::GetItemIds(ECVRItemCategory Category, ECVRTeam Team) const
{
	TArray<FName> Out;
	if (!ShopTable) return Out;
	for (const FName& Row : ShopTable->GetRowNames())
	{
		const FCVRShopItem* I = FindItem(Row);
		if (I && I->Category == Category && (I->Team == ECVRTeam::None || Team == ECVRTeam::None || I->Team == Team)) Out.Add(Row);
	}
	return Out;
}

float UCVRCatalogSubsystem::Stat(const FCVRShopItem& Item, FName Key, float Default)
{
	const float* V = Item.Stats.Find(Key);
	return V ? *V : Default;
}

bool UCVRCatalogSubsystem::GetVehicleBaseStats(FName VehicleId, CVR::FVehicleBaseStats& Out) const
{
	const FCVRShopItem* I = FindItem(VehicleId);
	if (!I || I->Category != ECVRItemCategory::Vehicle) return false;
	const CVR::FVehicleBaseStats D;
	Out.TorqueNm = Stat(*I, "TorqueNm", float(D.TorqueNm));
	Out.TopSpeedKmh = Stat(*I, "TopSpeedKmh", float(D.TopSpeedKmh));
	Out.MassKg = Stat(*I, "MassKg", float(D.MassKg));
	Out.BrakeTorque = Stat(*I, "BrakeTorque", float(D.BrakeTorque));
	Out.TireGrip = Stat(*I, "TireGrip", float(D.TireGrip));
	Out.DragCoefficient = Stat(*I, "DragCoefficient", float(D.DragCoefficient));
	Out.Durability = Stat(*I, "Durability", float(D.Durability));
	Out.Stability = Stat(*I, "Stability", float(D.Stability));
	return true;
}

CVR::FVehicleUpgrades UCVRCatalogSubsystem::ToUpgrades(const FCVRVehicleConfig& Config)
{
	CVR::FVehicleUpgrades U;
	for (int32 i = 0; i < CVR::NumVehicleSlots; ++i)
	{
		U.Set(static_cast<CVR::EVehicleSlot>(i), Config.UpgradeLevels.IsValidIndex(i) ? Config.UpgradeLevels[i] : 0);
	}
	return U;
}

FCVRVehicleRatings UCVRCatalogSubsystem::GetVehicleRatings(const FCVRVehicleConfig& Config) const
{
	FCVRVehicleRatings Out;
	CVR::FVehicleBaseStats Base;
	if (!GetVehicleBaseStats(Config.VehicleId, Base)) return Out;
	const CVR::FVehicleTuning T = CVR::ComputeTuning(Base, ToUpgrades(Config));
	const CVR::FVehicleRatings R = CVR::ComputeRatings(T);
	Out.Speed = R.Speed; Out.Acceleration = R.Acceleration; Out.Handling = R.Handling;
	Out.Braking = R.Braking; Out.Durability = R.Durability;
	Out.TopSpeedKmh = float(T.TopSpeedKmh);
	return Out;
}

int64 UCVRCatalogSubsystem::GetUpgradePrice(FName VehicleId, ECVRVehicleUpgradeSlot Slot, int32 NextLevel) const
{
	const FCVRShopItem* I = FindItem(VehicleId);
	if (!I || Slot == ECVRVehicleUpgradeSlot::None) return -1;
	return CVR::UpgradePrice(I->Price, static_cast<CVR::EVehicleSlot>(int32(Slot) - 1), NextLevel);
}
