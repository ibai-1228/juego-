#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Core/CVRTypes.h"
#include "CVRGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCVROnPoliceAlert, const FCVRPoliceAlert&, Alert);

UCLASS()
class COPSVSROBBERS_API ACVRGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Servidor: registra un aviso. Solo los policías lo reciben vía su PlayerController. */
	void PushAlert(const FCVRPoliceAlert& Alert);

	UFUNCTION(BlueprintPure) int32 CountTeam(ECVRTeam Team) const;
	UFUNCTION(BlueprintPure) const TArray<FCVRPoliceAlert>& GetActiveAlerts() const { return ActiveAlerts; }

	UPROPERTY(Replicated, BlueprintReadOnly) int32 TotalStolen = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 TotalArrests = 0;

	/** Minutos de juego del ciclo día/noche (0..1440). Lo consume BP_Sky para sol/luna/clima. */
	UPROPERTY(Replicated, BlueprintReadOnly) float TimeOfDayMinutes = 9.f * 60.f;

	/** Mapa de menú principal (sin personajes). */
	UPROPERTY(Replicated, BlueprintReadOnly) bool bIsMenuWorld = false;

protected:
	/** Solo se replica a los policías (ver IsNetRelevantFor en el GameMode no aplica a GameState,
	 *  así que la lista se entrega por RPC al PC y aquí se mantiene para el servidor/HUD local). */
	UPROPERTY(BlueprintReadOnly) TArray<FCVRPoliceAlert> ActiveAlerts;
};
