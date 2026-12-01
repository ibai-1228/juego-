#include "Heists/CVRHeistTarget.h"
#include "Characters/CVRCharacter.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CVRHeist"

ACVRHeistTarget::ACVRHeistTarget()
{
	bReplicates = true;
	bAlwaysRelevant = true; // estado visible en el mapa para todos
	SetNetUpdateFrequency(5.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Zone = CreateDefaultSubobject<USphereComponent>(TEXT("Zone"));
	Zone->SetupAttachment(Root);
	Zone->SetSphereRadius(1500.f);
	Zone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Zone->SetGenerateOverlapEvents(true);

	InteractBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	InteractBox->SetupAttachment(Root);
	InteractBox->SetBoxExtent(FVector(40.f));
	InteractBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractBox->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
}

void ACVRHeistTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRHeistTarget, State);
	DOREPLIFETIME(ACVRHeistTarget, CurrentStage);
	DOREPLIFETIME(ACVRHeistTarget, StageProgress);
	DOREPLIFETIME(ACVRHeistTarget, RemainingCash);
	DOREPLIFETIME(ACVRHeistTarget, bAlarmActive);
	DOREPLIFETIME(ACVRHeistTarget, bStageRunning);
	DOREPLIFETIME(ACVRHeistTarget, bDrillJammed);
}

void ACVRHeistTarget::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LoadDefinition();
	OnRep_Stage();
}

void ACVRHeistTarget::BeginPlay()
{
	Super::BeginPlay();
	LoadDefinition();
	if (HasAuthority())
	{
		RemainingCash = Def.CashPool;
		GetWorldTimerManager().SetTimer(ServerTickTimer, this, &ACVRHeistTarget::ServerTick, 0.25f, true);
	}
}

void ACVRHeistTarget::LoadDefinition()
{
	if (const FCVRHeistDefinition* Row = HeistRow.GetRow<FCVRHeistDefinition>(TEXT("Heist")))
	{
		Def = *Row;
	}
}

// ------------------------------------------------------------ interacción

bool ACVRHeistTarget::CanInteract(const ACVRCharacter* By) const
{
	if (!By || By->GetTeam() != ECVRTeam::Robbers || Def.Stages.Num() == 0) return false;
	const ACVRPlayerState* PS = By->GetPlayerState<ACVRPlayerState>();
	if (!PS) return false;

	if (State == ECVRHeistState::Available)
	{
		if (PS->GetPlayerLevel() < Def.RequiredLevel) return false;
		const ACVRGameState* GS = GetWorld()->GetGameState<ACVRGameState>();
		if (GS && GS->CountTeam(ECVRTeam::Police) < Def.MinPoliceOnline) return false;
		return By->HasTool(Def.Stages[0].RequiredTool);
	}
	if (State != ECVRHeistState::InProgress) return false;

	const FCVRHeistStage* Stage = GetStage();
	if (!Stage || !By->HasTool(Stage->RequiredTool)) return false;

	switch (Stage->Type)
	{
	case ECVRHeistStageType::HoldInteract: return true;
	case ECVRHeistStageType::Hack:         return true; // reintentar si se falló
	case ECVRHeistStageType::Drill:        return !bStageRunning || bDrillJammed;
	case ECVRHeistStageType::LootZone:     return !bStageRunning;
	}
	return false;
}

FText ACVRHeistTarget::GetInteractPrompt(const ACVRCharacter* By) const
{
	if (State == ECVRHeistState::Available)
	{
		return FText::Format(LOCTEXT("Start", "[E] Atracar {0} (Dificultad {1}/5)"), Def.DisplayName, Def.Difficulty);
	}
	const FCVRHeistStage* Stage = GetStage();
	if (!Stage) return FText::GetEmpty();
	if (Stage->Type == ECVRHeistStageType::Drill && bDrillJammed) return LOCTEXT("Unjam", "Mantén [E] para reparar el taladro");
	return FText::Format(LOCTEXT("Stage", "[E] {0}"), Stage->Objective);
}

float ACVRHeistTarget::GetInteractDuration(const ACVRCharacter* By) const
{
	if (State == ECVRHeistState::Available)
	{
		// La primera fase puede ser de mantener: se empieza y se mantiene en la misma pulsación.
		return Def.Stages[0].Type == ECVRHeistStageType::HoldInteract ? Def.Stages[0].Duration : 0.f;
	}
	const FCVRHeistStage* Stage = GetStage();
	if (!Stage) return 0.f;
	if (Stage->Type == ECVRHeistStageType::HoldInteract) return Stage->Duration;
	if (Stage->Type == ECVRHeistStageType::Drill && bDrillJammed) return 3.f;
	return 0.f; // colocar taladro / empezar saqueo / abrir hackeo son instantáneos
}

void ACVRHeistTarget::OnInteractCompleted(ACVRCharacter* By)
{
	if (State == ECVRHeistState::Available)
	{
		StartHeist(By);
		if (Def.Stages[0].Type == ECVRHeistStageType::HoldInteract) CompleteCurrentStage();
		else OnInteractCompleted(By); // ejecutar la acción de la primera fase
		return;
	}

	AddParticipant(By);
	const FCVRHeistStage* Stage = GetStage();
	if (!Stage) return;

	switch (Stage->Type)
	{
	case ECVRHeistStageType::HoldInteract:
		CompleteCurrentStage();
		break;
	case ECVRHeistStageType::Hack:
		By->Client_StartHack(this, HackTimeLimit);
		break;
	case ECVRHeistStageType::Drill:
		bStageRunning = true;
		bDrillJammed = false;
		OnDrillJammedChanged(false);
		break;
	case ECVRHeistStageType::LootZone:
		bStageRunning = true;
		break;
	}
}

void ACVRHeistTarget::NotifyHackCompleted(ACVRCharacter* By)
{
	const FCVRHeistStage* Stage = GetStage();
	if (State != ECVRHeistState::InProgress || !Stage || Stage->Type != ECVRHeistStageType::Hack) return;
	// Validar que el que hackea sigue allí.
	if (!By || FVector::Dist(By->GetActorLocation(), InteractBox->GetComponentLocation()) > 600.f) return;
	CompleteCurrentStage();
}

// ------------------------------------------------------------ flujo del atraco

void ACVRHeistTarget::StartHeist(ACVRCharacter* By)
{
	Participants.Reset();
	AddParticipant(By);
	LastRobberPresentTime = GetWorld()->GetTimeSeconds();
	SetState(ECVRHeistState::InProgress);
	BeginStage(0);

	GetWorldTimerManager().SetTimer(AlarmTimer, this, &ACVRHeistTarget::TriggerAlarm, FMath::Max(Def.AlarmDelay, 0.1f), false);

	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
	{
		GM->ReportDisturbance(GetActorLocation(), Zone->GetScaledSphereRadius(), By);
	}
}

void ACVRHeistTarget::BeginStage(int32 Index)
{
	CurrentStage = Index;
	StageProgress = 0.f;
	bStageRunning = false;
	bDrillJammed = false;
	OnRep_Stage();
	if (const FCVRHeistStage* Stage = GetStage())
	{
		if (Stage->bTriggersAlarm) TriggerAlarm();
	}
}

void ACVRHeistTarget::CompleteCurrentStage()
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
	{
		GM->OnHeistStageCompleted(GetRobbersInZone(), Def.Difficulty);
	}

	if (CurrentStage + 1 < Def.Stages.Num())
	{
		BeginStage(CurrentStage + 1);
		return;
	}
	FinishHeist();
}

void ACVRHeistTarget::FinishHeist()
{
	// Si no hubo fase de saqueo, se reparte lo que quede entre los participantes presentes.
	TArray<ACVRCharacter*> Present = GetRobbersInZone();
	if (RemainingCash > 0 && Present.Num() > 0)
	{
		const int32 Share = RemainingCash / Present.Num();
		if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
		{
			for (ACVRCharacter* R : Present) GM->GrantHeistLoot(R, Share);
		}
		RemainingCash = 0;
	}

	TArray<ACVRCharacter*> All;
	for (const auto& P : Participants) { if (P.IsValid()) All.Add(P.Get()); }
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->OnHeistCompleted(All, Def);

	TriggerAlarm(); // al terminar siempre se sabe
	for (ACVRCharacter* R : All)
	{
		if (auto* PC = Cast<ACVRPlayerController>(R->GetController()))
		{
			PC->Client_Notify(LOCTEXT("Escape", "¡Botín conseguido! Pierde a la policía y llévalo al piso franco."));
		}
	}
	Abort(); // pasa a enfriamiento
}

void ACVRHeistTarget::Abort()
{
	GetWorldTimerManager().ClearTimer(AlarmTimer);
	bStageRunning = false;
	SetState(ECVRHeistState::Cooldown);
	GetWorldTimerManager().SetTimer(CooldownTimer, [this]()
	{
		RemainingCash = Def.CashPool;
		bAlarmActive = false;
		OnRep_Alarm();
		BeginStage(0);
		SetState(ECVRHeistState::Available);
	}, FMath::Max(Def.CooldownTime, 1.f), false);
}

void ACVRHeistTarget::TriggerAlarm()
{
	GetWorldTimerManager().ClearTimer(AlarmTimer);
	if (bAlarmActive) return;
	bAlarmActive = true;
	OnRep_Alarm();

	for (const auto& P : Participants)
	{
		if (ACVRPlayerState* PS = P.IsValid() ? P->GetPlayerState<ACVRPlayerState>() : nullptr)
		{
			PS->AddWantedLevel(Def.WantedLevelGained);
			PS->LastSeenByPoliceTime = GetWorld()->GetTimeSeconds();
		}
	}
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
	{
		GM->RaisePoliceAlert(FText::Format(LOCTEXT("Alarm", "Alarma de atraco: {0}"), Def.DisplayName),
			GetActorLocation(), Def.Difficulty, this);
	}
}

void ACVRHeistTarget::ServerTick()
{
	if (State != ECVRHeistState::InProgress) return;

	const float Dt = 0.25f;
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<ACVRCharacter*> Robbers = GetRobbersInZone();
	if (Robbers.Num() > 0) LastRobberPresentTime = Now;
	for (ACVRCharacter* R : Robbers) AddParticipant(R);

	if (Now - LastRobberPresentTime > AbandonTimeout)
	{
		Abort();
		return;
	}

	const FCVRHeistStage* Stage = GetStage();
	if (!Stage || !bStageRunning || Robbers.Num() == 0) return;

	if (Stage->Type == ECVRHeistStageType::Drill && !bDrillJammed)
	{
		StageProgress += Dt / Stage->Duration;
		if (FMath::FRand() < DrillJamChancePerSecond * Dt)
		{
			bDrillJammed = true; // alguien tiene que quedarse a defenderlo y repararlo
			OnDrillJammedChanged(true);
		}
	}
	else if (Stage->Type == ECVRHeistStageType::LootZone)
	{
		// Botín por segundo proporcional al tamaño del establecimiento; más ladrones = más rápido.
		const float PerSecond = float(Def.CashPool) / Stage->Duration;
		LootAccumulator += PerSecond * Dt * FMath::Min(Robbers.Num(), 4) / 2.f;
		const int32 Chunk = FMath::Min(FMath::FloorToInt(LootAccumulator), RemainingCash);
		if (Chunk > 0)
		{
			LootAccumulator -= Chunk;
			RemainingCash -= Chunk;
			const int32 Share = FMath::Max(1, Chunk / Robbers.Num());
			if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>())
			{
				for (ACVRCharacter* R : Robbers) GM->GrantHeistLoot(R, Share);
			}
		}
		StageProgress = Def.CashPool > 0 ? 1.f - float(RemainingCash) / Def.CashPool : 1.f;
	}

	if (StageProgress >= 1.f || (Stage->Type == ECVRHeistStageType::LootZone && RemainingCash <= 0))
	{
		CompleteCurrentStage();
	}
}

void ACVRHeistTarget::AddParticipant(ACVRCharacter* C)
{
	if (C && C->GetTeam() == ECVRTeam::Robbers) Participants.AddUnique(C);
}

TArray<ACVRCharacter*> ACVRHeistTarget::GetRobbersInZone() const
{
	TArray<AActor*> Overlaps;
	Zone->GetOverlappingActors(Overlaps, ACVRCharacter::StaticClass());
	TArray<ACVRCharacter*> Out;
	for (AActor* A : Overlaps)
	{
		ACVRCharacter* C = Cast<ACVRCharacter>(A);
		if (C && C->GetTeam() == ECVRTeam::Robbers && !C->IsIncapacitated()) Out.Add(C);
	}
	return Out;
}

void ACVRHeistTarget::SetState(ECVRHeistState NewState)
{
	State = NewState;
	OnRep_State();
}

void ACVRHeistTarget::OnRep_State() { OnHeistStateChanged(State); }
void ACVRHeistTarget::OnRep_Alarm() { OnAlarmChanged(bAlarmActive); }

void ACVRHeistTarget::OnRep_Stage()
{
	if (StageLocations.IsValidIndex(CurrentStage))
	{
		InteractBox->SetRelativeLocation(StageLocations[CurrentStage]);
	}
	OnStageChanged(CurrentStage);
}

#undef LOCTEXT_NAMESPACE
