#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Rules/CVREconomyLedger.h"
#include "Rules/CVRArrestRules.h"
#include "CVREconomySubsystem.generated.h"

class ACVRPlayerState;

UENUM(BlueprintType)
enum class ECVRAssistKind : uint8
{
	Damage, Taser, PursuitSecond, Roadblock
};

USTRUCT(BlueprintType)
struct FCVRArrestPayoutInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) TObjectPtr<ACVRPlayerState> Player = nullptr;
	UPROPERTY(BlueprintReadOnly) bool bArrester = false;
	UPROPERTY(BlueprintReadOnly) int64 Loot = 0;     // botín transferido (solo arrestador)
	UPROPERTY(BlueprintReadOnly) int64 Bounty = 0;   // recompensa adicional
	UPROPERTY(BlueprintReadOnly) int32 XP = 0;
};

/** Resultado de un arresto para informar a la UI. */
USTRUCT(BlueprintType)
struct FCVRArrestResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) bool bProcessed = false;
	UPROPERTY(BlueprintReadOnly) int64 LootConfiscated = 0;
	UPROPERTY(BlueprintReadOnly) TArray<FCVRArrestPayoutInfo> Payouts;
};

/**
 * ÚNICA fuente de verdad del dinero durante la partida (solo servidor).
 * Envuelve CVR::FLedger (probado en /Tests) y refleja los saldos en ACVRPlayerState para replicarlos.
 * Ningún otro sistema modifica el dinero directamente.
 */
UCLASS()
class COPSVSROBBERS_API UCVREconomySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	void OpenAccount(ACVRPlayerState* PS, int64 Bank);
	/** Cierra la cuenta y devuelve el saldo final del banco para guardarlo. */
	int64 CloseAccount(ACVRPlayerState* PS);

	bool GrantLoot(ACVRPlayerState* Robber, int64 Amount);
	/** Devuelve el neto blanqueado (0 si no se pudo). */
	int64 Launder(ACVRPlayerState* Robber, float FeeFraction);
	FCVRArrestResult ProcessArrest(ACVRPlayerState* Robber, ACVRPlayerState* Arrester, int32 Stars, const FString& ArrestKey);
	bool Purchase(ACVRPlayerState* PS, int64 Price, FName ItemId);
	int64 ChargeFine(ACVRPlayerState* PS, int64 Amount, CVR::ETxType Type);
	int64 ForfeitCarried(ACVRPlayerState* PS);

#if WITH_EDITOR
	/** Solo en el editor (PIE): dinero de prueba. No existe en el juego empaquetado. */
	void DevGrant(ACVRPlayerState* PS, int64 Amount);
#endif

	void RecordAssist(ACVRPlayerState* Robber, ACVRPlayerState* Officer, ECVRAssistKind Kind, float Amount, bool bSiren = false);
	void ClearAssists(ACVRPlayerState* Robber);

	CVR::FArrestConfig ArrestConfig;

private:
	void Sync(ACVRPlayerState* PS) const;
	double Now() const;
	FString NextKey(const TCHAR* Prefix);

	CVR::FLedger Ledger;
	CVR::FAssistTracker Assists;
	TMap<int32, TWeakObjectPtr<ACVRPlayerState>> PlayerStates;
	uint64 KeySerial = 0;
};
