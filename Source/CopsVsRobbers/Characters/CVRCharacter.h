#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "Core/CVRTypes.h"
#include "Interaction/CVRInteractable.h"
#include "CVRCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UCVRHealthComponent;
class ACVRWeapon;
class ACVRVehicle;
class UAnimMontage;

UENUM(BlueprintType)
enum class ECVRCharacterState : uint8
{
	Normal,
	Stunned,  // táser: indefenso unos segundos, se le puede esposar
	Downed,   // vida a 0: en el suelo, puede ser reanimado o arrestado; si no, se desangra
	Cuffed    // arrestado, esperando traslado
};

/**
 * Personaje en tercera persona para ambos bandos (el Blueprint hijo define malla/AnimBP).
 * También es un objeto interactuable: la policía arresta, los compañeros reaniman.
 */
UCLASS()
class COPSVSROBBERS_API ACVRCharacter : public ACharacter, public ICVRInteractable
{
	GENERATED_BODY()

public:
	ACVRCharacter();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Destroyed() override;

	// --- ICVRInteractable (arrestar / reanimar) ---
	virtual bool CanInteract(const ACVRCharacter* By) const override;
	virtual FText GetInteractPrompt(const ACVRCharacter* By) const override;
	virtual float GetInteractDuration(const ACVRCharacter* By) const override;
	virtual void OnInteractCompleted(ACVRCharacter* By) override;

	UFUNCTION(BlueprintPure) ECVRTeam GetTeam() const;
	UFUNCTION(BlueprintPure) ECVRCharacterState GetCharacterState() const { return CharState; }
	UFUNCTION(BlueprintPure) bool IsIncapacitated() const { return CharState != ECVRCharacterState::Normal; }
	UFUNCTION(BlueprintPure) bool IsAiming() const { return bAiming; }
	UFUNCTION(BlueprintPure) bool IsSprinting() const { return bSprinting; }
	UFUNCTION(BlueprintPure) int32 GetCameraPresetIndex() const { return CameraPresetIndex; }
	UFUNCTION(BlueprintPure) bool IsWeaponDrawn() const { return bWeaponDrawn; }
	UFUNCTION(BlueprintPure) ACVRWeapon* GetCurrentWeapon() const { return CurrentWeapon; }
	UFUNCTION(BlueprintPure) float GetInteractProgress() const { return InteractProgress; }
	UFUNCTION(BlueprintPure) ACVRVehicle* GetVehicle() const { return CurrentVehicle; }
	UFUNCTION(BlueprintPure) bool HasTool(FName Tool) const;
	UCVRHealthComponent* GetHealth() const { return Health; }
	UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	/** Origen y dirección de apuntado (cámara en local, eyes en servidor). */
	void GetAimPoint(FVector& OutStart, FVector& OutDir) const;
	bool CanSeeActor(const AActor* Other) const;

	// --- Servidor ---
	void Stun(float Duration);
	void SetCharacterState(ECVRCharacterState NewState);
	void SetVehicle(ACVRVehicle* Vehicle) { CurrentVehicle = Vehicle; }
	void GiveWeapon(TSubclassOf<ACVRWeapon> WeaponClass);
	void RefillAmmo();
	/** Coloca las piezas de ropa equipadas (mallas del catálogo) sobre el personaje. En todas las máquinas. */
	void ApplyOutfit();
	virtual void OnRep_PlayerState() override;

	/** Para el HUD local: texto del objeto enfocado (vacío si no hay). */
	const FText& GetFocusPrompt() const { return FocusPrompt; }

	/** Recibe la recompensa de un minijuego de hackeo terminado en el cliente. */
	UFUNCTION(Server, Reliable, BlueprintCallable)
	void Server_CompleteHack(AActor* HeistTarget);

	/** El servidor pide al cliente propietario que abra el minijuego de hackeo. */
	UFUNCTION(Client, Reliable)
	void Client_StartHack(AActor* HeistTarget, float TimeLimit);

	/** Lo llama el arma en el cliente local para aplicar retroceso de cámara. */
	void ApplyRecoil(float Pitch, float Yaw);

	void PlayMontageReplicated(UAnimMontage* Montage);

protected:
	virtual void BeginPlay() override;

	// Componentes
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCameraComponent> FollowCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCVRHealthComponent> Health;

	// Ajustes
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float WalkSpeed = 350.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float SprintSpeed = 650.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float AimSpeed = 250.f;
	/** Cámaras que se alternan con C. La 0 es la inicial. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera") TArray<FCVRCameraPreset> CameraPresets;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float AimArmLength = 140.f;
	UPROPERTY(EditDefaultsOnly, Category = "Camera") float AimFOV = 65.f;

	/** Si el Blueprint no asigna malla/animación, se usan las del maniquí de Epic (plantilla Third Person). */
	UPROPERTY(EditDefaultsOnly, Category = "Appearance") TSoftObjectPtr<USkeletalMesh> FallbackMesh;
	UPROPERTY(EditDefaultsOnly, Category = "Appearance") TSoftClassPtr<UAnimInstance> FallbackAnimClass;
	UPROPERTY(EditDefaultsOnly, Category = "Combat") float BleedOutTime = 45.f;
	UPROPERTY(EditDefaultsOnly, Category = "Combat") float ArrestTime = 3.f;
	UPROPERTY(EditDefaultsOnly, Category = "Combat") float ReviveTime = 5.f;
	UPROPERTY(EditDefaultsOnly, Category = "Combat") float StartingArmor = 0.f;
	UPROPERTY(EditDefaultsOnly, Category = "Combat") TArray<TSubclassOf<ACVRWeapon>> DefaultWeapons;
	/** Herramientas de atraco de serie (p.ej. ladrón: "Lockpick"). Las demás se compran. */
	UPROPERTY(EditDefaultsOnly, Category = "Heist") TArray<FName> DefaultTools;
	UPROPERTY(EditDefaultsOnly, Category = "Interaction") float InteractTraceDistance = 350.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> StunnedMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> CuffedMontage;

	// Estado replicado
	UPROPERTY(ReplicatedUsing = OnRep_CharState, BlueprintReadOnly) ECVRCharacterState CharState = ECVRCharacterState::Normal;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bAiming = false;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bSprinting = false;
	UPROPERTY(ReplicatedUsing = OnRep_WeaponDrawn, BlueprintReadOnly) bool bWeaponDrawn = false;
	UPROPERTY(ReplicatedUsing = OnRep_CurrentWeapon, BlueprintReadOnly) TObjectPtr<ACVRWeapon> CurrentWeapon;
	UPROPERTY(Replicated) TArray<TObjectPtr<ACVRWeapon>> Inventory;
	UPROPERTY(Replicated, BlueprintReadOnly) TObjectPtr<ACVRVehicle> CurrentVehicle;
	UPROPERTY(Replicated, BlueprintReadOnly) float InteractProgress = 0.f;

	UFUNCTION() void OnRep_CharState();
	UFUNCTION() void OnRep_WeaponDrawn();
	UFUNCTION() void OnRep_CurrentWeapon();

	/** BP: efectos de cambio de estado (ragdoll parcial, partículas de táser, esposas...). */
	UFUNCTION(BlueprintImplementableEvent) void OnCharacterStateChanged(ECVRCharacterState NewState);
	/** BP/UMG: abrir minijuego; al ganar llamar a Server_CompleteHack(HeistTarget). */
	UFUNCTION(BlueprintImplementableEvent) void OnStartHackMinigame(AActor* HeistTarget, float TimeLimit);
	/** BP: mostrar el texto de interacción del objeto apuntado (null = ocultar). */
	UFUNCTION(BlueprintImplementableEvent) void OnInteractFocusChanged(AActor* NewFocus, const FText& Prompt);

	// Input handlers
	void Input_Move(const FInputActionValue& V);
	void Input_Look(const FInputActionValue& V);
	void Input_SprintStart();
	void Input_SprintStop();
	void Input_InteractStart();
	void Input_InteractStop();
	void Input_AimStart();
	void Input_AimStop();
	void Input_FireStart();
	void Input_FireStop();
	void Input_Reload();
	void Input_ToggleWeapon();
	void Input_NextWeapon();
	void Input_UseStart();
	void Input_Camera();
	void Input_ChangeSeat();
	/** E y F comparten lógica: solo actúan si el objeto enfocado usa esa tecla. */
	void TryBeginInteract(ECVRInteractKey Key);

	// RPCs
	UFUNCTION(Server, Reliable) void Server_SetSprinting(bool bNew);
	UFUNCTION(Server, Reliable) void Server_SetAiming(bool bNew);
	UFUNCTION(Server, Reliable) void Server_SetWeaponDrawn(bool bNew);
	UFUNCTION(Server, Reliable) void Server_EquipIndex(int32 Index);
	UFUNCTION(Server, Reliable) void Server_BeginInteract(AActor* Target);
	UFUNCTION(Server, Reliable) void Server_EndInteract();
	UFUNCTION(Server, Reliable) void Server_ExitVehicle();
	UFUNCTION(Server, Reliable) void Server_ChangeSeat();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_PlayMontage(UAnimMontage* Montage);

private:
	void UpdateMovementSpeed();
	void UpdateCamera(float DeltaSeconds);
	void ApplyFallbackAppearance();
	FText BuildPrompt(const ICVRInteractable* I) const;
	int32 CameraPresetIndex = 0;
	FText FocusPrompt;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> OutfitComponents;
	void UpdateInteractFocus();
	void TickServerInteraction(float DeltaSeconds);
	void CancelInteraction();
	void HandleHealthDepleted(AController* DamageInstigator);
	UFUNCTION() void OnHealthDepletedCallback(AController* DamageInstigator) { HandleHealthDepleted(DamageInstigator); }
	void AttachWeapons();

	TWeakObjectPtr<AActor> FocusedInteractable;
	TWeakObjectPtr<AActor> ActiveInteractTarget;
	float InteractElapsed = 0.f;
	float InteractDuration = 0.f;

	FTimerHandle StunTimer;
	FTimerHandle BleedOutTimer;
	TArray<FName> Tools;
};
