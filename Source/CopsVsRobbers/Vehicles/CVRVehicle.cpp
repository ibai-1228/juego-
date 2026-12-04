#include "Vehicles/CVRVehicle.h"
#include "GameFramework/PlayerState.h"
#include "Vehicles/CVRTrafficLane.h"
#include "World/CVRTrafficLight.h"
#include "EngineUtils.h"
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
#include "Catalog/CVRCatalogSubsystem.h"
#include "ChaosVehicleWheel.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

	EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
	EngineAudio->SetupAttachment(GetMesh());
	EngineAudio->bAutoActivate = false;
	SirenAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("SirenAudio"));
	SirenAudio->SetupAttachment(GetMesh());
	SirenAudio->bAutoActivate = false;

	auto MakeSirenLight = [this](const TCHAR* Name, FName Socket, float Side, const FLinearColor& Color)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
		L->SetupAttachment(GetMesh(), Socket);
		L->SetRelativeLocation(FVector(-10.f, Side * 45.f, 160.f));  // techo, si no hay socket
		L->SetLightColor(Color);
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(1500.f);
		L->SetCastShadows(false);
		return L;
	};
	SirenLightRed = MakeSirenLight(TEXT("SirenLightRed"), "siren_l", -1.f, FLinearColor(1.f, 0.05f, 0.05f));
	SirenLightBlue = MakeSirenLight(TEXT("SirenLightBlue"), "siren_r", 1.f, FLinearColor(0.05f, 0.2f, 1.f));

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
	DOREPLIFETIME(ACVRVehicle, ArchetypeId);
	DOREPLIFETIME(ACVRVehicle, Config);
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
	// Blueprints derivados de plantillas pueden traer su propia cámara: se usa siempre la nuestra (tecla C).
	TArray<UCameraComponent*> Cameras;
	GetComponents<UCameraComponent>(Cameras);
	for (UCameraComponent* Cam : Cameras) { if (Cam != Camera) Cam->SetActive(false); }

	if (HasAuthority() && ArchetypeId.IsNone() && !InitialArchetype.IsNone()) ApplyArchetype(InitialArchetype);
	else RecomputeAndApply();
	if (Health) Health->ResetHealth();
	if (EngineAudio->Sound) EngineAudio->Play();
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
		// Un jugador al volante: la patrulla deja de ser IA.
		PursuitTarget.Reset();
		bNPCPolice = false;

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
		Multicast_Door();
		SeatCharacter(By, 0);
		Driver = By;
		if (C)
		{
			C->UnPossess();
			C->Possess(this);
		}
		return;
	}

	Multicast_Door();
	Passengers.Add(By);
	SeatCharacter(By, Passengers.Num());
	if (APlayerController* PC = Cast<APlayerController>(By->GetController()))
	{
		PC->SetViewTargetWithBlend(this, 0.4f);
	}
}

void ACVRVehicle::SeatCharacter(ACVRCharacter* C, int32 SeatIndex)
{
	const FName Socket = SeatSockets.IsValidIndex(SeatIndex) ? SeatSockets[SeatIndex] : NAME_None;
	C->SetVehicle(this);
	C->GetCharacterMovement()->DisableMovement();
	C->SetActorEnableCollision(false);
	C->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	// Sin socket de asiento (modelos provisionales) el ocupante se oculta en lugar de atravesar la carrocería.
	C->SetActorHiddenInGame(Socket.IsNone() || !GetMesh()->DoesSocketExist(Socket));
}

void ACVRVehicle::UnseatCharacter(ACVRCharacter* C)
{
	const int32 Seat = C == Driver ? 0 : Passengers.IndexOfByKey(C) + 1;
	C->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	C->SetActorLocation(FindExitLocation(Seat), false, nullptr, ETeleportType::TeleportPhysics);
	C->SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	C->SetActorEnableCollision(true);
	C->SetActorHiddenInGame(false);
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

void ACVRVehicle::Multicast_Door_Implementation()
{
	if (DoorSound) UGameplayStatics::PlaySoundAtLocation(this, DoorSound, GetActorLocation());
}

void ACVRVehicle::RequestExit(ACVRCharacter* C)
{
	if (!HasAuthority() || !C) return;
	if (C == Driver || Passengers.Contains(C)) Multicast_Door();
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
void ACVRVehicle::Input_Throttle(const FInputActionValue& V)
{
	if (bWrecked) return;
	// Limitador: la velocidad punta depende del modelo y de sus mejoras.
	const bool bAtTopSpeed = Tuning.TopSpeedKmh > 0.0 && GetSpeedKmh() >= Tuning.TopSpeedKmh;
	GetVehicleMovementComponent()->SetThrottleInput(bAtTopSpeed ? 0.f : V.Get<float>());
}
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

void ACVRVehicle::OnRep_Siren()
{
	if (bSirenOn && SirenAudio->Sound) SirenAudio->Play();
	if (!bSirenOn) SirenAudio->Stop();
	if (!bSirenOn)
	{
		SirenLightRed->SetIntensity(0.f);
		SirenLightBlue->SetIntensity(0.f);
	}
	OnSirenChanged(bSirenOn);
}

// ------------------------------------------------------------ daños

void ACVRVehicle::OnMeshHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Impulse = NormalImpulse.Size();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Impulse < MinImpulseForDamage || Now - LastDamageTime < 0.2f) return;
	LastDamageTime = Now;

	const float Dmg = (Impulse - MinImpulseForDamage) * CollisionDamageScale * float(Tuning.CollisionDamageScale);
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

void ACVRVehicle::OnHealthDepleted(AController* DamageInstigator)
{
	TArray<ACVRCharacter*> Occupants;
	if (Driver) Occupants.Add(Driver);
	for (ACVRCharacter* P : Passengers) Occupants.Add(P);

	EjectAll();
	for (ACVRCharacter* C : Occupants)
	{
		C->TakeDamage(WreckOccupantDamage, FDamageEvent(), DamageInstigator, this);
	}
	bWrecked = true;
	PursuitTarget.Reset();
	SetTrafficLane(nullptr);
	OnRep_Wrecked();
	SetLifeSpan(60.f);
}

void ACVRVehicle::OnRep_Wrecked()
{
	if (!bWrecked) return;
	EngineAudio->Stop();
	SirenAudio->Stop();
	OnVehicleWrecked();
}

APlayerState* ACVRVehicle::GetOwnerPlayer() const
{
	return OwnerPlayer.Get();
}

void ACVRVehicle::SetOwnerPlayer(APlayerState* PS)
{
	OwnerPlayer = PS;
}

// ------------------------------------------------------------ modelo, mejoras y personalización

void ACVRVehicle::ApplyArchetype(FName VehicleId)
{
	check(HasAuthority());
	ArchetypeId = VehicleId;
	if (const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this))
	{
		if (const FCVRShopItem* Item = Catalog->FindItem(VehicleId))
		{
			OwnerTeam = Item->Team;
			bHasSiren = UCVRCatalogSubsystem::Stat(*Item, "HasSiren", 0.f) > 0.f;
			MaxPassengers = FMath::Clamp(FMath::RoundToInt(UCVRCatalogSubsystem::Stat(*Item, "Seats", 4.f)) - 1, 0, SeatSockets.Num() - 1);
		}
	}
	RecomputeAndApply();
	Health->ResetHealth();
}

void ACVRVehicle::ApplyConfig(const FCVRVehicleConfig& NewConfig)
{
	check(HasAuthority());
	if (bWrecked) return;
	const float HealthFraction = Health->GetHealthPercent();
	Config = NewConfig;
	RecomputeAndApply();
	// Instalar blindaje no "cura" ni "daña" el coche: se conserva el porcentaje.
	Health->ResetHealth();
	Health->ApplyDamage(Health->MaxHealth * (1.f - HealthFraction), nullptr);
}

void ACVRVehicle::OnRep_Config()
{
	RecomputeAndApply();
}

void ACVRVehicle::RecomputeAndApply()
{
	CVR::FVehicleBaseStats Base;
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	if (!Catalog || !Catalog->GetVehicleBaseStats(ArchetypeId, Base))
	{
		Base.TorqueNm = DefaultStats.TorqueNm;
		Base.TopSpeedKmh = DefaultStats.TopSpeedKmh;
		Base.MassKg = DefaultStats.MassKg;
		Base.BrakeTorque = DefaultStats.BrakeTorque;
		Base.TireGrip = DefaultStats.TireGrip;
		Base.DragCoefficient = DefaultStats.DragCoefficient;
		Base.Durability = DefaultStats.Durability;
		Base.Stability = DefaultStats.Stability;
	}
	Tuning = CVR::ComputeTuning(Base, UCVRCatalogSubsystem::ToUpgrades(Config));
	Health->MaxHealth = float(Tuning.MaxHealth);
	ApplyPhysics();
	ApplyVisuals();
	OnConfigApplied(Config);
}

void ACVRVehicle::ApplyPhysics()
{
	auto* Move = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	if (!Move) return;

	Move->SetMaxEngineTorque(float(Tuning.TorqueNm));
	Move->SetDragCoefficient(float(Tuning.DragCoefficient));
	GetMesh()->SetMassOverrideInKg(NAME_None, float(Tuning.MassKg), true);

	// El agarre de fábrica de cada rueda (definido en su clase) se multiplica por el de las mejoras.
	if (BaseWheelFriction.Num() != Move->Wheels.Num())
	{
		BaseWheelFriction.Reset();
		for (const UChaosVehicleWheel* W : Move->Wheels) BaseWheelFriction.Add(W ? W->FrictionForceMultiplier : 2.f);
	}
	for (int32 i = 0; i < Move->Wheels.Num(); ++i)
	{
		Move->SetWheelMaxBrakeTorque(i, float(Tuning.BrakeTorque));
		Move->SetWheelFrictionMultiplier(i, BaseWheelFriction[i] * float(Tuning.TireGrip));
	}
	bDrifting = false;
}

void ACVRVehicle::ApplyVisuals()
{
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	const FCVRShopItem* Paint = Catalog ? Catalog->FindItem(Config.Paint) : nullptr;
	const FCVRShopItem* Rims = Catalog ? Catalog->FindItem(Config.Rims) : nullptr;

	// Parámetros que debe exponer el material del coche: BodyColor y RimColor.
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = GetMesh()->CreateAndSetMaterialInstanceDynamic(i))
		{
			if (Paint) MID->SetVectorParameterValue("BodyColor", Paint->Color);
			if (Rims) MID->SetVectorParameterValue("RimColor", Rims->Color);
		}
	}

	// Accesorios: malla estática del catálogo en su socket.
	for (UStaticMeshComponent* C : CosmeticComponents) { if (C) C->DestroyComponent(); }
	CosmeticComponents.Reset();
	for (const FName& Id : Config.Cosmetics)
	{
		const FCVRShopItem* Item = Catalog ? Catalog->FindItem(Id) : nullptr;
		UStaticMesh* CosmeticMesh = Item ? Cast<UStaticMesh>(Item->PreviewAsset.LoadSynchronous()) : nullptr;
		if (!CosmeticMesh || !GetMesh()->DoesSocketExist(Item->AttachSocket)) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(CosmeticMesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(GetMesh(), Item->AttachSocket);
		C->RegisterComponent();
		CosmeticComponents.Add(C);
	}
}

void ACVRVehicle::TickDrivingAssists(float DeltaSeconds)
{
	auto* Move = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	UPrimitiveComponent* Body = GetMesh();
	if (!Move || !Body || !Body->IsSimulatingPhysics()) return;

	// Estabilidad (suspensión): par que contrarresta el balanceo y evita vuelcos fáciles.
	const FVector Forward = GetActorForwardVector();
	const float RollRad = FMath::DegreesToRadians(GetActorRotation().Roll);
	const float RollRate = FVector::DotProduct(Body->GetPhysicsAngularVelocityInRadians(), Forward);
	const float Gain = float(Tuning.AntiRollStrength);
	if (FMath::Abs(RollRad) < FMath::DegreesToRadians(70.f)) // volcado del todo: no se "endereza" solo
	{
		Body->AddTorqueInRadians(-Forward * (RollRad * 3.f + RollRate * 1.2f) * Gain, NAME_None, true);
	}

	// Derrape: con freno de mano y velocidad, las ruedas traseras pierden agarre.
	const bool bWantDrift = Move->GetHandbrakeInput() && FMath::Abs(GetSpeedKmh()) > 40.f;
	if (bWantDrift != bDrifting && BaseWheelFriction.Num() == Move->Wheels.Num())
	{
		bDrifting = bWantDrift;
		for (int32 i = 0; i < Move->Wheels.Num(); ++i)
		{
			const UChaosVehicleWheel* W = Move->Wheels[i];
			if (W && W->AxleType == EAxleType::Rear)
			{
				Move->SetWheelFrictionMultiplier(i, BaseWheelFriction[i] * float(Tuning.TireGrip) * (bDrifting ? DriftRearGrip : 1.f));
			}
		}
	}
}

void ACVRVehicle::TickAudioAndLights(float DeltaSeconds)
{
	if (auto* Move = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent()))
	{
		if (EngineAudio->IsPlaying())
		{
			const float MaxRPM = FMath::Max(Move->GetEngineMaxRotationSpeed(), 1.f);
			EngineAudio->SetFloatParameter("RPM", FMath::Clamp(Move->GetEngineRotationSpeed() / MaxRPM, 0.f, 1.f));
			EngineAudio->SetFloatParameter("Throttle", Move->GetThrottleInput());
			EngineAudio->SetFloatParameter("SpeedKmh", FMath::Abs(GetSpeedKmh()));
		}
	}

	if (bSirenOn)
	{
		// Rojo y azul alternos a 2,5 Hz.
		SirenFlashTime += DeltaSeconds;
		const bool bRedPhase = FMath::Fmod(SirenFlashTime * 2.5f, 1.f) < 0.5f;
		SirenLightRed->SetIntensity(bRedPhase ? 30000.f : 0.f);
		SirenLightBlue->SetIntensity(bRedPhase ? 0.f : 30000.f);
	}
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
	if (HasAuthority() && !Driver && !bWrecked)
	{
		if (IsPursuing()) TickPolicePursuit(DeltaSeconds);
		else if (CurrentLane) TickAIDriving(DeltaSeconds);
	}
	// La física se simula en el servidor y en el cliente que conduce: ambos aplican las mismas ayudas.
	if (!bWrecked && (HasAuthority() || IsLocallyControlled())) TickDrivingAssists(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer) TickAudioAndLights(DeltaSeconds);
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

	// Ante una sirena por detrás: apartarse a la derecha y casi parar.
	const bool bYield = ShouldYieldToSiren();
	FVector Target = Spline->GetLocationAtDistanceAlongSpline(FMath::Min(LaneDistance + AILookAhead, Spline->GetSplineLength()), ESplineCoordinateSpace::World);
	if (bYield) Target += GetActorRightVector() * 350.f;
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
	if (bYield) TargetKmh = FMath::Min(TargetKmh, 12.f);

	// Semáforo al final del carril: en rojo o ámbar se para antes del cruce (salvo si ya está encima).
	const float ToEnd = Length - LaneDistance;
	if (CurrentLane->EndLight && ToEnd < 1800.f && ToEnd > 350.f && !CurrentLane->EndLight->IsGreenFor(CurrentLane->bAlongX))
	{
		TargetKmh = FMath::Min(TargetKmh, FMath::Max(0.f, (ToEnd - 500.f) / 60.f));
	}

	ApplyDriveInputs(TargetKmh, FMath::Clamp(Angle / 35.f, -1.f, 1.f));
}

void ACVRVehicle::ApplyDriveInputs(float TargetKmh, float Steer, bool bReverse)
{
	UChaosVehicleMovementComponent* Move = GetVehicleMovementComponent();
	Move->SetSteeringInput(Steer);
	Move->SetHandbrakeInput(false);
	if (bReverse)
	{
		// Marcha atrás: Chaos usa el freno como marcha atrás cuando el coche está parado.
		Move->SetThrottleInput(0.f);
		Move->SetBrakeInput(1.f);
		return;
	}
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
}

bool ACVRVehicle::ShouldYieldToSiren() const
{
	if (bNPCPolice) return false;
	for (TActorIterator<ACVRVehicle> It(GetWorld()); It; ++It)
	{
		const ACVRVehicle* Other = *It;
		if (Other == this || !Other->IsSirenOn()) continue;
		const FVector To = Other->GetActorLocation() - GetActorLocation();
		if (To.SizeSquared() > FMath::Square(4000.f)) continue;
		// Solo si viene por detrás.
		if (FVector::DotProduct(GetActorForwardVector(), To.GetSafeNormal()) < -0.2f) return true;
	}
	return false;
}

// ------------------------------------------------------------ patrulla IA

bool ACVRVehicle::CanSeePawn(const APawn* Target) const
{
	if (!Target) return false;
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 200.f);
	if (FVector::DistSquared(Eye, Target->GetActorLocation()) > FMath::Square(8000.f)) return false;
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(CVRPoliceSight), false, this);
	P.AddIgnoredActor(Target);
	if (const ACVRCharacter* C = Cast<ACVRCharacter>(Target)) P.AddIgnoredActor(C->GetVehicle());
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target->GetActorLocation() + FVector(0.f, 0.f, 50.f), ECC_Visibility, P);
}

APlayerState* ACVRVehicle::GetPursuitTarget() const
{
	return PursuitTarget.Get();
}

void ACVRVehicle::StartPursuit(APlayerState* Robber)
{
	if (!HasAuthority() || !Robber) return;
	PursuitTarget = Robber;
	LastSawTargetTime = GetWorld()->GetTimeSeconds();
	ArrestHold = 0.f;
	CurrentLane = nullptr;
	bSirenOn = true;
	OnRep_Siren();
	bLightsOn = true;
	OnRep_Lights();
}

void ACVRVehicle::StopPursuit()
{
	if (!HasAuthority()) return;
	PursuitTarget.Reset();
	bSirenOn = false;
	OnRep_Siren();
	JoinNearestLane();
}

void ACVRVehicle::JoinNearestLane()
{
	ACVRTrafficLane* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<ACVRTrafficLane> It(GetWorld()); It; ++It)
	{
		const FVector P = It->Spline->FindLocationClosestToWorldLocation(GetActorLocation(), ESplineCoordinateSpace::World);
		const float D = FVector::DistSquared(P, GetActorLocation());
		if (D < BestDist) { BestDist = D; Best = *It; }
	}
	SetTrafficLane(Best);
}

void ACVRVehicle::TickPolicePursuit(float DeltaSeconds)
{
	ACVRPlayerState* RPS = Cast<ACVRPlayerState>(PursuitTarget.Get());
	APawn* TargetPawn = RPS ? RPS->GetPawn() : nullptr;
	const float Now = GetWorld()->GetTimeSeconds();
	if (!RPS || !TargetPawn || RPS->GetWantedLevel() == 0)
	{
		StopPursuit();
		return;
	}
	if (CanSeePawn(TargetPawn))
	{
		LastSawTargetTime = Now;
		RPS->LastSeenByPoliceTime = Now;   // mientras le ve, no pierde estrellas
	}
	else if (Now - LastSawTargetTime > 25.f)
	{
		StopPursuit();                     // le han despistado
		return;
	}

	const FVector Goal = TargetPawn->GetActorLocation();
	const float Dist = FVector::Dist2D(Goal, GetActorLocation());
	const FVector Local = GetActorTransform().InverseTransformPosition(Goal);
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	const float Speed = GetSpeedKmh();

	// Atascado (contra un muro o el objetivo detrás): marcha atrás girando al revés.
	StuckTime = (FMath::Abs(Speed) < 3.f && Dist > 900.f) ? StuckTime + DeltaSeconds : 0.f;
	if (StuckTime > 1.5f && StuckTime < 3.5f)
	{
		ApplyDriveInputs(0.f, -FMath::Sign(Angle), true);
		return;
	}
	if (StuckTime >= 3.5f) StuckTime = 0.f;

	const float TargetSpeed = FMath::Abs(TargetPawn->GetVelocity().Size() * 0.036f);
	float TargetKmh = Dist > 3000.f ? GetTopSpeedKmh() * 0.95f : FMath::Lerp(15.f, TargetSpeed + 25.f, FMath::Clamp((Dist - 700.f) / 2300.f, 0.f, 1.f));
	if (FMath::Abs(Angle) > 60.f) TargetKmh = FMath::Min(TargetKmh, 45.f);   // girar sin pasarse
	if (Dist < 700.f) TargetKmh = 0.f;
	ApplyDriveInputs(TargetKmh, FMath::Clamp(Angle / 30.f, -1.f, 1.f));

	// Detención: sospechoso a pie junto a la patrulla parada durante 3 s.
	ACVRCharacter* Robber = Cast<ACVRCharacter>(TargetPawn);
	if (Robber && !Robber->GetVehicle() && Dist < 700.f && FMath::Abs(Speed) < 15.f && !Robber->IsIncapacitated())
	{
		ArrestHold += DeltaSeconds;
		if (ArrestHold >= 3.f)
		{
			ArrestHold = 0.f;
			if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->OnRobberArrestedByNPC(Robber);
		}
	}
	else
	{
		ArrestHold = FMath::Max(0.f, ArrestHold - DeltaSeconds);
	}
}

#undef LOCTEXT_NAMESPACE
