#include "Vehicles/CVRVehicle.h"
#include "Vehicles/CVRTrafficLane.h"
#include "Characters/CVRCharacter.h"
#include "Characters/CVRHealthComponent.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRPlayerState.h"
#include "Camera/CameraComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SplineComponent.h"
#include "EnhancedInputComponent.h"
#include "Input/CVRInputSubsystem.h"
#include "InputAction.h"
#include "Components/SpotLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "CVRVehicle"

ACVRVehicle::ACVRVehicle()
{
	PrimaryActorTick.bCanEverTick = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetMesh());
	CameraBoom->TargetArmLength = 650.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 180.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 6.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	CameraPresets.Add(FCVRCameraPreset::Make(NSLOCTEXT("CVRCamera", "ChaseFar", "Persecución lejana"), 650.f, FVector(0.f, 0.f, 180.f), 90.f));
	CameraPresets.Add(FCVRCameraPreset::Make(NSLOCTEXT("CVRCamera", "ChaseNear", "Persecución cercana"), 420.f, FVector(0.f, 0.f, 130.f), 90.f));
	CameraPresets.Add(FCVRCameraPreset::Make(NSLOCTEXT("CVRCamera", "Hood", "Capó"), 0.f, FVector::ZeroVector, 95.f, "cam_hood"));
	CameraPresets.Add(FCVRCameraPreset::Make(NSLOCTEXT("CVRCamera", "Interior", "Interior"), 0.f, FVector::ZeroVector, 80.f, "cam_interior"));

	auto MakeHeadlight = [this](const TCHAR* Name, FName Socket, float Side)
	{
		USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Name);
		L->SetupAttachment(GetMesh(), Socket);
		// Si la malla no tiene el socket, posición aproximada delante del coche.
		L->SetRelativeLocation(FVector(230.f, Side * 75.f, 70.f));
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(4000.f);
		L->SetOuterConeAngle(32.f);
		L->SetInnerConeAngle(12.f);
		L->SetCastShadows(false);
		return L;
	};
	HeadlightLeft = MakeHeadlight(TEXT("HeadlightLeft"), "light_fl", -1.f);
	HeadlightRight = MakeHeadlight(TEXT("HeadlightRight"), "light_fr", 1.f);

	Health = CreateDefaultSubobject<UCVRHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 1000.f;

	// Interactuable con el canal de interacción.
	GetMesh()->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
	GetMesh()->SetNotifyRigidBodyCollision(true);
}

void ACVRVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRVehicle, bSirenOn);
	DOREPLIFETIME(ACVRVehicle, bLightsOn);
	DOREPLIFETIME(ACVRVehicle, bWrecked);
	DOREPLIFETIME(ACVRVehicle, Look);
	DOREPLIFETIME(ACVRVehicle, Driver);
	DOREPLIFETIME(ACVRVehicle, Passengers);
}

void ACVRVehicle::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		GetMesh()->OnComponentHit.AddDynamic(this, &ACVRVehicle::OnMeshHit);
		Health->OnHealthDepleted.AddDynamic(this, &ACVRVehicle::OnHealthDepleted);
	}
	OnRep_Look();
}

float ACVRVehicle::GetSpeedKmh() const
{
	return GetVehicleMovementComponent() ? GetVehicleMovementComponent()->GetForwardSpeed() * 0.036f : 0.f;
}

// ------------------------------------------------------------ entrar / salir

bool ACVRVehicle::CanInteract(const ACVRCharacter* By) const
{
	if (!By || bWrecked || By->GetVehicle()) return false;
	if (!Driver) return true;
	// Pasajero: solo con el mismo equipo que el conductor.
	return Passengers.Num() < FMath::Min(MaxPassengers, SeatSockets.Num() - 1) && Driver->GetTeam() == By->GetTeam();
}

FText ACVRVehicle::GetInteractPrompt(const ACVRCharacter* By) const
{
	if (Driver) return LOCTEXT("Passenger", "Subir como pasajero");
	if (GetInteractDuration(By) > 0.f) return LOCTEXT("Force", "Forzar el vehículo");
	return LOCTEXT("Drive", "Conducir");
}

float ACVRVehicle::GetInteractDuration(const ACVRCharacter* By) const
{
	if (Driver || !By) return 0.f;
	const bool bTeamAllowed = OwnerTeam == ECVRTeam::None || OwnerTeam == By->GetTeam();
	// Coche personal: el dueño y sus compañeros de equipo entran sin forzar.
	const ACVRPlayerState* OwnerPS = Cast<ACVRPlayerState>(OwnerPlayer.Get());
	const bool bOwnerAllowed = !OwnerPS || OwnerPS == By->GetPlayerState() || OwnerPS->GetTeam() == By->GetTeam();
	return bTeamAllowed && bOwnerAllowed ? 0.f : ForceEntryTime;
}

void ACVRVehicle::OnInteractCompleted(ACVRCharacter* By)
{
	if (!CanInteract(By)) return;

	if (!Driver)
	{
		const bool bForced = GetInteractDuration(By) > 0.f;
		const bool bCarjack = CurrentLane != nullptr; // tráfico IA en marcha
		SetTrafficLane(nullptr);

		// Robar coches es delito para los ladrones.
		if (By->GetTeam() == ECVRTeam::Robbers && (bForced || bCarjack))
		{
			if (ACVRPlayerState* PS = By->GetPlayerState<ACVRPlayerState>())
			{
				PS->SetWantedLevel(FMath::Max(PS->GetWantedLevel(), OwnerTeam == ECVRTeam::Police ? 2 : 1));
			}
			if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
			{
				GM->RaisePoliceAlert(OwnerTeam == ECVRTeam::Police ? LOCTEXT("PoliceCarStolen", "Patrulla robada")
					: LOCTEXT("CarStolen", "Robo de vehículo"), GetActorLocation(), OwnerTeam == ECVRTeam::Police ? 3 : 1, this);
			}
		}

		AController* C = By->GetController();
		SeatCharacter(By, 0);
		Driver = By;
		if (C)
		{
			C->UnPossess();
			C->Possess(this);
		}
		return;
	}

	Passengers.Add(By);
	SeatCharacter(By, Passengers.Num());
	if (APlayerController* PC = Cast<APlayerController>(By->GetController()))
	{
		PC->SetViewTargetWithBlend(this, 0.4f);
	}
}

void ACVRVehicle::SeatCharacter(ACVRCharacter* C, int32 SeatIndex)
{
	C->SetVehicle(this);
	C->GetCharacterMovement()->DisableMovement();
	C->SetActorEnableCollision(false);
	C->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		SeatSockets.IsValidIndex(SeatIndex) ? SeatSockets[SeatIndex] : NAME_None);
}

void ACVRVehicle::UnseatCharacter(ACVRCharacter* C)
{
	const int32 Seat = C == Driver ? 0 : Passengers.IndexOfByKey(C) + 1;
	C->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	C->SetActorLocation(FindExitLocation(Seat), false, nullptr, ETeleportType::TeleportPhysics);
	C->SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	C->SetActorEnableCollision(true);
	C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	C->SetVehicle(nullptr);
}

FVector ACVRVehicle::FindExitLocation(int32 SeatIndex) const
{
	const bool bLeft = SeatIndex % 2 == 0;
	const FVector Side = GetActorRightVector() * (bLeft ? -1.f : 1.f);
	const FVector Candidates[] = {
		GetActorLocation() + Side * 220.f + FVector(0, 0, 100),
		GetActorLocation() - Side * 220.f + FVector(0, 0, 100),
		GetActorLocation() + FVector(0, 0, 250),
	};
	for (const FVector& P : Candidates)
	{
		if (!GetWorld()->OverlapAnyTestByChannel(P, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 90.f)))
		{
			return P;
		}
	}
	return Candidates[2];
}

void ACVRVehicle::RequestExit(ACVRCharacter* C)
{
	if (!HasAuthority() || !C) return;
	if (C == Driver)
	{
		AController* Ctrl = GetController();
		UnseatCharacter(C);
		Driver = nullptr;
		bSirenOn = false;
		OnRep_Siren();
		if (UChaosVehicleMovementComponent* Move = GetVehicleMovementComponent())
		{
			Move->SetThrottleInput(0.f);
			Move->SetHandbrakeInput(true);
		}
		if (Ctrl)
		{
			Ctrl->UnPossess();
			Ctrl->Possess(C);
		}
	}
	else if (Passengers.Contains(C))
	{
		UnseatCharacter(C);
		Passengers.Remove(C);
		if (APlayerController* PC = Cast<APlayerController>(C->GetController())) PC->SetViewTargetWithBlend(C, 0.3f);
	}
}

void ACVRVehicle::EjectAll()
{
	TArray<ACVRCharacter*> All;
	for (ACVRCharacter* P : Passengers) All.Add(P);
	for (ACVRCharacter* P : All) RequestExit(P);
	if (Driver) RequestExit(Driver);
}

void ACVRVehicle::ReseatPassengers()
{
	for (int32 i = 0; i < Passengers.Num(); ++i)
	{
		if (Passengers[i]) SeatCharacter(Passengers[i], i + 1);
	}
}

void ACVRVehicle::RequestChangeSeat(ACVRCharacter* C)
{
	if (!HasAuthority() || !C || bWrecked || FMath::Abs(GetSpeedKmh()) > 10.f) return;

	if (C == Driver)
	{
		if (Passengers.Num() >= FMath::Min(MaxPassengers, SeatSockets.Num() - 1)) return;
		AController* Ctrl = GetController();
		Driver = nullptr;
		Passengers.Add(C);
		ReseatPassengers();
		if (UChaosVehicleMovementComponent* Move = GetVehicleMovementComponent())
		{
			Move->SetThrottleInput(0.f);
			Move->SetHandbrakeInput(true);
		}
		if (Ctrl)
		{
			Ctrl->UnPossess();
			Ctrl->Possess(C);
			if (APlayerController* PC = Cast<APlayerController>(Ctrl)) PC->SetViewTargetWithBlend(this, 0.3f);
		}
	}
	else if (Passengers.Contains(C) && !Driver)
	{
		AController* Ctrl = C->GetController();
		Passengers.Remove(C);
		ReseatPassengers();
		Driver = C;
		SeatCharacter(C, 0);
		if (Ctrl)
		{
			Ctrl->UnPossess();
			Ctrl->Possess(this);
		}
	}
}

// ------------------------------------------------------------ input

void ACVRVehicle::PawnClientRestart()
{
	Super::PawnClientRestart();
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (UCVRInputSubsystem* In = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UCVRInputSubsystem>() : nullptr)
	{
		In->ActivateContext(ECVRInputContext::Vehicle);
	}
	ApplyCameraPreset();
}

void ACVRVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EIC = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	const APlayerController* PC = Cast<APlayerController>(GetController());
	UCVRInputSubsystem* In = PC && PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UCVRInputSubsystem>() : nullptr;
	if (!In) return;

	using E = ETriggerEvent;
	EIC->BindAction(In->GetAction("Throttle"), E::Triggered, this, &ACVRVehicle::Input_Throttle);
	EIC->BindAction(In->GetAction("Throttle"), E::Completed, this, &ACVRVehicle::Input_Throttle);
	EIC->BindAction(In->GetAction("Brake"), E::Triggered, this, &ACVRVehicle::Input_Brake);
	EIC->BindAction(In->GetAction("Brake"), E::Completed, this, &ACVRVehicle::Input_Brake);
	EIC->BindAction(In->GetAction("Steer"), E::Triggered, this, &ACVRVehicle::Input_Steer);
	EIC->BindAction(In->GetAction("Steer"), E::Completed, this, &ACVRVehicle::Input_Steer);
	EIC->BindAction(In->GetAction("Handbrake"), E::Started, this, &ACVRVehicle::Input_HandbrakeOn);
	EIC->BindAction(In->GetAction("Handbrake"), E::Completed, this, &ACVRVehicle::Input_HandbrakeOff);
	EIC->BindAction(In->GetAction("Look"), E::Triggered, this, &ACVRVehicle::Input_Look);
	EIC->BindAction(In->GetAction("Exit"), E::Started, this, &ACVRVehicle::Input_Exit);
	EIC->BindAction(In->GetAction("Siren"), E::Started, this, &ACVRVehicle::Input_Siren);
	EIC->BindAction(In->GetAction("Lights"), E::Started, this, &ACVRVehicle::Input_Lights);
	EIC->BindAction(In->GetAction("Horn"), E::Started, this, &ACVRVehicle::Input_Horn);
	EIC->BindAction(In->GetAction("Camera"), E::Started, this, &ACVRVehicle::Input_Camera);
	EIC->BindAction(In->GetAction("ChangeSeat"), E::Started, this, &ACVRVehicle::Input_ChangeSeat);
}

void ACVRVehicle::Input_Lights() { Server_ToggleLights(); }
void ACVRVehicle::Input_Horn() { Server_Horn(); }
void ACVRVehicle::Input_ChangeSeat() { Server_ChangeSeat(); }

void ACVRVehicle::Input_Camera()
{
	if (CameraPresets.Num() == 0) return;
	CameraPresetIndex = (CameraPresetIndex + 1) % CameraPresets.Num();
	ApplyCameraPreset();
}

void ACVRVehicle::ApplyCameraPreset()
{
	if (CameraPresets.Num() == 0) return;
	const FCVRCameraPreset& P = CameraPresets[FMath::Clamp(CameraPresetIndex, 0, CameraPresets.Num() - 1)];
	const bool bSocket = !P.AttachSocket.IsNone() && GetMesh()->DoesSocketExist(P.AttachSocket);
	if (bSocket)
	{
		// Cámara fija en el coche (capó / interior), girando con el vehículo.
		Camera->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, P.AttachSocket);
		Camera->bUsePawnControlRotation = false;
	}
	else
	{
		Camera->AttachToComponent(CameraBoom, FAttachmentTransformRules::SnapToTargetNotIncludingScale, USpringArmComponent::SocketName);
		Camera->bUsePawnControlRotation = false;
		CameraBoom->TargetArmLength = P.ArmLength > 0.f ? P.ArmLength : 650.f;
		CameraBoom->SocketOffset = P.SocketOffset;
	}
	Camera->SetFieldOfView(P.FOV);
}

void ACVRVehicle::Server_ToggleLights_Implementation()
{
	if (!Driver) return;
	bLightsOn = !bLightsOn;
	OnRep_Lights();
}

void ACVRVehicle::OnRep_Lights()
{
	const float Intensity = bLightsOn ? 50000.f : 0.f; // lúmenes aprox. (unidades por defecto de UE5)
	HeadlightLeft->SetIntensity(Intensity);
	HeadlightRight->SetIntensity(Intensity);
	OnLightsChanged(bLightsOn);
}

void ACVRVehicle::Server_Horn_Implementation()
{
	if (Driver) Multicast_Horn();
}

void ACVRVehicle::Multicast_Horn_Implementation()
{
	if (HornSound) UGameplayStatics::PlaySoundAtLocation(this, HornSound, GetActorLocation());
}

void ACVRVehicle::Server_ChangeSeat_Implementation()
{
	RequestChangeSeat(Driver);
}

// Chaos replica las entradas del conductor al servidor por sí mismo.
void ACVRVehicle::Input_Throttle(const FInputActionValue& V) { if (!bWrecked) GetVehicleMovementComponent()->SetThrottleInput(V.Get<float>()); }
void ACVRVehicle::Input_Brake(const FInputActionValue& V) { GetVehicleMovementComponent()->SetBrakeInput(V.Get<float>()); }
void ACVRVehicle::Input_Steer(const FInputActionValue& V) { GetVehicleMovementComponent()->SetSteeringInput(V.Get<float>()); }
void ACVRVehicle::Input_HandbrakeOn() { GetVehicleMovementComponent()->SetHandbrakeInput(true); }
void ACVRVehicle::Input_HandbrakeOff() { GetVehicleMovementComponent()->SetHandbrakeInput(false); }

void ACVRVehicle::Input_Look(const FInputActionValue& V)
{
	const FVector2D A = V.Get<FVector2D>();
	AddControllerYawInput(A.X);
	AddControllerPitchInput(A.Y);
}

void ACVRVehicle::Input_Exit() { Server_Exit(); }
void ACVRVehicle::Input_Siren() { if (bHasSiren) Server_ToggleSiren(); }

void ACVRVehicle::Server_Exit_Implementation()
{
	// Solo se puede bajar a velocidad baja (evita saltar en marcha para escapar).
	if (FMath::Abs(GetSpeedKmh()) > 30.f) return;
	RequestExit(Driver);
}

void ACVRVehicle::Server_ToggleSiren_Implementation()
{
	if (!bHasSiren || !Driver || Driver->GetTeam() != ECVRTeam::Police) return;
	bSirenOn = !bSirenOn;
	OnRep_Siren();
}

void ACVRVehicle::OnRep_Siren() { OnSirenChanged(bSirenOn); }

// ------------------------------------------------------------ daños

void ACVRVehicle::OnMeshHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Impulse = NormalImpulse.Size();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Impulse < MinImpulseForDamage || Now - LastDamageTime < 0.2f) return;
	LastDamageTime = Now;

	const float Dmg = (Impulse - MinImpulseForDamage) * CollisionDamageScale;
	AController* Inst = nullptr;
	if (const ACVRVehicle* OtherV = Cast<ACVRVehicle>(OtherActor)) Inst = OtherV->GetController();
	Health->ApplyDamage(Dmg, Inst);
	Multicast_Damaged(Health->GetHealthPercent(), Hit.ImpactPoint);

	// Atropellos y embestidas: daño a peatones/jugadores a pie.
	if (ACharacter* Ch = Cast<ACharacter>(OtherActor))
	{
		const float Speed = FMath::Abs(GetSpeedKmh());
		if (Speed > 25.f)
		{
			Ch->TakeDamage(Speed * 0.8f, FDamageEvent(), GetController(), this);
		}
	}
}

float ACVRVehicle::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// Los disparos dañan el vehículo (los neumáticos/ocupantes se gestionan en BP por hueso impactado).
	const float Applied = Health->ApplyDamage(Damage * 0.5f, EventInstigator);
	if (Applied > 0.f)
	{
		FVector Point = GetActorLocation();
		if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
		{
			Point = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.ImpactPoint;
		}
		Multicast_Damaged(Health->GetHealthPercent(), Point);
	}
	return Applied;
}

void ACVRVehicle::Multicast_Damaged_Implementation(float HealthPercent, FVector_NetQuantize Point)
{
	OnVehicleDamaged(HealthPercent, Point);
}

void ACVRVehicle::OnHealthDepleted(AController* Instigator)
{
	TArray<ACVRCharacter*> Occupants;
	if (Driver) Occupants.Add(Driver);
	for (ACVRCharacter* P : Passengers) Occupants.Add(P);

	EjectAll();
	for (ACVRCharacter* C : Occupants)
	{
		C->TakeDamage(WreckOccupantDamage, FDamageEvent(), Instigator, this);
	}
	bWrecked = true;
	SetTrafficLane(nullptr);
	OnRep_Wrecked();
	SetLifeSpan(60.f);
}

void ACVRVehicle::OnRep_Wrecked()
{
	if (bWrecked) OnVehicleWrecked();
}

// ------------------------------------------------------------ personalización

void ACVRVehicle::ApplyLook(const FCVRVehicleLook& NewLook)
{
	Look = NewLook;
	Health->MaxHealth = 1000.f * (1.f + 0.35f * Look.ArmorLevel);
	Health->ResetHealth();
	OnRep_Look();
}

void ACVRVehicle::OnRep_Look()
{
	if (UMaterialInstanceDynamic* MID = GetMesh()->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue("BodyColor", Look.PaintColor);
	}
	if (auto* Wheeled = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		if (BaseEngineTorque <= 0.f) BaseEngineTorque = Wheeled->EngineSetup.MaxTorque;
		Wheeled->SetMaxEngineTorque(BaseEngineTorque * (1.f + 0.15f * Look.EngineLevel));
	}
	OnLookApplied(Look);
}

// ------------------------------------------------------------ tráfico IA

void ACVRVehicle::SetTrafficLane(ACVRTrafficLane* Lane)
{
	CurrentLane = Lane;
	if (Lane)
	{
		LaneDistance = Lane->Spline->GetDistanceAlongSplineAtSplineInputKey(
			Lane->Spline->FindInputKeyClosestToWorldLocation(GetActorLocation()));
	}
	else if (GetVehicleMovementComponent() && !Driver)
	{
		GetVehicleMovementComponent()->SetThrottleInput(0.f);
		GetVehicleMovementComponent()->SetSteeringInput(0.f);
		GetVehicleMovementComponent()->SetHandbrakeInput(true);
	}
}

void ACVRVehicle::PanicStop(float Seconds)
{
	PanicUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

void ACVRVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !Driver && CurrentLane && !bWrecked) TickAIDriving(DeltaSeconds);
}

void ACVRVehicle::TickAIDriving(float DeltaSeconds)
{
	UChaosVehicleMovementComponent* Move = GetVehicleMovementComponent();
	USplineComponent* Spline = CurrentLane->Spline;
	const float Length = Spline->GetSplineLength();

	// Avanzar el cursor por el carril según la posición real del coche.
	const float Key = Spline->FindInputKeyClosestToWorldLocation(GetActorLocation());
	LaneDistance = Spline->GetDistanceAlongSplineAtSplineInputKey(Key);

	if (LaneDistance > Length - 150.f)
	{
		if (ACVRTrafficLane* Next = CurrentLane->PickNext())
		{
			CurrentLane = Next;
			LaneDistance = 0.f;
			Spline = Next->Spline;
		}
		else
		{
			SetTrafficLane(nullptr);
			return;
		}
	}

	const FVector Target = Spline->GetLocationAtDistanceAlongSpline(FMath::Min(LaneDistance + AILookAhead, Spline->GetSplineLength()), ESplineCoordinateSpace::World);
	const FVector Local = GetActorTransform().InverseTransformPosition(Target);
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	Move->SetSteeringInput(FMath::Clamp(Angle / 35.f, -1.f, 1.f));

	// Velocidad objetivo: límite del carril, más lento en curvas.
	float TargetKmh = CurrentLane->SpeedLimitKmh * FMath::Lerp(1.f, 0.4f, FMath::Clamp(FMath::Abs(Angle) / 45.f, 0.f, 1.f));

	// Obstáculo delante (coche, peatón, jugador): frenar.
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(CVRTraffic), false, this);
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 250.f + FVector(0, 0, 60);
	const float CheckDist = 300.f + FMath::Abs(GetSpeedKmh()) * 25.f;
	if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + GetActorForwardVector() * CheckDist, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(90.f), P))
	{
		TargetKmh = 0.f;
	}
	if (GetWorld()->GetTimeSeconds() < PanicUntil) TargetKmh = 0.f;

	const float Speed = GetSpeedKmh();
	if (Speed < TargetKmh - 2.f)
	{
		Move->SetThrottleInput(FMath::Clamp((TargetKmh - Speed) / 20.f, 0.2f, 1.f));
		Move->SetBrakeInput(0.f);
	}
	else
	{
		Move->SetThrottleInput(0.f);
		Move->SetBrakeInput(FMath::Clamp((Speed - TargetKmh) / 15.f, 0.f, 1.f));
	}
	Move->SetHandbrakeInput(false);
}

#undef LOCTEXT_NAMESPACE
