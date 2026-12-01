#include "Core/CVRMenuGameMode.h"
#include "Core/CVRGameState.h"
#include "Core/CVRPlayerController.h"
#include "Core/CVRPlayerState.h"
#include "Online/CVRSessionSubsystem.h"
#include "Engine/GameInstance.h"

ACVRMenuGameMode::ACVRMenuGameMode()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ACVRMenuGameMode::InitGameState()
{
	Super::InitGameState();
	if (ACVRGameState* GS = GetGameState<ACVRGameState>()) GS->bIsMenuWorld = true;
}

void ACVRMenuGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Sin personaje: el equipo preferido decide qué artículos y vehículos se muestran.
	ACVRPlayerState* PS = NewPlayer->GetPlayerState<ACVRPlayerState>();
	const UCVRSessionSubsystem* Session = GetGameInstance()->GetSubsystem<UCVRSessionSubsystem>();
	if (PS && Session) PS->SetTeam(Session->GetPreferredTeam());
}

void ACVRMenuGameMode::HandleTeamSelection(ACVRPlayerController* PC, ECVRTeam Team)
{
	ACVRPlayerState* PS = PC ? PC->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (PS && Team != ECVRTeam::None) PS->SetTeam(Team);
}
