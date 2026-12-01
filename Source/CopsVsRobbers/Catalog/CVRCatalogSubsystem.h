#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/CVRTypes.h"
#include "Rules/CVRVehicleTuning.h"
#include "CVRCatalogSubsystem.generated.h"

class UDataTable;

/**
 * Acceso al catálogo (DT_Shop) desde servidor y clientes. Una sola fuente de datos para
 * la tienda, el garaje, las armas compradas y las características de cada vehículo.
 */
UCLASS(Config = Game)
class COPSVSROBBERS_API UCVRCatalogSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Acceso desde cualquier objeto con mundo (actores, componentes, GameMode). */
	static UCVRCatalogSubsystem* Get(const UObject* WorldContext);

	const FCVRShopItem* FindItem(FName ItemId) const;
	UFUNCTION(BlueprintCallable, Category = "Catalogo") bool GetItem(FName ItemId, FCVRShopItem& OutItem) const;
	UFUNCTION(BlueprintCallable, Category = "Catalogo") TArray<FName> GetItemIds(ECVRItemCategory Category, ECVRTeam Team) const;

	/** Valores de fábrica de un modelo (columna Stats de DT_Shop). */
	bool GetVehicleBaseStats(FName VehicleId, CVR::FVehicleBaseStats& Out) const;
	static CVR::FVehicleUpgrades ToUpgrades(const FCVRVehicleConfig& Config);

	UFUNCTION(BlueprintCallable, Category = "Catalogo|Vehiculos")
	FCVRVehicleRatings GetVehicleRatings(const FCVRVehicleConfig& Config) const;

	/** -1 si el nivel no es válido. */
	UFUNCTION(BlueprintCallable, Category = "Catalogo|Vehiculos")
	int64 GetUpgradePrice(FName VehicleId, ECVRVehicleUpgradeSlot Slot, int32 NextLevel) const;

	UFUNCTION(BlueprintPure, Category = "Catalogo|Vehiculos")
	static int32 GetUpgradeRequiredLevel(int32 NextLevel) { return CVR::UpgradeRequiredPlayerLevel(NextLevel); }

	static float Stat(const FCVRShopItem& Item, FName Key, float Default);

private:
	UPROPERTY(Config) FSoftObjectPath ShopTablePath = FSoftObjectPath(TEXT("/Game/Data/DT_Shop.DT_Shop"));
	UPROPERTY() TObjectPtr<UDataTable> ShopTable;
};
