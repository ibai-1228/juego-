#pragma once

#include "CoreMinimal.h"
#include "Core/CVRGameMode.h"
#include "CVRMenuGameMode.generated.h"

/**
 * Modo del mapa de menú principal (L_MainMenu). Es una partida local sin personajes:
 * reutiliza la economía, el perfil y las validaciones del servidor, así que la tienda,
 * el garaje y la personalización del menú funcionan exactamente igual que dentro del juego.
 */
UCLASS()
class COPSVSROBBERS_API ACVRMenuGameMode : public ACVRGameMode
{
	GENERATED_BODY()

public:
	ACVRMenuGameMode();
	virtual void InitGameState() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void HandleTeamSelection(ACVRPlayerController* PC, ECVRTeam Team) override;
};
