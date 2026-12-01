#include "Core/CVRPlayerState.h"
#include "Net/UnrealNetwork.h"

ACVRPlayerState::ACVRPlayerState()
{
	SetNetUpdateFrequency(10.f);
}

void ACVRPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRPlayerState, Team);
	DOREPLIFETIME(ACVRPlayerState, CarriedCash);
	DOREPLIFETIME(ACVRPlayerState, Bank);
	DOREPLIFETIME(ACVRPlayerState, XP);
	DOREPLIFETIME(ACVRPlayerState, WantedLevel);
	DOREPLIFETIME(ACVRPlayerState, Arrests);
	DOREPLIFETIME_CONDITION(ACVRPlayerState, OwnedItems, COND_OwnerOnly);
}

void ACVRPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (ACVRPlayerState* PS = Cast<ACVRPlayerState>(PlayerState))
	{
		PS->Team = Team;
		PS->Bank = Bank;
		PS->XP = XP;
		PS->OwnedItems = OwnedItems;
	}
}

int32 ACVRPlayerState::GetPlayerLevel() const
{
	// Curva suave: nivel N requiere 250 * N^1.5 XP acumulada.
	int32 Level = 1;
	while (Level < 100 && XP >= FMath::RoundToInt(250.f * FMath::Pow(float(Level), 1.5f)))
	{
		++Level;
	}
	return Level;
}

void ACVRPlayerState::SetTeam(ECVRTeam NewTeam)
{
	check(HasAuthority());
	Team = NewTeam;
	OnRep_Team();
}

void ACVRPlayerState::AddCarriedCash(int32 Amount)
{
	check(HasAuthority());
	CarriedCash = FMath::Max(0, CarriedCash + Amount);
	OnRep_Economy();
}

int32 ACVRPlayerState::TakeCarriedCash()
{
	check(HasAuthority());
	const int32 Out = CarriedCash;
	CarriedCash = 0;
	OnRep_Economy();
	return Out;
}

int32 ACVRPlayerState::DepositCarriedCash()
{
	check(HasAuthority());
	const int32 Amount = CarriedCash;
	Bank += Amount;
	CarriedCash = 0;
	OnRep_Economy();
	return Amount;
}

void ACVRPlayerState::AddBank(int32 Amount)
{
	check(HasAuthority());
	Bank = FMath::Max(0, Bank + Amount);
	OnRep_Economy();
}

bool ACVRPlayerState::SpendBank(int32 Amount)
{
	check(HasAuthority());
	if (Amount < 0 || Bank < Amount) return false;
	Bank -= Amount;
	OnRep_Economy();
	return true;
}

void ACVRPlayerState::AddXP(int32 Amount)
{
	check(HasAuthority());
	XP += FMath::Max(0, Amount);
	OnRep_Economy();
}

void ACVRPlayerState::SetWantedLevel(int32 NewLevel)
{
	check(HasAuthority());
	WantedLevel = FMath::Clamp(NewLevel, 0, MaxWantedLevel);
	OnRep_Wanted();
}

void ACVRPlayerState::LoadFromSave(int32 InBank, int32 InXP, const TArray<FName>& InItems)
{
	check(HasAuthority());
	Bank = InBank;
	XP = InXP;
	OwnedItems = InItems;
	OnRep_Economy();
}

void ACVRPlayerState::OnRep_Team() { OnTeamChanged.Broadcast(Team); }
void ACVRPlayerState::OnRep_Economy() { OnEconomyChanged.Broadcast(); }
void ACVRPlayerState::OnRep_Wanted() { OnWantedChanged.Broadcast(WantedLevel); }
