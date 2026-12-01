#include "Core/CVRGameState.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Net/UnrealNetwork.h"

void ACVRGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRGameState, TotalStolen);
	DOREPLIFETIME(ACVRGameState, TotalArrests);
	DOREPLIFETIME(ACVRGameState, TimeOfDayMinutes);
	DOREPLIFETIME(ACVRGameState, bIsMenuWorld);
}

void ACVRGameState::PushAlert(const FCVRPoliceAlert& Alert)
{
	check(HasAuthority());
	ActiveAlerts.Add(Alert);
	// Mantener solo los avisos de los últimos 5 minutos.
	const float Now = GetServerWorldTimeSeconds();
	ActiveAlerts.RemoveAll([Now](const FCVRPoliceAlert& A) { return Now - A.ServerTime > 300.f; });

	for (APlayerState* PS : PlayerArray)
	{
		const ACVRPlayerState* CPS = Cast<ACVRPlayerState>(PS);
		if (CPS && CPS->GetTeam() == ECVRTeam::Police)
		{
			if (ACVRPlayerController* PC = Cast<ACVRPlayerController>(CPS->GetOwningController()))
			{
				PC->Client_ReceivePoliceAlert(Alert);
			}
		}
	}
}

int32 ACVRGameState::CountTeam(ECVRTeam Team) const
{
	int32 Count = 0;
	for (const APlayerState* PS : PlayerArray)
	{
		if (const ACVRPlayerState* CPS = Cast<ACVRPlayerState>(PS))
		{
			Count += CPS->GetTeam() == Team ? 1 : 0;
		}
	}
	return Count;
}
