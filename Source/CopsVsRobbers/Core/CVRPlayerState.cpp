#include "Core/CVRPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Characters/CVRCharacter.h"

ACVRPlayerState::ACVRPlayerState()
{
	SetNetUpdateFrequency(10.f);
}

void ACVRPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRPlayerState, Team);
	DOREPLIFETIME(ACVRPlayerState, CarriedCash);   // visible para todos: la policía sabe cuánto lleva
	DOREPLIFETIME_CONDITION(ACVRPlayerState, Bank, COND_OwnerOnly);
	DOREPLIFETIME(ACVRPlayerState, MatchStolen);
	DOREPLIFETIME(ACVRPlayerState, XP);
	DOREPLIFETIME(ACVRPlayerState, WantedLevel);
	DOREPLIFETIME(ACVRPlayerState, Stats);
	DOREPLIFETIME_CONDITION(ACVRPlayerState, OwnedItems, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ACVRPlayerState, Garage, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ACVRPlayerState, SelectedPoliceVehicle, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ACVRPlayerState, SelectedRobberVehicle, COND_OwnerOnly);
	DOREPLIFETIME(ACVRPlayerState, EquippedOutfit);
}

float ACVRPlayerState::GetLevelProgress() const
{
	const int32 Level = GetPlayerLevel();
	if (Level >= CVR::MaxLevel) return 1.f;
	const int64 Cur = CVR::XPForLevel(Level);
	const int64 Next = CVR::XPForLevel(Level + 1);
	return float(double(XP - Cur) / double(FMath::Max<int64>(Next - Cur, 1)));
}

void ACVRPlayerState::SetTeam(ECVRTeam NewTeam)
{
	check(HasAuthority());
	Team = NewTeam;
	OnRep_Team();
}

void ACVRPlayerState::AwardXP(CVR::EXPEvent Event, int64 Magnitude)
{
	AddXPRaw(CVR::XPFor(Event, Magnitude));
}

void ACVRPlayerState::AddXPRaw(int32 Amount)
{
	check(HasAuthority());
	if (Amount <= 0) return;
	const int64 Old = XP;
	XP += Amount;
	OnRep_XP(Old);
}

void ACVRPlayerState::SetWantedLevel(int32 NewLevel)
{
	check(HasAuthority());
	WantedLevel = FMath::Clamp(NewLevel, 0, MaxWantedLevel);
	PeakWantedLevel = FMath::Max(PeakWantedLevel, WantedLevel);
	OnRep_Wanted();
}

void ACVRPlayerState::SetBalancesFromEconomy(int64 InCarried, int64 InBank, int64 InMatchStolen)
{
	CarriedCash = InCarried;
	Bank = InBank;
	MatchStolen = InMatchStolen;
	OnRep_Economy();
}

void ACVRPlayerState::ApplyProfile(const FCVRProfile& Profile)
{
	check(HasAuthority());
	XP = Profile.XP;
	OwnedItems = Profile.OwnedItems;
	Stats = Profile.Stats;
	Garage = Profile.Garage;
	SelectedPoliceVehicle = Profile.SelectedPoliceVehicle;
	SelectedRobberVehicle = Profile.SelectedRobberVehicle;
	EquippedOutfit = Profile.EquippedOutfit;
	OnRep_XP(XP);
}

FCVRProfile ACVRPlayerState::BuildProfile(int64 BankFromEconomy) const
{
	FCVRProfile P;
	P.Bank = BankFromEconomy;
	P.XP = XP;
	P.OwnedItems = OwnedItems;
	P.Stats = Stats;
	P.Garage = Garage;
	P.SelectedPoliceVehicle = SelectedPoliceVehicle;
	P.SelectedRobberVehicle = SelectedRobberVehicle;
	P.EquippedOutfit = EquippedOutfit;
	return P;
}

void ACVRPlayerState::OnRep_Team() { OnTeamChanged.Broadcast(Team); }
void ACVRPlayerState::OnRep_Economy() { OnEconomyChanged.Broadcast(); }
void ACVRPlayerState::OnRep_Wanted() { OnWantedChanged.Broadcast(WantedLevel); }

void ACVRPlayerState::OnRep_XP(int64 OldXP)
{
	const int32 OldLevel = CVR::LevelForXP(OldXP);
	const int32 NewLevel = GetPlayerLevel();
	if (NewLevel > OldLevel) OnLevelUp.Broadcast(NewLevel, int32(XP - OldXP));
	OnEconomyChanged.Broadcast();
}

bool ACVRPlayerState::GetVehicleConfig(FName VehicleId, FCVRVehicleConfig& Out) const
{
	for (const FCVRVehicleConfig& C : Garage)
	{
		if (C.VehicleId == VehicleId) { Out = C; return true; }
	}
	return false;
}

FCVRVehicleConfig& ACVRPlayerState::MutableVehicleConfig(FName VehicleId)
{
	check(HasAuthority());
	for (FCVRVehicleConfig& C : Garage)
	{
		if (C.VehicleId == VehicleId) return C;
	}
	FCVRVehicleConfig& New = Garage.AddDefaulted_GetRef();
	New.VehicleId = VehicleId;
	New.UpgradeLevels.SetNumZeroed(7);
	return New;
}

void ACVRPlayerState::SetSelectedVehicle(FName VehicleId)
{
	check(HasAuthority());
	(Team == ECVRTeam::Police ? SelectedPoliceVehicle : SelectedRobberVehicle) = VehicleId;
}

void ACVRPlayerState::SetEquippedOutfit(const TArray<FName>& Items)
{
	check(HasAuthority());
	EquippedOutfit = Items;
	OnRep_Outfit();
}

void ACVRPlayerState::OnRep_Outfit()
{
	if (ACVRCharacter* C = Cast<ACVRCharacter>(GetPawn())) C->ApplyOutfit();
	OnEconomyChanged.Broadcast();
}
