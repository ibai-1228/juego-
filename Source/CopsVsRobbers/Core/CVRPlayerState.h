#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Core/CVRTypes.h"
#include "Rules/CVRProgressionRules.h"
#include "CVRPlayerState.generated.h"

class UCVREconomySubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCVROnTeamChanged, ECVRTeam, NewTeam);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCVROnEconomyChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCVROnWantedChanged, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCVROnLevelUp, int32, NewLevel, int32, XPGained);

/** Estadísticas persistentes (menú ESTADÍSTICAS). */
USTRUCT(BlueprintType)
struct FCVRPlayerStats
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Arrests = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 ArrestAssists = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 TimesArrested = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 HeistsCompleted = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 PursuitsEscaped = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int32 Revives = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int64 TotalStolen = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int64 TotalLaundered = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) int64 TotalBounties = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly) float PursuitSeconds = 0.f;
};

/** Perfil persistente (lo que se guarda entre partidas). */
USTRUCT(BlueprintType)
struct FCVRProfile
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) int32 Version = 1;
	UPROPERTY(SaveGame) int64 Bank = 1000;     // dinero inicial
	UPROPERTY(SaveGame) int64 XP = 0;
	UPROPERTY(SaveGame) TArray<FName> OwnedItems;
	UPROPERTY(SaveGame) FCVRPlayerStats Stats;
	UPROPERTY(SaveGame) TArray<FCVRVehicleConfig> Garage;
	UPROPERTY(SaveGame) FName SelectedPoliceVehicle = NAME_None;
	UPROPERTY(SaveGame) FName SelectedRobberVehicle = NAME_None;
	UPROPERTY(SaveGame) TArray<FName> EquippedOutfit;
};

/**
 * Estado del jugador replicado. El dinero es un REFLEJO de UCVREconomySubsystem:
 * aquí no hay forma de modificarlo salvo desde ese subsistema (anti-duplicación).
 */
UCLASS()
class COPSVSROBBERS_API ACVRPlayerState : public APlayerState
{
	GENERATED_BODY()

	friend class UCVREconomySubsystem;

public:
	ACVRPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure) ECVRTeam GetTeam() const { return Team; }
	UFUNCTION(BlueprintPure) int64 GetCarriedCash() const { return CarriedCash; }
	UFUNCTION(BlueprintPure) int64 GetBank() const { return Bank; }
	UFUNCTION(BlueprintPure) int64 GetMatchStolen() const { return MatchStolen; }
	UFUNCTION(BlueprintPure) int64 GetXP() const { return XP; }
	UFUNCTION(BlueprintPure) int32 GetPlayerLevel() const { return CVR::LevelForXP(XP); }
	/** 0..1 hacia el siguiente nivel (barra de XP). */
	UFUNCTION(BlueprintPure) float GetLevelProgress() const;
	UFUNCTION(BlueprintPure) int32 GetWantedLevel() const { return WantedLevel; }
	UFUNCTION(BlueprintPure) const FCVRPlayerStats& GetStats() const { return Stats; }
	UFUNCTION(BlueprintPure) const TArray<FName>& GetOwnedItems() const { return OwnedItems; }
	UFUNCTION(BlueprintPure) bool OwnsItem(FName ItemId) const { return OwnedItems.Contains(ItemId); }
	UFUNCTION(BlueprintPure) const TArray<FCVRVehicleConfig>& GetGarage() const { return Garage; }
	UFUNCTION(BlueprintPure) bool GetVehicleConfig(FName VehicleId, FCVRVehicleConfig& Out) const;
	/** Vehículo elegido para el bando actual (None = el gratuito por defecto). */
	UFUNCTION(BlueprintPure) const TArray<FName>& GetEquippedOutfit() const { return EquippedOutfit; }
	UFUNCTION(BlueprintPure) bool IsOutfitEquipped(FName ItemId) const { return EquippedOutfit.Contains(ItemId); }
	UFUNCTION(BlueprintPure) FName GetSelectedVehicle() const { return Team == ECVRTeam::Police ? SelectedPoliceVehicle : SelectedRobberVehicle; }

	// --- Solo servidor ---
	void SetTeam(ECVRTeam NewTeam);
	void AwardXP(CVR::EXPEvent Event, int64 Magnitude);
	void SetWantedLevel(int32 NewLevel);
	void AddWantedLevel(int32 Delta) { SetWantedLevel(WantedLevel + Delta); }
	void GrantItem(FName ItemId) { OwnedItems.AddUnique(ItemId); }
	/** Crea la entrada del garaje si no existe y la devuelve. */
	FCVRVehicleConfig& MutableVehicleConfig(FName VehicleId);
	void SetSelectedVehicle(FName VehicleId);
	void SetEquippedOutfit(const TArray<FName>& Items);
	FCVRPlayerStats& MutableStats() { return Stats; }

	void ApplyProfile(const FCVRProfile& Profile);
	/** Construye el perfil a guardar; el banco lo aporta el subsistema de economía. */
	FCVRProfile BuildProfile(int64 BankFromEconomy) const;

	/** Servidor: último instante en que un policía vio a este ladrón. */
	float LastSeenByPoliceTime = -1000.f;
	/** Servidor: máximo de estrellas alcanzado en la persecución actual (XP al escapar). */
	int32 PeakWantedLevel = 0;

	UPROPERTY(BlueprintAssignable) FCVROnTeamChanged OnTeamChanged;
	UPROPERTY(BlueprintAssignable) FCVROnEconomyChanged OnEconomyChanged;
	UPROPERTY(BlueprintAssignable) FCVROnWantedChanged OnWantedChanged;
	UPROPERTY(BlueprintAssignable) FCVROnLevelUp OnLevelUp;

	static constexpr int32 MaxWantedLevel = 5;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Team) ECVRTeam Team = ECVRTeam::None;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) int64 CarriedCash = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) int64 Bank = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) int64 MatchStolen = 0;
	UPROPERTY(ReplicatedUsing = OnRep_XP) int64 XP = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Wanted) int32 WantedLevel = 0;
	UPROPERTY(Replicated) FCVRPlayerStats Stats;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) TArray<FName> OwnedItems;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) TArray<FCVRVehicleConfig> Garage;
	/** Visible para todos: los demás jugadores ven tu ropa. */
	UPROPERTY(ReplicatedUsing = OnRep_Outfit) TArray<FName> EquippedOutfit;
	UFUNCTION() void OnRep_Outfit();
	UPROPERTY(ReplicatedUsing = OnRep_Economy) FName SelectedPoliceVehicle = NAME_None;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) FName SelectedRobberVehicle = NAME_None;

	UFUNCTION() void OnRep_Team();
	UFUNCTION() void OnRep_Economy();
	UFUNCTION() void OnRep_XP(int64 OldXP);
	UFUNCTION() void OnRep_Wanted();

private:
	// Solo UCVREconomySubsystem (friend) llama a estos.
	void SetBalancesFromEconomy(int64 InCarried, int64 InBank, int64 InMatchStolen);
	void AddXPRaw(int32 Amount);
	void RecordArrestStats(int64 Earned) { ++Stats.Arrests; Stats.TotalBounties += Earned; }
	void RecordAssistStats(int64 Earned) { ++Stats.ArrestAssists; Stats.TotalBounties += Earned; }
};
