#include "Characters/CVRCharacter.h"
#include "Characters/CVRHealthComponent.h"
#include "Weapons/CVRWeapon.h"
#include "Vehicles/CVRVehicle.h"
#include "Heists/CVRHeistTarget.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CVRCharacter"

ACVRCharacter::ACVRCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = WalkSpeed;
	Move->JumpZVelocity = 450.f;
	Move->AirControl = 0.25f;
	Move->NavAgentProps.bCanCrouch = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = DefaultArmLength;
	CameraBoom->SocketOffset = FVector(0.f, 60.f, 60.f); // cámara sobre el hombro
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 15.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	Health = CreateDefaultSubobject<UCVRHealthComponent>(TEXT("Health"));
}

void ACVRCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRCharacter, CharState);
	DOREPLIFETIME(ACVRCharacter, bAiming);
	DOREPLIFETIME(ACVRCharacter, bSprinting);
	DOREPLIFETIME(ACVRCharacter, bWeaponDrawn);
	DOREPLIFETIME(ACVRCharacter, CurrentWeapon);
	DOREPLIFETIME_CONDITION(ACVRCharacter, Inventory, COND_OwnerOnly);
	DOREPLIFETIME(ACVRCharacter, CurrentVehicle);
	DOREPLIFETIME_CONDITION(ACVRCharacter, InteractProgress, COND_OwnerOnly);
}

void ACVRCharacter::BeginPlay()
{
	Super::BeginPlay();
	Health->OnHealthDepleted.AddDynamic(this, &ACVRCharacter::OnHealthDepletedCallback);
	Health->SetArmor(StartingArmor);
	UpdateMovementSpeed();
}

void ACVRCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (!HasAuthority() || Inventory.Num() > 0) return;

	Tools = DefaultTools;
	for (const TSubclassOf<ACVRWeapon>& W : DefaultWeapons) GiveWeapon(W);

	// Equipo comprado en la tienda.
	const ACVRPlayerState* PS = GetPlayerState<ACVRPlayerState>();
	const ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>();
	if (PS && GM)
	{
		for (const FName& ItemId : PS->GetOwnedItems())
		{
			const FCVRShopItem* Item = GM->FindShopItem(ItemId);
			if (!Item || (Item->Team != ECVRTeam::None && Item->Team != PS->GetTeam())) continue;
			if (Item->Category == ECVRItemCategory::Tool) Tools.AddUnique(ItemId);
			if (Item->Category == ECVRItemCategory::Weapon)
			{
				if (UClass* C = Item->ActorClass.LoadSynchronous()) GiveWeapon(C);
			}
		}
	}
	if (Inventory.Num() > 0) CurrentWeapon = Inventory[0];
	AttachWeapons();
}

void ACVRCharacter::Destroyed()
{
	for (ACVRWeapon* W : Inventory) { if (W) W->Destroy(); }
	Super::Destroyed();
}

void ACVRCharacter::GiveWeapon(TSubclassOf<ACVRWeapon> WeaponClass)
{
	if (!HasAuthority() || !WeaponClass) return;
	for (ACVRWeapon* W : Inventory) { if (W && W->GetClass() == WeaponClass) return; }

	FActorSpawnParameters P;
	P.Owner = this;
	P.Instigator = this;
	if (ACVRWeapon* W = GetWorld()->SpawnActor<ACVRWeapon>(WeaponClass, GetActorTransform(), P))
	{
		W->SetOwningCharacter(this);
		Inventory.Add(W);
	}
}

void ACVRCharacter::RefillAmmo()
{
	for (ACVRWeapon* W : Inventory) { if (W) W->RefillAmmo(); }
}

bool ACVRCharacter::HasTool(FName Tool) const
{
	return Tool.IsNone() || Tools.Contains(Tool);
}

ECVRTeam ACVRCharacter::GetTeam() const
{
	const ACVRPlayerState* PS = GetPlayerState<ACVRPlayerState>();
	return PS ? PS->GetTeam() : ECVRTeam::None;
}

// ---------------------------------------------------------------- Input

void ACVRCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->ClearAllMappings();
			if (DefaultMapping) Sub->AddMappingContext(DefaultMapping, 0);
		}
	}
}

void ACVRCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EIC = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);

	if (MoveAction) EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ACVRCharacter::Input_Move);
	if (LookAction) EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ACVRCharacter::Input_Look);
	if (JumpAction)
	{
		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	if (SprintAction)
	{
		EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_SprintStart);
		EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ACVRCharacter::Input_SprintStop);
	}
	if (InteractAction)
	{
		EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_InteractStart);
		EIC->BindAction(InteractAction, ETriggerEvent::Completed, this, &ACVRCharacter::Input_InteractStop);
	}
	if (AimAction)
	{
		EIC->BindAction(AimAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_AimStart);
		EIC->BindAction(AimAction, ETriggerEvent::Completed, this, &ACVRCharacter::Input_AimStop);
	}
	if (FireAction)
	{
		EIC->BindAction(FireAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_FireStart);
		EIC->BindAction(FireAction, ETriggerEvent::Completed, this, &ACVRCharacter::Input_FireStop);
	}
	if (ReloadAction) EIC->BindAction(ReloadAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_Reload);
	if (ToggleWeaponAction) EIC->BindAction(ToggleWeaponAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_ToggleWeapon);
	if (NextWeaponAction) EIC->BindAction(NextWeaponAction, ETriggerEvent::Started, this, &ACVRCharacter::Input_NextWeapon);
}

void ACVRCharacter::Input_Move(const FInputActionValue& V)
{
	if (IsIncapacitated() || !Controller) return;
	const FVector2D Axis = V.Get<FVector2D>();
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void ACVRCharacter::Input_Look(const FInputActionValue& V)
{
	const FVector2D Axis = V.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ACVRCharacter::Input_SprintStart() { Input_AimStop(); Server_SetSprinting(true); bSprinting = true; UpdateMovementSpeed(); }
void ACVRCharacter::Input_SprintStop() { Server_SetSprinting(false); bSprinting = false; UpdateMovementSpeed(); }

void ACVRCharacter::Input_AimStart()
{
	if (IsIncapacitated() || !CurrentWeapon) return;
	if (!bWeaponDrawn) Input_ToggleWeapon();
	bAiming = true;
	bSprinting = false;
	Server_SetAiming(true);
	UpdateMovementSpeed();
}

void ACVRCharacter::Input_AimStop()
{
	if (!bAiming) return;
	bAiming = false;
	Server_SetAiming(false);
	UpdateMovementSpeed();
}

void ACVRCharacter::Input_FireStart()
{
	if (IsIncapacitated() || !CurrentWeapon) return;
	if (!bWeaponDrawn) { Input_ToggleWeapon(); return; } // primer clic desenfunda
	CurrentWeapon->StartFire();
}

void ACVRCharacter::Input_FireStop()
{
	if (CurrentWeapon) CurrentWeapon->StopFire();
}

void ACVRCharacter::Input_Reload()
{
	if (CurrentWeapon && bWeaponDrawn && !IsIncapacitated()) CurrentWeapon->StartReload();
}

void ACVRCharacter::Input_ToggleWeapon()
{
	if (IsIncapacitated() || !CurrentWeapon) return;
	Server_SetWeaponDrawn(!bWeaponDrawn);
}

void ACVRCharacter::Input_NextWeapon()
{
	if (Inventory.Num() < 2 || IsIncapacitated()) return;
	const int32 Idx = (Inventory.IndexOfByKey(CurrentWeapon) + 1) % Inventory.Num();
	Server_EquipIndex(Idx);
}

void ACVRCharacter::Input_InteractStart()
{
	if (IsIncapacitated()) return;
	if (CurrentVehicle) { Server_ExitVehicle(); return; } // pasajero bajándose
	if (FocusedInteractable.IsValid()) Server_BeginInteract(FocusedInteractable.Get());
}

void ACVRCharacter::Input_InteractStop()
{
	Server_EndInteract();
}

// ---------------------------------------------------------------- RPCs

void ACVRCharacter::Server_SetSprinting_Implementation(bool bNew) { bSprinting = bNew && !bAiming; UpdateMovementSpeed(); }

void ACVRCharacter::Server_SetAiming_Implementation(bool bNew)
{
	bAiming = bNew && bWeaponDrawn && !IsIncapacitated();
	if (bAiming) bSprinting = false;
	UpdateMovementSpeed();
}

void ACVRCharacter::Server_SetWeaponDrawn_Implementation(bool bNew)
{
	if (IsIncapacitated() || !CurrentWeapon || CurrentVehicle) bNew = false;
	if (bNew == bWeaponDrawn) return;
	bWeaponDrawn = bNew;
	if (!bWeaponDrawn) bAiming = false;
	OnRep_WeaponDrawn();
	UpdateMovementSpeed();
}

void ACVRCharacter::Server_EquipIndex_Implementation(int32 Index)
{
	if (!Inventory.IsValidIndex(Index) || IsIncapacitated()) return;
	if (CurrentWeapon) CurrentWeapon->StopFire();
	CurrentWeapon = Inventory[Index];
	OnRep_CurrentWeapon();
}

void ACVRCharacter::Multicast_PlayMontage_Implementation(UAnimMontage* Montage)
{
	if (Montage && GetMesh()->GetAnimInstance()) PlayAnimMontage(Montage);
}

void ACVRCharacter::PlayMontageReplicated(UAnimMontage* Montage)
{
	if (!Montage) return;
	if (HasAuthority()) Multicast_PlayMontage(Montage);
	else PlayAnimMontage(Montage); // predicción local; el servidor lo replica al resto
}

void ACVRCharacter::OnRep_WeaponDrawn()
{
	AttachWeapons();
	if (CurrentWeapon)
	{
		PlayAnimMontage(bWeaponDrawn ? CurrentWeapon->EquipMontage : CurrentWeapon->HolsterMontage);
	}
	// Al desenfundar, el personaje gira con la cámara (estilo shooter en 3ª persona).
	GetCharacterMovement()->bOrientRotationToMovement = !bWeaponDrawn;
	bUseControllerRotationYaw = bWeaponDrawn;
}

void ACVRCharacter::OnRep_CurrentWeapon()
{
	AttachWeapons();
	if (bWeaponDrawn && CurrentWeapon) PlayAnimMontage(CurrentWeapon->EquipMontage);
}

void ACVRCharacter::AttachWeapons()
{
	for (ACVRWeapon* W : Inventory)
	{
		if (!W) continue;
		const bool bInHand = (W == CurrentWeapon) && bWeaponDrawn;
		W->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			bInHand ? W->HandSocket : W->HolsterSocket);
		// Solo el arma actual es visible enfundada; las demás van "en la mochila".
		W->SetActorHiddenInGame(W != CurrentWeapon);
	}
	// Las armas fuera de Inventory en clientes no propietarios: basta con CurrentWeapon.
	if (CurrentWeapon && !Inventory.Contains(CurrentWeapon))
	{
		CurrentWeapon->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			bWeaponDrawn ? CurrentWeapon->HandSocket : CurrentWeapon->HolsterSocket);
		CurrentWeapon->SetActorHiddenInGame(false);
	}
}

void ACVRCharacter::UpdateMovementSpeed()
{
	float Speed = WalkSpeed;
	if (bAiming) Speed = AimSpeed;
	else if (bSprinting) Speed = SprintSpeed;
	if (IsIncapacitated()) Speed = 0.f;
	GetCharacterMovement()->MaxWalkSpeed = Speed;
}

// ---------------------------------------------------------------- Tick / cámara / interacción

void ACVRCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocallyControlled())
	{
		const float Alpha = FMath::Clamp(DeltaSeconds * 12.f, 0.f, 1.f);
		CameraBoom->TargetArmLength = FMath::Lerp(CameraBoom->TargetArmLength, bAiming ? AimArmLength : DefaultArmLength, Alpha);
		FollowCamera->SetFieldOfView(FMath::Lerp(FollowCamera->FieldOfView, bAiming ? AimFOV : DefaultFOV, Alpha));
		UpdateInteractFocus();
	}
	if (HasAuthority()) TickServerInteraction(DeltaSeconds);
}

void ACVRCharacter::GetAimPoint(FVector& OutStart, FVector& OutDir) const
{
	if (IsLocallyControlled() && FollowCamera)
	{
		OutStart = FollowCamera->GetComponentLocation();
		OutDir = FollowCamera->GetForwardVector();
		// Empezar el trazo a la altura del personaje para no impactar detrás de él.
		OutStart += OutDir * FVector::DotProduct(GetActorLocation() - OutStart, OutDir);
	}
	else
	{
		OutStart = GetPawnViewLocation();
		OutDir = GetBaseAimRotation().Vector();
	}
}

bool ACVRCharacter::CanSeeActor(const AActor* Other) const
{
	if (!Other) return false;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CVRSight), false, this);
	Params.AddIgnoredActor(CurrentVehicle);
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, GetPawnViewLocation(), Other->GetActorLocation(), ECC_Visibility, Params);
	if (!bBlocked || Hit.GetActor() == Other) return true;
	const ACVRCharacter* OtherChar = Cast<ACVRCharacter>(Other);
	return OtherChar && OtherChar->GetVehicle() && Hit.GetActor() == (AActor*)OtherChar->GetVehicle();
}

void ACVRCharacter::UpdateInteractFocus()
{
	AActor* NewFocus = nullptr;
	if (!IsIncapacitated() && !CurrentVehicle)
	{
		FVector Start, Dir;
		GetAimPoint(Start, Dir);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CVRInteract), false, this);
		if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Dir * InteractTraceDistance, FQuat::Identity,
			ECC_GameTraceChannel2, FCollisionShape::MakeSphere(20.f), Params))
		{
			const ICVRInteractable* I = Cast<ICVRInteractable>(Hit.GetActor());
			if (I && I->CanInteract(this)) NewFocus = Hit.GetActor();
		}
	}
	if (NewFocus != FocusedInteractable.Get())
	{
		FocusedInteractable = NewFocus;
		const ICVRInteractable* I = Cast<ICVRInteractable>(NewFocus);
		OnInteractFocusChanged(NewFocus, I ? I->GetInteractPrompt(this) : FText::GetEmpty());
	}
}

void ACVRCharacter::Server_BeginInteract_Implementation(AActor* Target)
{
	ICVRInteractable* I = Cast<ICVRInteractable>(Target);
	if (!I || IsIncapacitated() || ActiveInteractTarget.IsValid()) return;
	if (FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > I->GetInteractRange() + InteractTraceDistance) return;
	if (!I->CanInteract(this)) return;

	InteractDuration = I->GetInteractDuration(this);
	if (InteractDuration <= 0.f)
	{
		I->OnInteractCompleted(this);
		return;
	}
	ActiveInteractTarget = Target;
	InteractElapsed = 0.f;
	InteractProgress = 0.f;
	I->OnInteractStarted(this);
}

void ACVRCharacter::Server_EndInteract_Implementation()
{
	CancelInteraction();
}

void ACVRCharacter::Server_ExitVehicle_Implementation()
{
	if (CurrentVehicle && FMath::Abs(CurrentVehicle->GetSpeedKmh()) < 30.f) CurrentVehicle->RequestExit(this);
}

void ACVRCharacter::CancelInteraction()
{
	if (ICVRInteractable* I = Cast<ICVRInteractable>(ActiveInteractTarget.Get()))
	{
		I->OnInteractCancelled(this);
	}
	ActiveInteractTarget.Reset();
	InteractProgress = 0.f;
}

void ACVRCharacter::TickServerInteraction(float DeltaSeconds)
{
	AActor* Target = ActiveInteractTarget.Get();
	ICVRInteractable* I = Cast<ICVRInteractable>(Target);
	if (!ActiveInteractTarget.IsValid()) return;

	const bool bInRange = I && FVector::Dist(Target->GetActorLocation(), GetActorLocation()) <= I->GetInteractRange() + InteractTraceDistance;
	if (!I || !bInRange || IsIncapacitated() || !I->CanInteract(this))
	{
		CancelInteraction();
		return;
	}

	InteractElapsed += DeltaSeconds;
	InteractProgress = FMath::Clamp(InteractElapsed / InteractDuration, 0.f, 1.f);
	if (InteractProgress >= 1.f)
	{
		ActiveInteractTarget.Reset();
		InteractProgress = 0.f;
		I->OnInteractCompleted(this);
	}
}

void ACVRCharacter::Server_CompleteHack_Implementation(AActor* HeistTarget)
{
	if (ACVRHeistTarget* Heist = Cast<ACVRHeistTarget>(HeistTarget))
	{
		Heist->NotifyHackCompleted(this);
	}
}

void ACVRCharacter::Client_StartHack_Implementation(AActor* HeistTarget, float TimeLimit)
{
	OnStartHackMinigame(HeistTarget, TimeLimit);
}

void ACVRCharacter::ApplyRecoil(float Pitch, float Yaw)
{
	if (IsLocallyControlled())
	{
		AddControllerPitchInput(-Pitch);
		AddControllerYawInput(Yaw);
	}
}

// ---------------------------------------------------------------- Daño, táser, caído, arresto

float ACVRCharacter::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || CharState == ECVRCharacterState::Downed || CharState == ECVRCharacterState::Cuffed) return 0.f;
	if (EventInstigator && EventInstigator != GetController() && !ACVRGameMode::AreEnemies(EventInstigator, GetController()))
	{
		return 0.f; // sin fuego amigo
	}

	ACVRPlayerState* AttackerPS = EventInstigator ? EventInstigator->GetPlayerState<ACVRPlayerState>() : nullptr;
	ACVRPlayerState* MyPS = GetPlayerState<ACVRPlayerState>();

	// Disparar a un policía da estrellas; la policía que dispara a un ladrón "limpio" es multada.
	if (AttackerPS && MyPS)
	{
		if (MyPS->GetTeam() == ECVRTeam::Police && AttackerPS->GetTeam() == ECVRTeam::Robbers)
		{
			AttackerPS->SetWantedLevel(FMath::Max(AttackerPS->GetWantedLevel(), 2));
			AttackerPS->LastSeenByPoliceTime = GetWorld()->GetTimeSeconds();
		}
		else if (MyPS->GetTeam() == ECVRTeam::Robbers && AttackerPS->GetTeam() == ECVRTeam::Police && MyPS->GetWantedLevel() == 0)
		{
			if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
			{
				GM->OnPoliceShotInnocent(Cast<ACVRCharacter>(EventInstigator->GetPawn()));
			}
			return 0.f;
		}
	}

	const bool bPoliceOnRobber = AttackerPS && MyPS && AttackerPS->GetTeam() == ECVRTeam::Police && MyPS->GetTeam() == ECVRTeam::Robbers;
	ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>();
	ACVRCharacter* AttackerChar = EventInstigator ? Cast<ACVRCharacter>(EventInstigator->GetPawn()) : nullptr;

	if (const ACVRWeapon* W = Cast<ACVRWeapon>(DamageCauser))
	{
		if (W->bStunWeapon)
		{
			Stun(W->StunDuration);
			if (bPoliceOnRobber && GM) GM->OnPoliceHitRobber(AttackerChar, this, 0.f, true);
			return 0.f;
		}
	}

	const float Applied = Health->ApplyDamage(Damage, EventInstigator);
	if (bPoliceOnRobber && GM && Applied > 0.f) GM->OnPoliceHitRobber(AttackerChar, this, Applied, false);
	return Applied;
}

void ACVRCharacter::Stun(float Duration)
{
	if (!HasAuthority() || CharState != ECVRCharacterState::Normal) return;
	SetCharacterState(ECVRCharacterState::Stunned);
	GetWorldTimerManager().SetTimer(StunTimer, [this]()
	{
		if (CharState == ECVRCharacterState::Stunned) SetCharacterState(ECVRCharacterState::Normal);
	}, Duration, false);
}

void ACVRCharacter::HandleHealthDepleted(AController* Instigator)
{
	SetCharacterState(ECVRCharacterState::Downed);
	GetWorldTimerManager().SetTimer(BleedOutTimer, [this]()
	{
		if (CharState == ECVRCharacterState::Downed)
		{
			if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->OnPlayerBledOut(this);
		}
	}, BleedOutTime, false);
}

void ACVRCharacter::SetCharacterState(ECVRCharacterState NewState)
{
	check(HasAuthority());
	if (CharState == NewState) return;
	CharState = NewState;
	if (NewState != ECVRCharacterState::Normal)
	{
		if (CurrentVehicle) CurrentVehicle->RequestExit(this);
		CancelInteraction();
		if (CurrentWeapon) CurrentWeapon->StopFire();
		bAiming = false;
		bSprinting = false;
		if (bWeaponDrawn) { bWeaponDrawn = false; OnRep_WeaponDrawn(); }
	}
	else
	{
		GetWorldTimerManager().ClearTimer(BleedOutTimer);
	}
	OnRep_CharState();
}

void ACVRCharacter::OnRep_CharState()
{
	UpdateMovementSpeed();
	if (CharState == ECVRCharacterState::Stunned) PlayAnimMontage(StunnedMontage);
	if (CharState == ECVRCharacterState::Cuffed) PlayAnimMontage(CuffedMontage);
	OnCharacterStateChanged(CharState);
}

bool ACVRCharacter::CanInteract(const ACVRCharacter* By) const
{
	if (!By || By == this || By->IsIncapacitated()) return false;
	const ECVRTeam MyTeam = GetTeam();
	const ECVRTeam TheirTeam = By->GetTeam();

	// Reanimar a un compañero caído.
	if (MyTeam == TheirTeam) return CharState == ECVRCharacterState::Downed;

	// Arresto: solo policía → ladrón buscado e indefenso (táser o caído).
	const ACVRPlayerState* PS = GetPlayerState<ACVRPlayerState>();
	return TheirTeam == ECVRTeam::Police && MyTeam == ECVRTeam::Robbers
		&& PS && PS->GetWantedLevel() > 0
		&& (CharState == ECVRCharacterState::Stunned || CharState == ECVRCharacterState::Downed);
}

FText ACVRCharacter::GetInteractPrompt(const ACVRCharacter* By) const
{
	return By && By->GetTeam() == GetTeam()
		? LOCTEXT("Revive", "Mantén [E] para reanimar")
		: LOCTEXT("Arrest", "Mantén [E] para esposar");
}

float ACVRCharacter::GetInteractDuration(const ACVRCharacter* By) const
{
	return By && By->GetTeam() == GetTeam() ? ReviveTime : ArrestTime;
}

void ACVRCharacter::OnInteractCompleted(ACVRCharacter* By)
{
	if (By->GetTeam() == GetTeam())
	{
		Health->Heal(Health->MaxHealth * 0.3f);
		SetCharacterState(ECVRCharacterState::Normal);
		if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->OnTeammateRevived(By, this);
		return;
	}
	GetWorldTimerManager().ClearTimer(StunTimer);
	SetCharacterState(ECVRCharacterState::Cuffed);
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->OnRobberArrested(this, By);
}

#undef LOCTEXT_NAMESPACE
