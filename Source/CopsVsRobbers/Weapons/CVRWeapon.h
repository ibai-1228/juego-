#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CVRWeapon.generated.h"

class ACVRCharacter;
class UAnimMontage;
class UNiagaraSystem;
class USoundBase;
class UAnimationAsset;

UENUM(BlueprintType)
enum class ECVRWeaponAnimType : uint8
{
	Pistol, Rifle, SMG, Shotgun, Taser
};

/**
 * Arma de fuego ficticia. Cada modelo es un Blueprint hijo con su malla y estadísticas.
 * Disparo: el cliente simula (FX + retroceso), el servidor valida y aplica el daño.
 */
UCLASS(Abstract)
class COPSVSROBBERS_API ACVRWeapon : public AActor
{
	GENERATED_BODY()

public:
	ACVRWeapon();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void SetOwningCharacter(ACVRCharacter* NewOwner);
	void StartFire();
	void StopFire();
	void StartReload();
	void RefillAmmo();

	UFUNCTION(BlueprintPure) int32 GetAmmoInMag() const { return AmmoInMag; }
	UFUNCTION(BlueprintPure) int32 GetReserveAmmo() const { return ReserveAmmo; }
	UFUNCTION(BlueprintPure) bool IsReloading() const { return bReloading; }
	USkeletalMeshComponent* GetWeaponMesh() const { return Mesh; }

	// --- Datos de diseño ---
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") ECVRWeaponAnimType AnimType = ECVRWeaponAnimType::Pistol;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float Damage = 20.f;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float HeadshotMultiplier = 2.f;
	/** Disparos por minuto. */
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float FireRate = 300.f;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") bool bAutomatic = false;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") int32 PelletsPerShot = 1;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") int32 MagazineSize = 12;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") int32 MaxReserveAmmo = 60;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float ReloadTime = 1.8f;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float Range = 8000.f;
	/** Daño a partir de esta distancia se reduce linealmente hasta el 40%% en Range. */
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float FalloffStart = 2500.f;
	/** Dispersión en grados. */
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float HipSpread = 4.f;
	UPROPERTY(EditDefaultsOnly, Category = "Stats") float AimSpread = 0.8f;
	UPROPERTY(EditDefaultsOnly, Category = "Recoil") float RecoilPitch = 0.6f;
	UPROPERTY(EditDefaultsOnly, Category = "Recoil") float RecoilYawRange = 0.25f;
	UPROPERTY(EditDefaultsOnly, Category = "Stun") bool bStunWeapon = false;
	UPROPERTY(EditDefaultsOnly, Category = "Stun") float StunDuration = 5.f;

	UPROPERTY(EditDefaultsOnly, Category = "Attach") FName HandSocket = "hand_r_weapon";
	UPROPERTY(EditDefaultsOnly, Category = "Attach") FName HolsterSocket = "holster";
	UPROPERTY(EditDefaultsOnly, Category = "Attach") FName MuzzleSocket = "Muzzle";

	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> EquipMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> HolsterMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> ReloadMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> FireMontage;
	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimationAsset> WeaponFireAnim;

	UPROPERTY(EditDefaultsOnly, Category = "FX") TObjectPtr<UNiagaraSystem> MuzzleFX;
	UPROPERTY(EditDefaultsOnly, Category = "FX") TObjectPtr<UNiagaraSystem> TracerFX;
	UPROPERTY(EditDefaultsOnly, Category = "FX") TObjectPtr<UNiagaraSystem> ImpactFX;
	UPROPERTY(EditDefaultsOnly, Category = "FX") TObjectPtr<USoundBase> FireSound;
	UPROPERTY(EditDefaultsOnly, Category = "FX") TObjectPtr<USoundBase> DryFireSound;
	UPROPERTY(EditDefaultsOnly, Category = "FX") TObjectPtr<USoundBase> ReloadSound;
	/** Radio en el que los peatones oyen el disparo y huyen / se genera aviso policial. */
	UPROPERTY(EditDefaultsOnly, Category = "FX") float NoiseRadius = 4000.f;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(Replicated) int32 AmmoInMag = 0;
	UPROPERTY(Replicated) int32 ReserveAmmo = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Reloading) bool bReloading = false;

	UFUNCTION(Server, Reliable) void Server_Fire(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir, int32 Seed);
	UFUNCTION(Server, Reliable) void Server_Reload();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_FireFX(FVector_NetQuantize End);

	UFUNCTION() void OnRep_Reloading();

private:
	void FireOnce();
	void PlayFireFX(const FVector& End);
	void FinishReload();
	/** Traza determinista a partir de la semilla (cliente y servidor calculan lo mismo). */
	void ComputeShots(const FVector& Start, const FVector& Dir, int32 Seed, TArray<FHitResult>& OutHits, TArray<FVector>& OutEnds) const;
	float CurrentSpread() const;

	UPROPERTY() TObjectPtr<ACVRCharacter> OwningCharacter;
	FTimerHandle FireTimer;
	FTimerHandle ReloadTimer;
	float LastFireTime = -100.f;
	float ServerLastFireTime = -100.f;
	float LastNoiseTime = -100.f;
};
