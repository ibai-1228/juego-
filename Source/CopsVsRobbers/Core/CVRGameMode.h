#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/CVRTypes.h"
#include "CVRGameMode.generated.h"

class ACVRCharacter;
class ACVRPlayerController;
class ACVRPlayerState;
class UDataTable;

/**
 * Reglas de la partida. Une todos los sistemas:
 * selección de bando ↔ spawn ↔ atracos ↔ alertas ↔ arrestos ↔ cárcel/hospital ↔ economía ↔ guardado.
 */
UCLASS()
class COPSVSROBBERS_API ACVRGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACVRGameMode();

	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void Tick(float DeltaSeconds) override;

	// --- API para el resto de sistemas ---
	void HandleTeamSelection(ACVRPlayerController* PC, ECVRTeam Team);
	void HandlePurchase(ACVRPlayerController* PC, FName ItemId);

	void RaisePoliceAlert(const FText& Description, const FVector& Location, int32 Severity, AActor* Source);
	/** Disparos: los peatones cercanos huyen; si dispara un ladrón, gana estrella y hay aviso. */
	void ReportGunfire(ACVRCharacter* Shooter, float Radius);
	/** Peatones e IA de tráfico reaccionan (huir / frenar). */
	void ReportDisturbance(const FVector& Location, float Radius, AActor* Source);
	void OnRobberArrested(ACVRCharacter* Robber, ACVRCharacter* Officer);
	void OnPlayerBledOut(ACVRCharacter* Victim);
	void OnCashDeposited(ACVRPlayerState* PS, int32 Amount);
	void OnHeistCompleted(const TArray<ACVRCharacter*>& Robbers, const FCVRHeistDefinition& Def);

	UFUNCTION(BlueprintPure, Category = "Rules")
	static bool AreEnemies(const AController* A, const AController* B);

	const FCVRShopItem* FindShopItem(FName ItemId) const;

	void SavePlayer(ACVRPlayerState* PS) const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Classes") TSubclassOf<ACVRCharacter> PoliceCharacterClass;
	UPROPERTY(EditDefaultsOnly, Category = "Classes") TSubclassOf<ACVRCharacter> RobberCharacterClass;

	UPROPERTY(EditDefaultsOnly, Category = "Data") TObjectPtr<UDataTable> ShopTable;

	/** Diferencia máxima de jugadores entre equipos. */
	UPROPERTY(EditDefaultsOnly, Category = "Rules") int32 MaxTeamImbalance = 2;
	/** Segundos de cárcel por nivel de búsqueda (mín. 1). */
	UPROPERTY(EditDefaultsOnly, Category = "Rules") float JailSecondsPerWantedLevel = 20.f;
	/** % del dinero confiscado que cobra el agente como recompensa. */
	UPROPERTY(EditDefaultsOnly, Category = "Rules") float ArrestBountyFraction = 0.5f;
	UPROPERTY(EditDefaultsOnly, Category = "Rules") int32 ArrestBountyPerWantedLevel = 400;
	UPROPERTY(EditDefaultsOnly, Category = "Rules") int32 HospitalFee = 250;
	/** Segundos sin ser visto por la policía para bajar 1 estrella. */
	UPROPERTY(EditDefaultsOnly, Category = "Rules") float WantedDecaySeconds = 45.f;
	/** Minutos de juego por segundo real (2 = un día cada 12 min). */
	UPROPERTY(EditDefaultsOnly, Category = "World") float GameMinutesPerSecond = 2.f;

private:
	/** Tag de PlayerStart donde debe aparecer el próximo spawn de cada controlador ("Jail", "Hospital"). */
	TMap<TWeakObjectPtr<AController>, FName> PendingSpawnTag;

	void RespawnAfter(AController* C, float Delay, FName SpawnTag);
	void LoadPlayer(ACVRPlayerState* PS) const;
	void UpdateWantedDecay();
	float WantedTimerAccum = 0.f;
};
