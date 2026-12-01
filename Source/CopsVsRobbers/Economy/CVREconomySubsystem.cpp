#include "Economy/CVREconomySubsystem.h"
#include "Core/CVRPlayerState.h"
#include "CopsVsRobbers.h"
#include "Engine/World.h"

static_assert(uint8(ECVRAssistKind::Roadblock) == uint8(CVR::EAssistKind::Roadblock), "ECVRAssistKind debe coincidir con CVR::EAssistKind");

bool UCVREconomySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	// Solo en mundos de juego con autoridad (servidor dedicado, listen server o un jugador).
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

double UCVREconomySubsystem::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

FString UCVREconomySubsystem::NextKey(const TCHAR* Prefix)
{
	return FString::Printf(TEXT("%s:%llu"), Prefix, ++KeySerial);
}

static std::string ToKey(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
static CVR::PlayerId IdOf(const ACVRPlayerState* PS) { return PS ? PS->GetPlayerId() : CVR::NoPlayer; }

void UCVREconomySubsystem::Sync(ACVRPlayerState* PS) const
{
	if (!PS) return;
	if (const CVR::FAccount* A = Ledger.Find(IdOf(PS)))
	{
		PS->SetBalancesFromEconomy(A->Carried, A->Bank, A->MatchStolen);
	}
}

void UCVREconomySubsystem::OpenAccount(ACVRPlayerState* PS, int64 Bank)
{
	if (!PS) return;
	Ledger.OpenAccount(IdOf(PS), Bank);
	PlayerStates.Add(IdOf(PS), PS);
	Sync(PS);
}

int64 UCVREconomySubsystem::CloseAccount(ACVRPlayerState* PS)
{
	if (!PS) return 0;
	Assists.RemovePlayer(IdOf(PS));
	PlayerStates.Remove(IdOf(PS));
	return Ledger.CloseAccount(IdOf(PS)).Bank;
}

bool UCVREconomySubsystem::GrantLoot(ACVRPlayerState* Robber, int64 Amount)
{
	const bool bOk = Ledger.GrantLoot(IdOf(Robber), Amount, ToKey(NextKey(TEXT("loot")))) == CVR::ETxResult::Ok;
	Sync(Robber);
	return bOk;
}

int64 UCVREconomySubsystem::Launder(ACVRPlayerState* Robber, float FeeFraction)
{
	CVR::Money Net = 0;
	Ledger.Launder(IdOf(Robber), FeeFraction, ToKey(NextKey(TEXT("launder"))), &Net);
	Sync(Robber);
	return Net;
}

FCVRArrestResult UCVREconomySubsystem::ProcessArrest(ACVRPlayerState* Robber, ACVRPlayerState* Arrester, int32 Stars, const FString& ArrestKey)
{
	FCVRArrestResult Result;
	const CVR::FAccount* RobberAcc = Ledger.Find(IdOf(Robber));
	if (!RobberAcc || !Ledger.Find(IdOf(Arrester))) return Result;

	const std::vector<CVR::FArrestPayout> Payouts = CVR::ComputeArrestPayouts(
		RobberAcc->Carried, Stars, IdOf(Arrester), Assists.Collect(IdOf(Robber), Now()), ArrestConfig);

	// 1) Mover el botín. Si la clave ya se usó, el arresto ya se pagó: no se hace nada más.
	CVR::Money Moved = 0;
	const std::string Key = ToKey(ArrestKey);
	if (Ledger.Confiscate(IdOf(Robber), IdOf(Arrester), Key, &Moved) != CVR::ETxResult::Ok)
	{
		UE_LOG(LogCVR, Warning, TEXT("Arresto %s rechazado (duplicado o cuenta inválida)"), *ArrestKey);
		return Result;
	}

	// 2) Recompensas nuevas (arrestador + asistentes), cada una con su propia clave idempotente.
	for (const CVR::FArrestPayout& P : Payouts)
	{
		if (P.Bounty > 0) Ledger.Reward(P.Player, P.Bounty, P.bArrester ? CVR::ETxType::ArrestBounty : CVR::ETxType::AssistBounty,
			Key + ":bounty:" + std::to_string(P.Player));

		TWeakObjectPtr<ACVRPlayerState>* Found = PlayerStates.Find(P.Player);
		ACVRPlayerState* PS = Found ? Found->Get() : nullptr;
		if (!PS) continue;
		PS->AddXPRaw(P.XP);
		P.bArrester ? PS->RecordArrestStats(P.Bounty + Moved) : PS->RecordAssistStats(P.Bounty);
		Sync(PS);

		FCVRArrestPayoutInfo& Info = Result.Payouts.AddDefaulted_GetRef();
		Info.Player = PS;
		Info.bArrester = P.bArrester;
		Info.Loot = P.bArrester ? Moved : 0;
		Info.Bounty = P.Bounty;
		Info.XP = P.XP;
	}

	Assists.Clear(IdOf(Robber));
	Sync(Robber);
	Sync(Arrester);
	Result.bProcessed = true;
	Result.LootConfiscated = Moved;
	return Result;
}

bool UCVREconomySubsystem::Purchase(ACVRPlayerState* PS, int64 Price, FName ItemId)
{
	if (Price == 0) return true;
	const bool bOk = Ledger.Charge(IdOf(PS), Price, CVR::ETxType::Purchase,
		ToKey(NextKey(*FString::Printf(TEXT("buy:%s"), *ItemId.ToString())))) == CVR::ETxResult::Ok;
	Sync(PS);
	return bOk;
}

int64 UCVREconomySubsystem::ChargeFine(ACVRPlayerState* PS, int64 Amount, CVR::ETxType Type)
{
	CVR::Money Charged = 0;
	Ledger.Charge(IdOf(PS), Amount, Type, ToKey(NextKey(TEXT("fine"))), true, &Charged);
	Sync(PS);
	return Charged;
}

int64 UCVREconomySubsystem::ForfeitCarried(ACVRPlayerState* PS)
{
	CVR::Money Lost = 0;
	Ledger.ForfeitCarried(IdOf(PS), ToKey(NextKey(TEXT("forfeit"))), &Lost);
	Sync(PS);
	return Lost;
}

#if WITH_EDITOR
void UCVREconomySubsystem::DevGrant(ACVRPlayerState* PS, int64 Amount)
{
	Ledger.Reward(IdOf(PS), Amount, CVR::ETxType::StartingFunds, ToKey(NextKey(TEXT("dev"))));
	Sync(PS);
}
#endif

void UCVREconomySubsystem::RecordAssist(ACVRPlayerState* Robber, ACVRPlayerState* Officer, ECVRAssistKind Kind, float Amount, bool bSiren)
{
	Assists.Record(IdOf(Robber), IdOf(Officer), static_cast<CVR::EAssistKind>(Kind), Amount, Now(), bSiren);
}

void UCVREconomySubsystem::ClearAssists(ACVRPlayerState* Robber)
{
	Assists.Clear(IdOf(Robber));
}
