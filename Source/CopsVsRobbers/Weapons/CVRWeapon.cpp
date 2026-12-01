#include "Weapons/CVRWeapon.h"
#include "Characters/CVRCharacter.h"
#include "Vehicles/CVRVehicle.h"
#include "Core/CVRGameMode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CVRWeapon"

ACVRWeapon::ACVRWeapon()
{
	bReplicates = true;
	SetReplicatingMovement(false);
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Mesh;
}

void ACVRWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ACVRWeapon, AmmoInMag, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ACVRWeapon, ReserveAmmo, COND_OwnerOnly);
	DOREPLIFETIME(ACVRWeapon, bReloading);
}

void ACVRWeapon::SetOwningCharacter(ACVRCharacter* NewOwner)
{
	OwningCharacter = NewOwner;
	SetOwner(NewOwner);
	SetInstigator(NewOwner);
	AmmoInMag = MagazineSize;
	ReserveAmmo = MaxReserveAmmo;
}

void ACVRWeapon::RefillAmmo()
{
	if (!HasAuthority()) return;
	AmmoInMag = MagazineSize;
	ReserveAmmo = MaxReserveAmmo;
}

float ACVRWeapon::CurrentSpread() const
{
	float Spread = OwningCharacter && OwningCharacter->IsAiming() ? AimSpread : HipSpread;
	if (OwningCharacter && OwningCharacter->GetVelocity().Size2D() > 200.f) Spread *= 1.6f;
	if (OwningCharacter && OwningCharacter->GetCharacterMovement()->IsFalling()) Spread *= 2.5f;
	return Spread;
}

// ------------------------------------------------------------ disparo (cliente)

void ACVRWeapon::StartFire()
{
	if (!OwningCharacter || !OwningCharacter->IsLocallyControlled()) return;
	const float Interval = 60.f / FMath::Max(FireRate, 1.f);
	const float Now = GetWorld()->GetTimeSeconds();
	const float Delay = FMath::Max(0.f, LastFireTime + Interval - Now);

	if (bAutomatic)
	{
		GetWorldTimerManager().SetTimer(FireTimer, this, &ACVRWeapon::FireOnce, Interval, true, Delay);
	}
	else if (Delay <= 0.f)
	{
		FireOnce();
	}
}

void ACVRWeapon::StopFire()
{
	GetWorldTimerManager().ClearTimer(FireTimer);
}

void ACVRWeapon::FireOnce()
{
	if (!OwningCharacter || bReloading || !OwningCharacter->IsWeaponDrawn() || OwningCharacter->IsIncapacitated())
	{
		StopFire();
		return;
	}
	if (AmmoInMag <= 0)
	{
		StopFire();
		UGameplayStatics::PlaySoundAtLocation(this, DryFireSound, GetActorLocation());
		if (ReserveAmmo > 0) StartReload(); // recarga automática
		return;
	}

	LastFireTime = GetWorld()->GetTimeSeconds();
	FVector Start, Dir;
	OwningCharacter->GetAimPoint(Start, Dir);
	const int32 Seed = FMath::Rand();

	// Predicción local: FX y retroceso inmediatos.
	TArray<FHitResult> Hits;
	TArray<FVector> Ends;
	ComputeShots(Start, Dir, Seed, Hits, Ends);
	for (const FVector& End : Ends) PlayFireFX(End);
	OwningCharacter->PlayAnimMontage(FireMontage);
	OwningCharacter->ApplyRecoil(RecoilPitch * (OwningCharacter->IsAiming() ? 0.7f : 1.f),
		FMath::FRandRange(-RecoilYawRange, RecoilYawRange));
	if (!HasAuthority()) --AmmoInMag; // se corrige con la replicación

	Server_Fire(Start, Dir, Seed);
}

void ACVRWeapon::ComputeShots(const FVector& Start, const FVector& Dir, int32 Seed, TArray<FHitResult>& OutHits, TArray<FVector>& OutEnds) const
{
	FRandomStream Stream(Seed);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CVRWeapon), true, this);
	Params.AddIgnoredActor(OwningCharacter);
	Params.AddIgnoredActor(OwningCharacter ? (AActor*)OwningCharacter->GetVehicle() : nullptr);
	Params.bReturnPhysicalMaterial = true;

	const float HalfAngle = FMath::DegreesToRadians(CurrentSpread() * 0.5f);
	for (int32 i = 0; i < FMath::Max(1, PelletsPerShot); ++i)
	{
		const FVector ShotDir = Stream.VRandCone(Dir, HalfAngle);
		const FVector End = Start + ShotDir * Range;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_GameTraceChannel1, Params))
		{
			OutHits.Add(Hit);
			OutEnds.Add(Hit.ImpactPoint);
		}
		else
		{
			OutEnds.Add(End);
		}
	}
}

// ------------------------------------------------------------ disparo (servidor)

void ACVRWeapon::Server_Fire_Implementation(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir, int32 Seed)
{
	if (!OwningCharacter || bReloading || AmmoInMag <= 0 || !OwningCharacter->IsWeaponDrawn() || OwningCharacter->IsIncapacitated()) return;

	// Anti-trampas básico: cadencia y origen razonable.
	const float Now = GetWorld()->GetTimeSeconds();
	const float Interval = 60.f / FMath::Max(FireRate, 1.f);
	if (Now - ServerLastFireTime < Interval * 0.75f) return;
	if (FVector::Dist(Start, OwningCharacter->GetActorLocation()) > 500.f) return;
	ServerLastFireTime = Now;
	--AmmoInMag;

	TArray<FHitResult> Hits;
	TArray<FVector> Ends;
	ComputeShots(Start, Dir, Seed, Hits, Ends);

	AController* InstigatorController = OwningCharacter->GetController();
	for (const FHitResult& Hit : Hits)
	{
		if (!Hit.GetActor()) continue;
		float Dmg = Damage;
		if (Hit.BoneName == "head") Dmg *= HeadshotMultiplier;
		const float Dist = FVector::Dist(Start, Hit.ImpactPoint);
		if (Dist > FalloffStart)
		{
			Dmg *= FMath::Lerp(1.f, 0.4f, FMath::Clamp((Dist - FalloffStart) / (Range - FalloffStart), 0.f, 1.f));
		}
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Dmg, Dir, Hit, InstigatorController, this, nullptr);
	}

	for (const FVector& End : Ends) Multicast_FireFX(End);

	// Ruido: los peatones huyen y, si dispara un ladrón, se avisa a la policía.
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
	{
		if (Now - LastNoiseTime > 5.f && !bStunWeapon)
		{
			LastNoiseTime = Now;
			GM->ReportGunfire(OwningCharacter, NoiseRadius);
		}
	}
}

void ACVRWeapon::Multicast_FireFX_Implementation(FVector_NetQuantize End)
{
	// El propietario ya lo vio por predicción.
	if (OwningCharacter && OwningCharacter->IsLocallyControlled()) return;
	PlayFireFX(End);
	if (OwningCharacter) OwningCharacter->PlayAnimMontage(FireMontage);
}

void ACVRWeapon::PlayFireFX(const FVector& End)
{
	const FVector Muzzle = Mesh->DoesSocketExist(MuzzleSocket) ? Mesh->GetSocketLocation(MuzzleSocket) : GetActorLocation();
	if (MuzzleFX) UNiagaraFunctionLibrary::SpawnSystemAttached(MuzzleFX, Mesh, MuzzleSocket, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
	if (TracerFX)
	{
		if (UNiagaraComponent* T = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TracerFX, Muzzle))
		{
			T->SetVariableVec3(FName("BeamEnd"), End);
		}
	}
	if (ImpactFX) UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ImpactFX, End);
	if (FireSound) UGameplayStatics::PlaySoundAtLocation(this, FireSound, Muzzle);
	if (WeaponFireAnim) Mesh->PlayAnimation(WeaponFireAnim, false);
}

// ------------------------------------------------------------ recarga

void ACVRWeapon::StartReload()
{
	if (bReloading || AmmoInMag >= MagazineSize || ReserveAmmo <= 0) return;
	StopFire();
	if (!HasAuthority()) { bReloading = true; OnRep_Reloading(); }
	Server_Reload();
}

void ACVRWeapon::Server_Reload_Implementation()
{
	if (bReloading || AmmoInMag >= MagazineSize || ReserveAmmo <= 0) return;
	bReloading = true;
	OnRep_Reloading();
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &ACVRWeapon::FinishReload, ReloadTime, false);
}

void ACVRWeapon::FinishReload()
{
	const int32 Needed = MagazineSize - AmmoInMag;
	const int32 Taken = FMath::Min(Needed, ReserveAmmo);
	AmmoInMag += Taken;
	ReserveAmmo -= Taken;
	bReloading = false;
	OnRep_Reloading();
}

void ACVRWeapon::OnRep_Reloading()
{
	if (bReloading && OwningCharacter)
	{
		OwningCharacter->PlayAnimMontage(ReloadMontage);
		UGameplayStatics::PlaySoundAtLocation(this, ReloadSound, GetActorLocation());
	}
}

#undef LOCTEXT_NAMESPACE
