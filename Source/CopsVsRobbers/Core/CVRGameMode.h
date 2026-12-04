#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/CVRTypes.h"
#include "CVRGameMode.generated.h"

class ACVRCharacter;
class ACVRPlayerController;
class ACVRPlayerState;
class UCVREconomySubsystem;
class UDataTable;

/**
 * Reglas de la partida (solo servidor). Orquesta los servicios:
 *   UCVREconomySubsystem (dinero)  ·  UCVRProfileSubsystem (guardado)  ·  ACVRGameState (alertas)
 * y conecta: bando ↔ spawn ↔ atracos ↔ estrellas ↔ persecución ↔ arresto ↔ cárcel/hospital ↔ progresión.
 */
UCLASS(Config = Game)
class COPSVSROBBERS_API ACVRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACVRGameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Entradas desde otros sistemas (todas en servidor) ---
	virtual void HandleTeamSelection(ACVRPlayerController* PC, ECVRTeam Team);
	void HandlePurchase(ACVRPlayerController* PC, FName ItemId);
	void HandleVehicleUpgrade(ACVRPlayerController* PC, FName VehicleId, ECVRVehicleUpgradeSlot Slot);
	/** Pintura / llantas / accesorio (los accesorios se ponen y quitan con la misma llamada). */
	void HandleEquipVehicleItem(ACVRPlayerController* PC, FName VehicleId, FName ItemId);
	void HandleSelectVehicle(ACVRPlayerController* PC, FName VehicleId);
	/** Ropa / uniforme / máscara / accesorio / mochila: uno por categoría; repetir lo quita. */
	void HandleEquipCharacterItem(ACVRPlayerController* PC, FName ItemId);
	static bool IsCharacterCategory(ECVRItemCategory C);

	void RaisePoliceAlert(const FText& Description, const FVector& Location, int32 Severity, AActor* Source);
	void ReportGunfire(ACVRCharacter* Shooter, float Radius);
	void ReportDisturbance(const FVector& Location, float Radius, AActor* Source);

	void OnRobberArrested(ACVRCharacter* Robber, ACVRCharacter* Officer);
	void OnPlayerBledOut(ACVRCharacter* Victim);
	/** Detención por una patrulla IA: el botín se pierde (no hay policía jugador que lo cobre). */
	void OnRobberArrestedByNPC(ACVRCharacter* Robber);
	void OnTeammateRevived(ACVRCharacter* Reviver, ACVRCharacter* Revived);
	/** Daño/táser de policía a ladrón: cuenta para asistencias. */
	void OnPoliceHitRobber(ACVRCharacter* Officer, ACVRCharacter* Robber, float Damage, bool bTaser);
	/** Policía dispara a alguien sin estrellas: multa. */
	void OnPoliceShotInnocent(ACVRCharacter* Officer);

	void GrantHeistLoot(ACVRCharacter* Robber, int64 Amount);
	void OnHeistStageCompleted(const TArray<ACVRCharacter*>& Robbers, int32 Difficulty);
	void OnHeistCompleted(const TArray<ACVRCharacter*>& Robbers, const FCVRHeistDefinition& Def);
	/** Devuelve el neto blanqueado. */
	int64 LaunderLoot(ACVRCharacter* Robber, float FeeFraction);

	UFUNCTION(BlueprintPure, Category = "Rules")
	static bool AreEnemies(const AController* A, const AController* B);

	void SaveProfile(ACVRPlayerState* PS) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Classes") TSubclassOf<ACVRCharacter> PoliceCharacterClass;
	UPROPERTY(EditDefaultsOnly, Category = "Classes") TSubclassOf<ACVRCharacter> RobberCharacterClass;

	UPROPERTY(EditDefaultsOnly, Category = "Rules|Teams") int32 MaxTeamImbalance = 2;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Jail") float JailSecondsPerWantedLevel = 20.f;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Hospital") int64 HospitalFee = 250;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Police") int64 InnocentShotFine = 200;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Wanted") float WantedDecaySeconds = 45.f;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Wanted") float PoliceSightDistance = 6000.f;

	// Recompensas de arresto (se copian a CVR::FArrestConfig; ver Rules/CVRArrestRules.h)
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Arrest") int64 BountyPerStar = 500;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Arrest") int64 AssistBountyPerStar = 250;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Arrest", meta = (ClampMin = "0", ClampMax = "1")) float AssistLootBonus = 0.1f;
	UPROPERTY(EditDefaultsOnly, Category = "Rules|Arrest") float MinAssistScore = 10.f;

	/**
	 * Pruebas: equipo asignado automáticamente al entrar (DefaultGame.ini). Con None se muestra el
	 * menú de selección. También se puede pedir por URL: "open 127.0.0.1?Team=Police".
	 */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Rules|Teams") ECVRTeam AutoAssignTeam = ECVRTeam::None;

	/** Minutos de juego por segundo real (2 = un día cada 12 min). */
	UPROPERTY(EditDefaultsOnly, Category = "World") float GameMinutesPerSecond = 2.f;

private:
	UCVREconomySubsystem* Economy() const;
	void Notify(AController* C, const FText& Message) const;
	void RespawnAfter(AController* C, float Delay, FName SpawnTag);
	void UpdatePursuits();
	void DispatchNPCPolice(ACVRPlayerState* Robber, const FVector& RobberLocation);
	void JailRobber(ACVRCharacter* Robber, int32 Stars, const FText& Message);
	void GrantFreeVehicles(ACVRPlayerState* PS) const;
	/** Aplica la nueva configuración a los coches de ese jugador que ya estén en el mapa. */
	void RefreshSpawnedVehicles(ACVRPlayerState* PS, FName VehicleId) const;

	TMap<TWeakObjectPtr<AController>, FName> PendingSpawnTag;
	TMap<TWeakObjectPtr<AController>, ECVRTeam> RequestedTeam;
	float PursuitTimerAccum = 0.f;
	float AutosaveAccum = 0.f;
	void SaveAllProfiles() const;
};
