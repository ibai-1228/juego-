#include "Core/CVRGameMode.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Characters/CVRCharacter.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Economy/CVREconomySubsystem.h"
#include "Profile/CVRProfileSubsystem.h"
#include "Vehicles/CVRVehicle.h"
#include "World/CVRPedestrian.h"
#include "Rules/CVRProgressionRules.h"
#include "Rules/CVRVehicleTuning.h"
#include "Rules/CVRTrafficRules.h"
#include "CopsVsRobbers.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CVRGameMode"

static FText Money(int64 V) { return FText::Format(LOCTEXT("Euro", "{0} €"), FText::AsNumber(V)); }

ACVRGameMode::ACVRGameMode()
{
	GameStateClass = ACVRGameState::StaticClass();
	PlayerStateClass = ACVRPlayerState::StaticClass();
	PlayerControllerClass = ACVRPlayerController::StaticClass();
	DefaultPawnClass = nullptr; // se decide por equipo
	PoliceCharacterClass = ACVRCharacter::StaticClass();
	RobberCharacterClass = ACVRCharacter::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

void ACVRGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (UCVREconomySubsystem* E = Economy())
	{
		E->ArrestConfig.BountyPerStar = BountyPerStar;
		E->ArrestConfig.AssistBountyPerStar = AssistBountyPerStar;
		E->ArrestConfig.AssistLootBonus = AssistLootBonus;
		E->ArrestConfig.MinAssistScore = MinAssistScore;
	}
}

void ACVRGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveAllProfiles(); // cambio de mapa / cierre: no se pierde la XP ni las estadísticas
	Super::EndPlay(Reason);
}

void ACVRGameMode::SaveAllProfiles() const
{
	if (const AGameStateBase* GS = GetGameState<AGameStateBase>())
	{
		for (APlayerState* PS : GS->PlayerArray) SaveProfile(Cast<ACVRPlayerState>(PS));
	}
}

UCVREconomySubsystem* ACVRGameMode::Economy() const
{
	return GetWorld()->GetSubsystem<UCVREconomySubsystem>();
}

void ACVRGameMode::Notify(AController* C, const FText& Message) const
{
	if (ACVRPlayerController* PC = Cast<ACVRPlayerController>(C)) PC->Client_Notify(Message);
}

// ------------------------------------------------------------ conexión / desconexión

void ACVRGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	ACVRPlayerState* PS = NewPlayer->GetPlayerState<ACVRPlayerState>();
	UCVRProfileSubsystem* Profiles = GetGameInstance()->GetSubsystem<UCVRProfileSubsystem>();
	if (!PS || !Profiles) return;

	const FCVRProfile Profile = Profiles->LoadOrCreate(UCVRProfileSubsystem::KeyFor(PS));
	PS->ApplyProfile(Profile);
	GrantFreeVehicles(PS);
	Economy()->OpenAccount(PS, Profile.Bank);
}

void ACVRGameMode::GrantFreeVehicles(ACVRPlayerState* PS) const
{
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	if (!Catalog) return;
	for (const FName& Id : Catalog->GetItemIds(ECVRItemCategory::Vehicle, ECVRTeam::None))
	{
		const FCVRShopItem* Item = Catalog->FindItem(Id);
		if (Item && Item->Price == 0)
		{
			PS->GrantItem(Id);
			PS->MutableVehicleConfig(Id);
		}
	}
}

void ACVRGameMode::Logout(AController* Exiting)
{
	if (ACVRPlayerState* PS = Exiting->GetPlayerState<ACVRPlayerState>())
	{
		// Desconectarse con estrellas = se pierde el botín (anti "combat logging").
		if (PS->GetWantedLevel() > 0) Economy()->ForfeitCarried(PS);
		SaveProfile(PS);
		Economy()->CloseAccount(PS);
	}
	PendingSpawnTag.Remove(Exiting);
	RequestedTeam.Remove(Exiting);
	Super::Logout(Exiting);
}

void ACVRGameMode::SaveProfile(ACVRPlayerState* PS) const
{
	UCVRProfileSubsystem* Profiles = GetGameInstance()->GetSubsystem<UCVRProfileSubsystem>();
	if (!PS || !Profiles) return;
	Profiles->Save(UCVRProfileSubsystem::KeyFor(PS), PS->BuildProfile(PS->GetBank()));
}

// ------------------------------------------------------------ equipos y spawn

FString ACVRGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const FString Team = UGameplayStatics::ParseOption(Options, TEXT("Team"));
	if (Team.Equals(TEXT("Police"), ESearchCase::IgnoreCase) || Team.Equals(TEXT("Policia"), ESearchCase::IgnoreCase))
	{
		RequestedTeam.Add(NewPlayerController, ECVRTeam::Police);
	}
	else if (Team.Equals(TEXT("Robbers"), ESearchCase::IgnoreCase) || Team.Equals(TEXT("Ladrones"), ESearchCase::IgnoreCase))
	{
		RequestedTeam.Add(NewPlayerController, ECVRTeam::Robbers);
	}
	return Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
}

void ACVRGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	const ACVRPlayerState* PS = NewPlayer->GetPlayerState<ACVRPlayerState>();
	if (PS && PS->GetTeam() != ECVRTeam::None)
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
		return;
	}
	ACVRPlayerController* PC = Cast<ACVRPlayerController>(NewPlayer);
	if (!PC) return;

	ECVRTeam Wanted = AutoAssignTeam;
	if (const ECVRTeam* FromUrl = RequestedTeam.Find(NewPlayer)) Wanted = *FromUrl;
	RequestedTeam.Remove(NewPlayer);

	if (Wanted != ECVRTeam::None) HandleTeamSelection(PC, Wanted);
	else PC->Client_ShowTeamSelection();
}

void ACVRGameMode::HandleTeamSelection(ACVRPlayerController* PC, ECVRTeam Team)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PS || Team == ECVRTeam::None || PS->GetTeam() == Team) return;

	if (PS->GetWantedLevel() > 0 || PS->GetCarriedCash() > 0)
	{
		Notify(PC, LOCTEXT("WantedNoSwitch", "No puedes cambiar de bando con estrellas o con botín encima."));
		return;
	}

	const ACVRGameState* GS = GetGameState<ACVRGameState>();
	const ECVRTeam Other = Team == ECVRTeam::Police ? ECVRTeam::Robbers : ECVRTeam::Police;
	const int32 Mine = GS->CountTeam(Team) + 1;
	const int32 Theirs = GS->CountTeam(Other) - (PS->GetTeam() == Other ? 1 : 0);
	if (Mine - Theirs > MaxTeamImbalance)
	{
		Notify(PC, LOCTEXT("TeamFull", "Ese equipo está completo. Prueba con el otro."));
		PC->Client_ShowTeamSelection();
		return;
	}

	PS->SetTeam(Team);
	if (APawn* Old = PC->GetPawn())
	{
		PC->UnPossess();
		Old->Destroy();
	}
	RestartPlayer(PC);
}

UClass* ACVRGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const ACVRPlayerState* PS = InController ? InController->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (PS && PS->GetTeam() == ECVRTeam::Police) return PoliceCharacterClass;
	if (PS && PS->GetTeam() == ECVRTeam::Robbers) return RobberCharacterClass;
	return nullptr;
}

AActor* ACVRGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	FName Tag = NAME_None;
	if (const FName* Pending = PendingSpawnTag.Find(Player))
	{
		Tag = *Pending;
		PendingSpawnTag.Remove(Player);
	}
	else if (const ACVRPlayerState* PS = Player ? Player->GetPlayerState<ACVRPlayerState>() : nullptr)
	{
		Tag = PS->GetTeam() == ECVRTeam::Police ? FName("Police") : FName("Robbers");
	}

	TArray<APlayerStart*> Candidates;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (Tag.IsNone() || It->PlayerStartTag == Tag) Candidates.Add(*It);
	}
	if (Candidates.Num() > 0) return Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	UE_LOG(LogCVR, Warning, TEXT("No hay PlayerStart con tag %s"), *Tag.ToString());
	return Super::ChoosePlayerStart_Implementation(Player);
}

void ACVRGameMode::RespawnAfter(AController* C, float Delay, FName SpawnTag)
{
	if (!C) return;
	PendingSpawnTag.Add(C, SpawnTag);
	TWeakObjectPtr<AController> Weak(C);
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, [this, Weak]()
	{
		if (Weak.IsValid() && !Weak->GetPawn()) RestartPlayer(Weak.Get());
	}, FMath::Max(Delay, 0.1f), false);
}

// ------------------------------------------------------------ persecuciones y estrellas

void ACVRGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ACVRGameState* GS = GetGameState<ACVRGameState>())
	{
		GS->TimeOfDayMinutes = FMath::Fmod(GS->TimeOfDayMinutes + DeltaSeconds * GameMinutesPerSecond, 1440.f);
	}

	AutosaveAccum += DeltaSeconds;
	if (AutosaveAccum >= 60.f)
	{
		AutosaveAccum = 0.f;
		SaveAllProfiles();
	}

	PursuitTimerAccum += DeltaSeconds;
	if (PursuitTimerAccum >= 1.f)
	{
		PursuitTimerAccum -= 1.f;
		UpdatePursuits();
	}
}

void ACVRGameMode::UpdatePursuits()
{
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<ACVRCharacter*> Police, Robbers;
	for (TActorIterator<ACVRCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsIncapacitated()) (It->GetTeam() == ECVRTeam::Police ? Police : Robbers).Add(*It);
	}

	TSet<ACVRCharacter*> CopsInPursuit;
	for (ACVRCharacter* Robber : Robbers)
	{
		ACVRPlayerState* RPS = Robber->GetPlayerState<ACVRPlayerState>();
		if (!RPS || RPS->GetWantedLevel() == 0) continue;

		for (ACVRCharacter* Cop : Police)
		{
			if (FVector::DistSquared(Cop->GetActorLocation(), Robber->GetActorLocation()) > FMath::Square(PoliceSightDistance)
				|| !Cop->CanSeeActor(Robber)) continue;

			RPS->LastSeenByPoliceTime = Now;
			const bool bSiren = Cop->GetVehicle() && Cop->GetVehicle()->IsSirenOn();
			Economy()->RecordAssist(RPS, Cop->GetPlayerState<ACVRPlayerState>(), ECVRAssistKind::PursuitSecond, 1.f, bSiren);
			CopsInPursuit.Add(Cop);
		}

		// Patrullas IA: tantas como estrellas (máx. 3).
		DispatchNPCPolice(RPS, Robber->GetActorLocation());

		// Escapar: sin ser visto durante WantedDecaySeconds se pierde una estrella.
		if (Now - RPS->LastSeenByPoliceTime > WantedDecaySeconds)
		{
			RPS->AddWantedLevel(-1);
			RPS->LastSeenByPoliceTime = Now;
			if (RPS->GetWantedLevel() == 0)
			{
				RPS->AwardXP(CVR::EXPEvent::EscapedPursuit, RPS->PeakWantedLevel);
				++RPS->MutableStats().PursuitsEscaped;
				RPS->PeakWantedLevel = 0;
				Economy()->ClearAssists(RPS);
				Notify(Robber->GetController(), LOCTEXT("Escaped", "¡Has despistado a la policía! Ya puedes blanquear el botín."));
			}
		}
	}

	// XP por minuto de persecución para los policías.
	for (ACVRCharacter* Cop : CopsInPursuit)
	{
		ACVRPlayerState* CPS = Cop->GetPlayerState<ACVRPlayerState>();
		if (!CPS) continue;
		const int32 Before = FMath::FloorToInt(CPS->GetStats().PursuitSeconds / 60.f);
		CPS->MutableStats().PursuitSeconds += 1.f;
		if (FMath::FloorToInt(CPS->GetStats().PursuitSeconds / 60.f) > Before) CPS->AwardXP(CVR::EXPEvent::PursuitMinute, 1);
	}
}

// ------------------------------------------------------------ alertas y ruido

void ACVRGameMode::RaisePoliceAlert(const FText& Description, const FVector& Location, int32 Severity, AActor* Source)
{
	FCVRPoliceAlert Alert;
	Alert.Description = Description;
	Alert.Location = Location;
	Alert.Severity = Severity;
	Alert.Source = Source;
	Alert.ServerTime = GetWorld()->GetTimeSeconds();
	GetGameState<ACVRGameState>()->PushAlert(Alert);
}

void ACVRGameMode::ReportGunfire(ACVRCharacter* Shooter, float Radius)
{
	if (!Shooter) return;
	ReportDisturbance(Shooter->GetActorLocation(), Radius, Shooter);
	if (Shooter->GetTeam() != ECVRTeam::Robbers) return;

	if (ACVRPlayerState* PS = Shooter->GetPlayerState<ACVRPlayerState>())
	{
		if (PS->GetWantedLevel() == 0) PS->SetWantedLevel(1);
	}
	RaisePoliceAlert(LOCTEXT("ShotsFired", "Disparos denunciados"), Shooter->GetActorLocation(), 2, Shooter);
}

void ACVRGameMode::ReportDisturbance(const FVector& Location, float Radius, AActor* Source)
{
	const float RadiusSq = Radius * Radius;
	for (TActorIterator<ACVRPedestrian> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Location) < RadiusSq) It->Panic(Location);
	}
	for (TActorIterator<ACVRVehicle> It(GetWorld()); It; ++It)
	{
		if (!It->GetDriver() && FVector::DistSquared(It->GetActorLocation(), Location) < RadiusSq * 0.25f) It->PanicStop(6.f);
	}
}

// ------------------------------------------------------------ arresto, hospital, reanimar

void ACVRGameMode::OnRobberArrested(ACVRCharacter* Robber, ACVRCharacter* Officer)
{
	ACVRPlayerState* RobberPS = Robber ? Robber->GetPlayerState<ACVRPlayerState>() : nullptr;
	ACVRPlayerState* CopPS = Officer ? Officer->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!RobberPS || !CopPS) return;

	const int32 Stars = FMath::Max(1, RobberPS->GetWantedLevel());
	// La clave identifica ESTE cuerpo: un mismo arresto nunca puede pagarse dos veces.
	const FString Key = FString::Printf(TEXT("arrest:%d:%u"), RobberPS->GetPlayerId(), Robber->GetUniqueID());
	const FCVRArrestResult Result = Economy()->ProcessArrest(RobberPS, CopPS, Stars, Key);
	if (!Result.bProcessed) return;

	for (const FCVRArrestPayoutInfo& P : Result.Payouts)
	{
		if (!P.Player) continue;
		Notify(P.Player->GetOwningController(), P.bArrester
			? FText::Format(LOCTEXT("ArrestReward", "Detención: botín recuperado {0} + recompensa {1}"), Money(P.Loot), Money(P.Bounty))
			: FText::Format(LOCTEXT("AssistReward", "Asistencia en detención: +{0}"), Money(P.Bounty)));
		SaveProfile(P.Player);
	}
	GetGameState<ACVRGameState>()->TotalArrests++;

	for (TActorIterator<ACVRVehicle> It(GetWorld()); It; ++It)
	{
		if (It->GetPursuitTarget() == RobberPS) It->StopPursuit();
	}
	JailRobber(Robber, Stars, FText::Format(LOCTEXT("Jailed", "Has sido arrestado y has perdido {0}. Cárcel: {1} s"),
		Money(Result.LootConfiscated), FMath::RoundToInt(JailSecondsPerWantedLevel * Stars)));
}

void ACVRGameMode::DispatchNPCPolice(ACVRPlayerState* Robber, const FVector& RobberLocation)
{
	int32 Chasing = 0;
	TArray<ACVRVehicle*> Idle;
	for (TActorIterator<ACVRVehicle> It(GetWorld()); It; ++It)
	{
		if (It->bNPCPolice && It->GetPursuitTarget() == Robber && !It->IsWrecked() && !It->GetDriver()) ++Chasing;
		else if (It->IsIdleNPCPolice()) Idle.Add(*It);
	}
	int32 Missing = CVR::PolicePursuersWanted(Robber->GetWantedLevel()) - Chasing;
	// Las más cercanas primero (dentro de 2,5 km).
	Idle.Sort([&RobberLocation](const ACVRVehicle& A, const ACVRVehicle& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), RobberLocation) < FVector::DistSquared(B.GetActorLocation(), RobberLocation);
	});
	for (ACVRVehicle* V : Idle)
	{
		if (Missing <= 0 || FVector::DistSquared(V->GetActorLocation(), RobberLocation) > FMath::Square(250000.f)) break;
		V->StartPursuit(Robber);
		--Missing;
	}
}

void ACVRGameMode::OnRobberArrestedByNPC(ACVRCharacter* Robber)
{
	ACVRPlayerState* PS = Robber ? Robber->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PS || Robber->GetCharacterState() == ECVRCharacterState::Cuffed) return;
	const int32 Stars = FMath::Max(1, PS->GetWantedLevel());
	const int64 Lost = Economy()->ForfeitCarried(PS);
	Robber->SetCharacterState(ECVRCharacterState::Cuffed);
	for (TActorIterator<ACVRVehicle> It(GetWorld()); It; ++It)
	{
		if (It->GetPursuitTarget() == PS) It->StopPursuit();
	}
	GetGameState<ACVRGameState>()->TotalArrests++;
	JailRobber(Robber, Stars, FText::Format(LOCTEXT("JailedNPC", "La policía te ha rodeado: detenido. Has perdido {0}. Cárcel: {1} s"),
		Money(Lost), FMath::RoundToInt(JailSecondsPerWantedLevel * Stars)));
}

void ACVRGameMode::JailRobber(ACVRCharacter* Robber, int32 Stars, const FText& Message)
{
	ACVRPlayerState* PS = Robber->GetPlayerState<ACVRPlayerState>();
	if (PS)
	{
		PS->SetWantedLevel(0);
		PS->PeakWantedLevel = 0;
		++PS->MutableStats().TimesArrested;
		Economy()->ClearAssists(PS);
		SaveProfile(PS);
	}
	AController* C = Robber->GetController();
	Notify(C, Message);
	Robber->DetachFromControllerPendingDestroy();
	Robber->SetLifeSpan(5.f);
	RespawnAfter(C, JailSecondsPerWantedLevel * Stars, "Jail");
}

void ACVRGameMode::OnPlayerBledOut(ACVRCharacter* Victim)
{
	if (ACVRPlayerState* PS = Victim->GetPlayerState<ACVRPlayerState>())
	{
		Economy()->ForfeitCarried(PS);
		Economy()->ChargeFine(PS, HospitalFee, CVR::ETxType::HospitalFee);
		PS->SetWantedLevel(0);
		PS->PeakWantedLevel = 0;
		Economy()->ClearAssists(PS);
	}
	AController* C = Victim->GetController();
	Notify(C, FText::Format(LOCTEXT("Hospital", "Te han llevado al hospital. Factura: {0}"), Money(HospitalFee)));
	Victim->DetachFromControllerPendingDestroy();
	Victim->SetLifeSpan(10.f);
	RespawnAfter(C, 10.f, "Hospital");
}

void ACVRGameMode::OnTeammateRevived(ACVRCharacter* Reviver, ACVRCharacter* Revived)
{
	if (ACVRPlayerState* PS = Reviver ? Reviver->GetPlayerState<ACVRPlayerState>() : nullptr)
	{
		PS->AwardXP(CVR::EXPEvent::ReviveTeammate, 1);
		++PS->MutableStats().Revives;
	}
}

void ACVRGameMode::OnPoliceHitRobber(ACVRCharacter* Officer, ACVRCharacter* Robber, float Damage, bool bTaser)
{
	ACVRPlayerState* RPS = Robber ? Robber->GetPlayerState<ACVRPlayerState>() : nullptr;
	ACVRPlayerState* CPS = Officer ? Officer->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (RPS && CPS) Economy()->RecordAssist(RPS, CPS, bTaser ? ECVRAssistKind::Taser : ECVRAssistKind::Damage, Damage);
}

void ACVRGameMode::OnPoliceShotInnocent(ACVRCharacter* Officer)
{
	ACVRPlayerState* PS = Officer ? Officer->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PS) return;
	const int64 Charged = Economy()->ChargeFine(PS, InnocentShotFine, CVR::ETxType::Fine);
	Notify(Officer->GetController(), FText::Format(LOCTEXT("Innocent", "¡Sospechoso sin orden de búsqueda! Multa de {0}."), Money(Charged)));
}

// ------------------------------------------------------------ atracos y blanqueo

void ACVRGameMode::GrantHeistLoot(ACVRCharacter* Robber, int64 Amount)
{
	ACVRPlayerState* PS = Robber ? Robber->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (PS && Economy()->GrantLoot(PS, Amount))
	{
		PS->MutableStats().TotalStolen += Amount;
		GetGameState<ACVRGameState>()->TotalStolen += Amount;
	}
}

void ACVRGameMode::OnHeistStageCompleted(const TArray<ACVRCharacter*>& Robbers, int32 Difficulty)
{
	for (ACVRCharacter* R : Robbers)
	{
		if (ACVRPlayerState* PS = R ? R->GetPlayerState<ACVRPlayerState>() : nullptr) PS->AwardXP(CVR::EXPEvent::HeistStage, Difficulty);
	}
}

void ACVRGameMode::OnHeistCompleted(const TArray<ACVRCharacter*>& Robbers, const FCVRHeistDefinition& Def)
{
	for (ACVRCharacter* R : Robbers)
	{
		if (ACVRPlayerState* PS = R ? R->GetPlayerState<ACVRPlayerState>() : nullptr)
		{
			PS->AwardXP(CVR::EXPEvent::HeistCompleted, Def.XPReward);
			++PS->MutableStats().HeistsCompleted;
		}
	}
}

int64 ACVRGameMode::LaunderLoot(ACVRCharacter* Robber, float FeeFraction)
{
	ACVRPlayerState* PS = Robber ? Robber->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PS || PS->GetWantedLevel() > 0) return 0;
	const int64 Net = Economy()->Launder(PS, FeeFraction);
	if (Net > 0)
	{
		PS->AwardXP(CVR::EXPEvent::LootLaundered, Net);
		PS->MutableStats().TotalLaundered += Net;
		SaveProfile(PS);
		Notify(Robber->GetController(), FText::Format(LOCTEXT("Laundered", "Blanqueados {0}"), Money(Net)));
	}
	return Net;
}

// ------------------------------------------------------------ tienda

bool ACVRGameMode::AreEnemies(const AController* A, const AController* B)
{
	const ACVRPlayerState* PA = A ? A->GetPlayerState<ACVRPlayerState>() : nullptr;
	const ACVRPlayerState* PB = B ? B->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PA || !PB) return true; // IA / entorno
	return PA->GetTeam() != PB->GetTeam();
}


static CVR::ETeamReq ToReq(ECVRTeam T)
{
	return T == ECVRTeam::Police ? CVR::ETeamReq::Police : T == ECVRTeam::Robbers ? CVR::ETeamReq::Robbers : CVR::ETeamReq::Any;
}

void ACVRGameMode::HandlePurchase(ACVRPlayerController* PC, FName ItemId)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	const FCVRShopItem* Item = Catalog ? Catalog->FindItem(ItemId) : nullptr;
	if (!PS || !Item) return;

	CVR::FItemRequirements Req;
	Req.Price = Item->Price;
	Req.RequiredLevel = Item->RequiredLevel;
	Req.Team = ToReq(Item->Team);
	Req.bHasPrerequisite = !Item->Prerequisite.IsNone();
	Req.bOwnsPrerequisite = Req.bHasPrerequisite && PS->OwnsItem(Item->Prerequisite);

	CVR::FBuyerContext Buyer;
	Buyer.Level = PS->GetPlayerLevel();
	Buyer.Team = ToReq(PS->GetTeam());
	Buyer.Bank = PS->GetBank();
	Buyer.bAlreadyOwned = PS->OwnsItem(ItemId);

	switch (CVR::CheckPurchase(Req, Buyer))
	{
	case CVR::EPurchaseResult::AlreadyOwned:        Notify(PC, LOCTEXT("Owned", "Ya tienes este artículo.")); return;
	case CVR::EPurchaseResult::WrongTeam:           Notify(PC, LOCTEXT("WrongTeam", "Este artículo no está disponible para tu bando.")); return;
	case CVR::EPurchaseResult::LevelTooLow:         Notify(PC, FText::Format(LOCTEXT("LevelReq", "Requiere nivel {0}."), Item->RequiredLevel)); return;
	case CVR::EPurchaseResult::MissingPrerequisite: Notify(PC, LOCTEXT("Prereq", "Antes debes comprar la mejora anterior.")); return;
	case CVR::EPurchaseResult::NotEnoughMoney:      Notify(PC, LOCTEXT("NoMoney", "No tienes suficiente dinero.")); return;
	case CVR::EPurchaseResult::Ok: break;
	}

	// El cobro lo valida de nuevo el libro de cuentas (fuente de verdad).
	if (!Economy()->Purchase(PS, Item->Price, ItemId))
	{
		Notify(PC, LOCTEXT("NoMoney", "No tienes suficiente dinero."));
		return;
	}
	PS->GrantItem(ItemId);
	if (Item->Category == ECVRItemCategory::Vehicle) PS->MutableVehicleConfig(ItemId);
	SaveProfile(PS);
	Notify(PC, FText::Format(LOCTEXT("Bought", "Comprado: {0}"), Item->DisplayName));
}

// ------------------------------------------------------------ garaje: mejoras y personalización

void ACVRGameMode::HandleVehicleUpgrade(ACVRPlayerController* PC, FName VehicleId, ECVRVehicleUpgradeSlot Slot)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	if (!PS || !Catalog || Slot == ECVRVehicleUpgradeSlot::None) return;
	if (!PS->OwnsItem(VehicleId))
	{
		Notify(PC, LOCTEXT("NoVehicle", "No tienes ese vehículo."));
		return;
	}

	FCVRVehicleConfig& Config = PS->MutableVehicleConfig(VehicleId);
	const int32 Next = Config.GetLevel(Slot) + 1;
	if (Next > CVR::MaxUpgradeLevel)
	{
		Notify(PC, LOCTEXT("MaxLevel", "Esta mejora ya está al máximo."));
		return;
	}
	const int32 ReqLevel = CVR::UpgradeRequiredPlayerLevel(Next);
	if (PS->GetPlayerLevel() < ReqLevel)
	{
		Notify(PC, FText::Format(LOCTEXT("LevelReq", "Requiere nivel {0}."), ReqLevel));
		return;
	}
	const int64 Price = Catalog->GetUpgradePrice(VehicleId, Slot, Next);
	if (Price < 0 || !Economy()->Purchase(PS, Price, VehicleId))
	{
		Notify(PC, LOCTEXT("NoMoney", "No tienes suficiente dinero."));
		return;
	}
	Config.SetLevel(Slot, Next);
	SaveProfile(PS);
	RefreshSpawnedVehicles(PS, VehicleId);
	Notify(PC, FText::Format(LOCTEXT("Upgraded", "Mejora instalada: {0} nivel {1} (-{2})"),
		UEnum::GetDisplayValueAsText(Slot), Next, Money(Price)));
}

void ACVRGameMode::HandleEquipVehicleItem(ACVRPlayerController* PC, FName VehicleId, FName ItemId)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	const FCVRShopItem* Item = Catalog ? Catalog->FindItem(ItemId) : nullptr;
	if (!PS || !Item || !PS->OwnsItem(VehicleId)) return;
	if (!PS->OwnsItem(ItemId))
	{
		Notify(PC, LOCTEXT("NotOwned", "Primero tienes que comprarlo en la tienda."));
		return;
	}

	FCVRVehicleConfig& Config = PS->MutableVehicleConfig(VehicleId);
	switch (Item->Category)
	{
	case ECVRItemCategory::VehiclePaint:  Config.Paint = ItemId; break;
	case ECVRItemCategory::VehicleWheels: Config.Rims = ItemId; break;
	case ECVRItemCategory::VehicleCosmetic:
		if (Config.Cosmetics.Contains(ItemId)) Config.Cosmetics.Remove(ItemId);
		else Config.Cosmetics.Add(ItemId);
		break;
	default:
		return; // no es una pieza de vehículo
	}
	SaveProfile(PS);
	RefreshSpawnedVehicles(PS, VehicleId);
}

void ACVRGameMode::HandleSelectVehicle(ACVRPlayerController* PC, FName VehicleId)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	const FCVRShopItem* Item = Catalog ? Catalog->FindItem(VehicleId) : nullptr;
	if (!PS || !Item || Item->Category != ECVRItemCategory::Vehicle || !PS->OwnsItem(VehicleId)) return;
	if (Item->Team != ECVRTeam::None && Item->Team != PS->GetTeam())
	{
		Notify(PC, LOCTEXT("WrongTeamVeh", "Ese vehículo es del otro bando."));
		return;
	}
	PS->SetSelectedVehicle(VehicleId);
	SaveProfile(PS);
	Notify(PC, FText::Format(LOCTEXT("Selected", "Vehículo seleccionado: {0}"), Item->DisplayName));
}

bool ACVRGameMode::IsCharacterCategory(ECVRItemCategory C)
{
	switch (C)
	{
	case ECVRItemCategory::Uniform: case ECVRItemCategory::Mask: case ECVRItemCategory::Accessory:
	case ECVRItemCategory::Backpack: case ECVRItemCategory::Clothing: case ECVRItemCategory::Appearance:
	case ECVRItemCategory::Vest:
		return true;
	default:
		return false;
	}
}

void ACVRGameMode::HandleEquipCharacterItem(ACVRPlayerController* PC, FName ItemId)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this);
	const FCVRShopItem* Item = Catalog ? Catalog->FindItem(ItemId) : nullptr;
	if (!PS || !Item || !IsCharacterCategory(Item->Category)) return;
	if (!PS->OwnsItem(ItemId))
	{
		Notify(PC, LOCTEXT("NotOwnedOutfit", "Primero tienes que comprarlo en la tienda."));
		return;
	}

	TArray<FName> Outfit = PS->GetEquippedOutfit();
	if (Outfit.Contains(ItemId))
	{
		Outfit.Remove(ItemId);
	}
	else
	{
		// Una pieza por categoría.
		Outfit.RemoveAll([&](const FName& Other)
		{
			const FCVRShopItem* O = Catalog->FindItem(Other);
			return !O || O->Category == Item->Category;
		});
		Outfit.Add(ItemId);
	}
	PS->SetEquippedOutfit(Outfit);
	SaveProfile(PS);
}

void ACVRGameMode::RefreshSpawnedVehicles(ACVRPlayerState* PS, FName VehicleId) const
{
	FCVRVehicleConfig Config;
	if (!PS->GetVehicleConfig(VehicleId, Config)) return;
	for (TActorIterator<ACVRVehicle> It(GetWorld()); It; ++It)
	{
		if (It->GetOwnerPlayer() == PS && It->GetArchetypeId() == VehicleId) It->ApplyConfig(Config);
	}
}

#undef LOCTEXT_NAMESPACE
