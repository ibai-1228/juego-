#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Core/CVRTypes.h"
#include "CVRPlayerState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCVROnTeamChanged, ECVRTeam, NewTeam);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCVROnEconomyChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCVROnWantedChanged, int32, NewLevel);

/**
 * Estado persistente del jugador: equipo, dinero, nivel de búsqueda y progresión.
 * Economía: el dinero robado es "CarriedCash" (se pierde al ser arrestado) hasta
 * depositarlo en un piso franco, donde pasa a "Bank" (permanente, se guarda).
 */
UCLASS()
class COPSVSROBBERS_API ACVRPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ACVRPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UFUNCTION(BlueprintPure) ECVRTeam GetTeam() const { return Team; }
	UFUNCTION(BlueprintPure) int32 GetCarriedCash() const { return CarriedCash; }
	UFUNCTION(BlueprintPure) int32 GetBank() const { return Bank; }
	UFUNCTION(BlueprintPure) int32 GetXP() const { return XP; }
	UFUNCTION(BlueprintPure) int32 GetPlayerLevel() const;
	UFUNCTION(BlueprintPure) int32 GetWantedLevel() const { return WantedLevel; }
	UFUNCTION(BlueprintPure) int32 GetArrests() const { return Arrests; }
	UFUNCTION(BlueprintPure) const TArray<FName>& GetOwnedItems() const { return OwnedItems; }
	UFUNCTION(BlueprintPure) bool OwnsItem(FName ItemId) const { return OwnedItems.Contains(ItemId); }

	// --- Solo servidor ---
	void SetTeam(ECVRTeam NewTeam);
	void AddCarriedCash(int32 Amount);
	/** Vacía el dinero encima y lo devuelve (arresto / muerte). */
	int32 TakeCarriedCash();
	/** Mueve CarriedCash al banco. Devuelve la cantidad depositada. */
	int32 DepositCarriedCash();
	void AddBank(int32 Amount);
	bool SpendBank(int32 Amount);
	void AddXP(int32 Amount);
	void SetWantedLevel(int32 NewLevel);
	void AddWantedLevel(int32 Delta) { SetWantedLevel(WantedLevel + Delta); }
	void AddArrest() { ++Arrests; }
	void GrantItem(FName ItemId) { OwnedItems.AddUnique(ItemId); }

	void LoadFromSave(int32 InBank, int32 InXP, const TArray<FName>& InItems);

	/** Último instante (servidor) en que un policía tuvo línea de visión con este ladrón. */
	float LastSeenByPoliceTime = -1000.f;

	UPROPERTY(BlueprintAssignable) FCVROnTeamChanged OnTeamChanged;
	UPROPERTY(BlueprintAssignable) FCVROnEconomyChanged OnEconomyChanged;
	UPROPERTY(BlueprintAssignable) FCVROnWantedChanged OnWantedChanged;

	static constexpr int32 MaxWantedLevel = 5;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Team) ECVRTeam Team = ECVRTeam::None;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) int32 CarriedCash = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) int32 Bank = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Economy) int32 XP = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Wanted) int32 WantedLevel = 0;
	UPROPERTY(Replicated) int32 Arrests = 0;
	UPROPERTY(Replicated) TArray<FName> OwnedItems;

	UFUNCTION() void OnRep_Team();
	UFUNCTION() void OnRep_Economy();
	UFUNCTION() void OnRep_Wanted();
};
