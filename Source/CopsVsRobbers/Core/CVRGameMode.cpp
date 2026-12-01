#include "Core/CVRGameMode.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Core/CVRSaveGame.h"
#include "Characters/CVRCharacter.h"
#include "World/CVRPedestrian.h"
#include "Vehicles/CVRVehicle.h"
#include "CopsVsRobbers.h"
#include "Engine/DataTable.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "CVRGameMode"

ACVRGameMode::ACVRGameMode()
{
	GameStateClass = ACVRGameState::StaticClass();
	PlayerStateClass = ACVRPlayerState::StaticClass();
	PlayerControllerClass = ACVRPlayerController::StaticClass();
	DefaultPawnClass = nullptr; // se decide por equipo
	PoliceCharacterClass = ACVRCharacter::StaticClass();
	RobberCharacterClass = ACVRCharacter::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void ACVRGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ACVRPlayerState* PS = NewPlayer->GetPlayerState<ACVRPlayerState>())
	{
		LoadPlayer(PS);
	}
}

void ACVRGameMode::Logout(AController* Exiting)
{
	if (ACVRPlayerState* PS = Exiting->GetPlayerState<ACVRPlayerState>())
	{
		// Desconectarse con estrellas = arresto automático (anti "combat logging").
		if (PS->GetWantedLevel() > 0) { PS->TakeCarriedCash(); }
		SavePlayer(PS);
	}
	PendingSpawnTag.Remove(Exiting);
	Super::Logout(Exiting);
}

void ACVRGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// No hacemos spawn hasta que el jugador elija bando.
	const ACVRPlayerState* PS = NewPlayer->GetPlayerState<ACVRPlayerState>();
	if (PS && PS->GetTeam() != ECVRTeam::None)
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
		return;
	}
	if (ACVRPlayerController* PC = Cast<ACVRPlayerController>(NewPlayer))
	{
		PC->Client_ShowTeamSelection();
	}
}

void ACVRGameMode::HandleTeamSelection(ACVRPlayerController* PC, ECVRTeam Team)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PS || Team == ECVRTeam::None || PS->GetTeam() == Team) return;

	// No se cambia de equipo con estrellas para evitar escapar del arresto.
	if (PS->GetWantedLevel() > 0)
	{
		PC->Client_Notify(LOCTEXT("WantedNoSwitch", "No puedes cambiar de bando mientras te buscan."));
		return;
	}

	const ACVRGameState* GS = GetGameState<ACVRGameState>();
	const ECVRTeam Other = Team == ECVRTeam::Police ? ECVRTeam::Robbers : ECVRTeam::Police;
	const int32 Mine = GS->CountTeam(Team) + 1;
	const int32 Theirs = GS->CountTeam(Other) - (PS->GetTeam() == Other ? 1 : 0);
	if (Mine - Theirs > MaxTeamImbalance)
	{
		PC->Client_Notify(LOCTEXT("TeamFull", "Ese equipo está completo. Prueba con el otro."));
		PC->Client_ShowTeamSelection();
		return;
	}

	PS->SetTeam(Team);
	if (APawn* Old = PC->GetPawn())
	{
		PC->UnPossess();
		Old->Destroy();
	}
	PC->SetShowMouseCursor(false);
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
	if (Candidates.Num() > 0)
	{
		return Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void ACVRGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ACVRGameState* GS = GetGameState<ACVRGameState>())
	{
		GS->TimeOfDayMinutes = FMath::Fmod(GS->TimeOfDayMinutes + DeltaSeconds * GameMinutesPerSecond, 1440.f);
	}

	WantedTimerAccum += DeltaSeconds;
	if (WantedTimerAccum >= 1.f)
	{
		WantedTimerAccum = 0.f;
		UpdateWantedDecay();
	}
}

void ACVRGameMode::UpdateWantedDecay()
{
	const float Now = GetWorld()->GetTimeSeconds();

	TArray<ACVRCharacter*> Police, Robbers;
	for (TActorIterator<ACVRCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsIncapacitated()) continue;
		(It->GetTeam() == ECVRTeam::Police ? Police : Robbers).Add(*It);
	}

	for (ACVRCharacter* Robber : Robbers)
	{
		ACVRPlayerState* PS = Robber->GetPlayerState<ACVRPlayerState>();
		if (!PS || PS->GetWantedLevel() == 0) continue;

		for (ACVRCharacter* Cop : Police)
		{
			if (FVector::DistSquared(Cop->GetActorLocation(), Robber->GetActorLocation()) < FMath::Square(6000.f)
				&& Cop->CanSeeActor(Robber))
			{
				PS->LastSeenByPoliceTime = Now;
				break;
			}
		}

		if (Now - PS->LastSeenByPoliceTime > WantedDecaySeconds)
		{
			PS->AddWantedLevel(-1);
			PS->LastSeenByPoliceTime = Now; // la siguiente estrella tarda otro ciclo completo
		}
	}
}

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

void ACVRGameMode::OnRobberArrested(ACVRCharacter* Robber, ACVRCharacter* Officer)
{
	ACVRPlayerState* RobberPS = Robber ? Robber->GetPlayerState<ACVRPlayerState>() : nullptr;
	ACVRPlayerState* CopPS = Officer ? Officer->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!RobberPS) return;

	const int32 Wanted = FMath::Max(1, RobberPS->GetWantedLevel());
	const int32 Confiscated = RobberPS->TakeCarriedCash();
	RobberPS->SetWantedLevel(0);

	if (CopPS)
	{
		const int32 Bounty = FMath::RoundToInt(Confiscated * ArrestBountyFraction) + Wanted * ArrestBountyPerWantedLevel;
		CopPS->AddBank(Bounty);
		CopPS->AddXP(75 * Wanted);
		CopPS->AddArrest();
		if (ACVRPlayerController* PC = Cast<ACVRPlayerController>(Officer->GetController()))
		{
			PC->Client_Notify(FText::Format(LOCTEXT("ArrestReward", "Detención realizada: +${0}"), Bounty));
		}
	}
	GetGameState<ACVRGameState>()->TotalArrests++;

	AController* RobberController = Robber->GetController();
	if (ACVRPlayerController* PC = Cast<ACVRPlayerController>(RobberController))
	{
		PC->Client_Notify(FText::Format(LOCTEXT("Jailed", "Has sido arrestado. Cárcel: {0}s"),
			FMath::RoundToInt(JailSecondsPerWantedLevel * Wanted)));
	}
	Robber->DetachFromControllerPendingDestroy();
	Robber->SetLifeSpan(5.f);
	RespawnAfter(RobberController, JailSecondsPerWantedLevel * Wanted, "Jail");
}

void ACVRGameMode::OnPlayerBledOut(ACVRCharacter* Victim)
{
	ACVRPlayerState* PS = Victim->GetPlayerState<ACVRPlayerState>();
	if (PS)
	{
		PS->TakeCarriedCash(); // el botín se pierde
		PS->SpendBank(FMath::Min(HospitalFee, PS->GetBank()));
		PS->SetWantedLevel(0);
	}
	AController* C = Victim->GetController();
	Victim->DetachFromControllerPendingDestroy();
	Victim->SetLifeSpan(10.f);
	RespawnAfter(C, 10.f, "Hospital");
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

void ACVRGameMode::OnCashDeposited(ACVRPlayerState* PS, int32 Amount)
{
	if (!PS || Amount <= 0) return;
	PS->AddXP(Amount / 20);
	GetGameState<ACVRGameState>()->TotalStolen += Amount;
	SavePlayer(PS);
}

void ACVRGameMode::OnHeistCompleted(const TArray<ACVRCharacter*>& Robbers, const FCVRHeistDefinition& Def)
{
	for (ACVRCharacter* R : Robbers)
	{
		if (ACVRPlayerState* PS = R ? R->GetPlayerState<ACVRPlayerState>() : nullptr)
		{
			PS->AddXP(Def.XPReward);
		}
	}
}

bool ACVRGameMode::AreEnemies(const AController* A, const AController* B)
{
	const ACVRPlayerState* PA = A ? A->GetPlayerState<ACVRPlayerState>() : nullptr;
	const ACVRPlayerState* PB = B ? B->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (!PA || !PB) return true; // IA / entorno
	return PA->GetTeam() != PB->GetTeam();
}

const FCVRShopItem* ACVRGameMode::FindShopItem(FName ItemId) const
{
	return ShopTable ? ShopTable->FindRow<FCVRShopItem>(ItemId, TEXT("Shop")) : nullptr;
}

void ACVRGameMode::HandlePurchase(ACVRPlayerController* PC, FName ItemId)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	const FCVRShopItem* Item = FindShopItem(ItemId);
	if (!PS || !Item || PS->OwnsItem(ItemId)) return;

	if (Item->Team != ECVRTeam::None && Item->Team != PS->GetTeam())
	{
		PC->Client_Notify(LOCTEXT("WrongTeam", "Este objeto no está disponible para tu bando."));
		return;
	}
	if (PS->GetPlayerLevel() < Item->RequiredLevel)
	{
		PC->Client_Notify(FText::Format(LOCTEXT("LevelReq", "Requiere nivel {0}."), Item->RequiredLevel));
		return;
	}
	if (!PS->SpendBank(Item->Price))
	{
		PC->Client_Notify(LOCTEXT("NoMoney", "No tienes suficiente dinero."));
		return;
	}
	PS->GrantItem(ItemId);
	SavePlayer(PS);
	PC->Client_Notify(FText::Format(LOCTEXT("Bought", "Comprado: {0}"), Item->DisplayName));
}

static FString PlayerKey(const APlayerState* PS)
{
	const FUniqueNetIdRepl& Id = PS->GetUniqueId();
	return Id.IsValid() ? Id.ToString() : PS->GetPlayerName();
}

void ACVRGameMode::SavePlayer(ACVRPlayerState* PS) const
{
	if (!PS) return;
	UCVRSaveGame* Save = Cast<UCVRSaveGame>(UGameplayStatics::CreateSaveGameObject(UCVRSaveGame::StaticClass()));
	Save->Bank = PS->GetBank();
	Save->XP = PS->GetXP();
	Save->OwnedItems = PS->GetOwnedItems();
	UGameplayStatics::AsyncSaveGameToSlot(Save, UCVRSaveGame::SlotFor(PlayerKey(PS)), 0);
}

void ACVRGameMode::LoadPlayer(ACVRPlayerState* PS) const
{
	const FString Slot = UCVRSaveGame::SlotFor(PlayerKey(PS));
	if (UCVRSaveGame* Save = Cast<UCVRSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0)))
	{
		PS->LoadFromSave(Save->Bank, Save->XP, Save->OwnedItems);
	}
	else
	{
		PS->LoadFromSave(1000, 0, {}); // dinero inicial
	}
}

#undef LOCTEXT_NAMESPACE
