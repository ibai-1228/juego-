#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "InputActionValue.h"
#include "Core/CVRTypes.h"
#include "Interaction/CVRInteractable.h"
#include "CVRVehicle.generated.h"

class UCameraComponent;
class USpringArmComponent;
class USpotLightComponent;
class USoundBase;
class UCVRHealthComponent;
class ACVRCharacter;
class ACVRTrafficLane;

/** Personalización replicada del vehículo. */
USTRUCT(BlueprintType)
struct FCVRVehicleLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor PaintColor = FLinearColor(0.05f, 0.05f, 0.06f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 EngineLevel = 0;  // 0-3
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ArmorLevel = 0;   // 0-3
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SkinId = NAME_None;
};

/**
 * Vehículo conducible (Chaos). El mismo actor sirve para coches de jugador, patrullas y tráfico IA:
 * si nadie lo conduce y tiene carril asignado, se conduce solo; un jugador puede robarlo.
 */
UCLASS()
class COPSVSROBBERS_API ACVRVehicle : public AWheeledVehiclePawn, public ICVRInteractable
{
	GENERATED_BODY()

public:
	ACVRVehicle();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// ICVRInteractable
	virtual bool CanInteract(const ACVRCharacter* By) const override;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const override;
	virtual float GetInteractDuration(const ACVRCharacter* By) const override;
	virtual float GetInteractRange() const override { return 400.f; }
	virtual void OnInteractCompleted(ACVRCharacter* By) override;

	UFUNCTION(BlueprintPure) ACVRCharacter* GetDriver() const { return Driver; }
	UFUNCTION(BlueprintPure) bool IsSirenOn() const { return bSirenOn; }
	UFUNCTION(BlueprintPure) bool IsWrecked() const { return bWrecked; }
	UFUNCTION(BlueprintPure) float GetSpeedKmh() const;

	// Servidor
	void ApplyLook(const FCVRVehicleLook& NewLook);
	void SetTrafficLane(ACVRTrafficLane* Lane);
	void SetOwnerPlayer(APlayerState* PS) { OwnerPlayer = PS; }
	/** Frenar en seco (peatón asustado delante, policía cortando el paso...). */
	void PanicStop(float Seconds);
	void EjectAll();
	/** Un pasajero (o el conductor) pide bajarse. */
	void RequestExit(ACVRCharacter* C);
	/** Conductor → primer asiento libre de pasajero; pasajero → volante si está libre. */
	void RequestChangeSeat(ACVRCharacter* C);

	/** Equipo que puede usarlo sin forzarlo. None = cualquiera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle") ECVRTeam OwnerTeam = ECVRTeam::None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle") bool bHasSiren = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle") int32 MaxPassengers = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle") float ForceEntryTime = 4.f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCVRHealthComponent> Health;

	/** Cámaras que se alternan con C (persecución lejana/cercana, capó, interior). */
	UPROPERTY(EditDefaultsOnly, Category = "Camera") TArray<FCVRCameraPreset> CameraPresets;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> HeadlightLeft;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> HeadlightRight;
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TObjectPtr<USoundBase> HornSound;

	UPROPERTY(EditDefaultsOnly, Category = "Damage") float CollisionDamageScale = 0.00004f;
	UPROPERTY(EditDefaultsOnly, Category = "Damage") float MinImpulseForDamage = 150000.f;
	/** Daño a los ocupantes al explotar. */
	UPROPERTY(EditDefaultsOnly, Category = "Damage") float WreckOccupantDamage = 60.f;
	UPROPERTY(EditDefaultsOnly, Category = "Seats") TArray<FName> SeatSockets = { "seat_driver", "seat_fp", "seat_rl", "seat_rr" };
	UPROPERTY(EditDefaultsOnly, Category = "AI") float AILookAhead = 900.f;

	UPROPERTY(ReplicatedUsing = OnRep_Siren, BlueprintReadOnly) bool bSirenOn = false;
	UPROPERTY(ReplicatedUsing = OnRep_Lights, BlueprintReadOnly) bool bLightsOn = false;
	UPROPERTY(ReplicatedUsing = OnRep_Wrecked, BlueprintReadOnly) bool bWrecked = false;
	UPROPERTY(ReplicatedUsing = OnRep_Look, BlueprintReadOnly) FCVRVehicleLook Look;
	UPROPERTY(Replicated, BlueprintReadOnly) TObjectPtr<ACVRCharacter> Driver;
	UPROPERTY(Replicated, BlueprintReadOnly) TArray<TObjectPtr<ACVRCharacter>> Passengers;

	UFUNCTION() void OnRep_Siren();
	UFUNCTION() void OnRep_Lights();
	UFUNCTION() void OnRep_Wrecked();
	UFUNCTION() void OnRep_Look();

	/** BP: luces y sonido de sirena. */
	UFUNCTION(BlueprintImplementableEvent) void OnSirenChanged(bool bOn);
	/** BP: luces traseras / material emisivo (los faros delanteros ya los enciende C++). */
	UFUNCTION(BlueprintImplementableEvent) void OnLightsChanged(bool bOn);
	/** BP: deformación / decals / humo según el porcentaje de vida y el punto de impacto. */
	UFUNCTION(BlueprintImplementableEvent) void OnVehicleDamaged(float HealthPercent, FVector ImpactPoint);
	UFUNCTION(BlueprintImplementableEvent) void OnVehicleWrecked();
	UFUNCTION(BlueprintImplementableEvent) void OnLookApplied(const FCVRVehicleLook& NewLook);

	UFUNCTION(NetMulticast, Unreliable) void Multicast_Damaged(float HealthPercent, FVector_NetQuantize Point);

	void Input_Throttle(const FInputActionValue& V);
	void Input_Brake(const FInputActionValue& V);
	void Input_Steer(const FInputActionValue& V);
	void Input_HandbrakeOn();
	void Input_HandbrakeOff();
	void Input_Look(const FInputActionValue& V);
	void Input_Exit();
	void Input_Siren();
	void Input_Lights();
	void Input_Horn();
	void Input_Camera();
	void Input_ChangeSeat();
	void ApplyCameraPreset();
	int32 CameraPresetIndex = 0;

	UFUNCTION(Server, Reliable) void Server_Exit();
	UFUNCTION(Server, Reliable) void Server_ToggleSiren();
	UFUNCTION(Server, Reliable) void Server_ToggleLights();
	UFUNCTION(Server, Unreliable) void Server_Horn();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_Horn();
	UFUNCTION(Server, Reliable) void Server_ChangeSeat();

	UFUNCTION() void OnMeshHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	UFUNCTION() void OnHealthDepleted(AController* Instigator);

private:
	void SeatCharacter(ACVRCharacter* C, int32 SeatIndex);
	void UnseatCharacter(ACVRCharacter* C);
	void ReseatPassengers();
	FVector FindExitLocation(int32 SeatIndex) const;
	void TickAIDriving(float DeltaSeconds);

	UPROPERTY() TObjectPtr<ACVRTrafficLane> CurrentLane;
	TWeakObjectPtr<APlayerState> OwnerPlayer;
	float LaneDistance = 0.f;
	float PanicUntil = 0.f;
	float LastDamageTime = 0.f;
	float BaseEngineTorque = 0.f;
};
