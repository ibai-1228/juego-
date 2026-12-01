#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"
#include "Core/CVRTypes.h"
#include "Interaction/CVRInteractable.h"
#include "CVRHeistTarget.generated.h"

class UBoxComponent;
class USphereComponent;
class ACVRCharacter;

/**
 * Establecimiento atracable. Se coloca en el mapa y se le asigna una fila de DT_Heists.
 * Ejecuta las fases definidas en datos (mantener, hackear, taladrar, saquear), gestiona alarma,
 * aviso a la policía, estrellas, reparto del botín y enfriamiento.
 */
UCLASS()
class COPSVSROBBERS_API ACVRHeistTarget : public AActor, public ICVRInteractable
{
	GENERATED_BODY()

public:
	ACVRHeistTarget();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnConstruction(const FTransform& Transform) override;

	// ICVRInteractable
	virtual bool CanInteract(const ACVRCharacter* By) const override;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const override;
	virtual float GetInteractDuration(const ACVRCharacter* By) const override;
	virtual float GetInteractRange() const override { return 300.f; }
	virtual void OnInteractCompleted(ACVRCharacter* By) override;

	void NotifyHackCompleted(ACVRCharacter* By);

	UFUNCTION(BlueprintPure) ECVRHeistState GetState() const { return State; }
	UFUNCTION(BlueprintPure) int32 GetCurrentStage() const { return CurrentStage; }
	UFUNCTION(BlueprintPure) float GetStageProgress() const { return StageProgress; }
	UFUNCTION(BlueprintPure) int32 GetRemainingCash() const { return RemainingCash; }
	UFUNCTION(BlueprintPure) bool IsAlarmActive() const { return bAlarmActive; }
	UFUNCTION(BlueprintPure) const FCVRHeistDefinition& GetDefinition() const { return Def; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Heist", meta = (RowType = "/Script/CopsVsRobbers.CVRHeistDefinition"))
	FDataTableRowHandle HeistRow;

	/** Posición del punto de interacción para cada fase (caja registradora, sala de servidores, cámara acorazada...). */
	UPROPERTY(EditAnywhere, Category = "Heist", meta = (MakeEditWidget = true))
	TArray<FVector> StageLocations;

	UPROPERTY(EditAnywhere, Category = "Heist") float DrillJamChancePerSecond = 0.02f;
	UPROPERTY(EditAnywhere, Category = "Heist") float AbandonTimeout = 60.f;
	UPROPERTY(EditAnywhere, Category = "Heist") float HackTimeLimit = 30.f;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	/** Zona del establecimiento: hay que estar dentro para taladrar / saquear. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Zone;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> InteractBox;

	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly) ECVRHeistState State = ECVRHeistState::Available;
	UPROPERTY(ReplicatedUsing = OnRep_Stage, BlueprintReadOnly) int32 CurrentStage = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) float StageProgress = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 RemainingCash = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Alarm, BlueprintReadOnly) bool bAlarmActive = false;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bStageRunning = false; // taladro colocado / saqueo iniciado
	UPROPERTY(Replicated, BlueprintReadOnly) bool bDrillJammed = false;

	UFUNCTION() void OnRep_State();
	UFUNCTION() void OnRep_Stage();
	UFUNCTION() void OnRep_Alarm();

	/** BP: luces, sirena del local, persianas, animación del taladro, etc. */
	UFUNCTION(BlueprintImplementableEvent) void OnHeistStateChanged(ECVRHeistState NewState);
	UFUNCTION(BlueprintImplementableEvent) void OnStageChanged(int32 NewStage);
	UFUNCTION(BlueprintImplementableEvent) void OnAlarmChanged(bool bActive);
	UFUNCTION(BlueprintImplementableEvent) void OnDrillJammedChanged(bool bJammed);

private:
	FCVRHeistDefinition Def;
	TArray<TWeakObjectPtr<ACVRCharacter>> Participants;
	FTimerHandle AlarmTimer;
	FTimerHandle CooldownTimer;
	FTimerHandle ServerTickTimer;
	float LastRobberPresentTime = 0.f;
	float LootAccumulator = 0.f;

	const FCVRHeistStage* GetStage() const { return Def.Stages.IsValidIndex(CurrentStage) ? &Def.Stages[CurrentStage] : nullptr; }
	void LoadDefinition();
	void StartHeist(ACVRCharacter* By);
	void BeginStage(int32 Index);
	void CompleteCurrentStage();
	void FinishHeist();
	void Abort();
	void TriggerAlarm();
	void ServerTick();
	void AddParticipant(ACVRCharacter* C);
	TArray<ACVRCharacter*> GetRobbersInZone() const;
	void SetState(ECVRHeistState NewState);
};
