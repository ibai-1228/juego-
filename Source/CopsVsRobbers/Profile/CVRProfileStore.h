#pragma once

#include "CoreMinimal.h"
#include "Core/CVRPlayerState.h"

/**
 * Dónde viven los perfiles. Hoy: archivos SaveGame en la máquina con autoridad
 * (un jugador / listen server / servidor dedicado). Mañana: un backend HTTP propio
 * implementando esta misma interfaz, sin tocar el resto del juego.
 */
class ICVRProfileStore
{
public:
	virtual ~ICVRProfileStore() = default;
	virtual bool Load(const FString& PlayerKey, FCVRProfile& OutProfile) = 0;
	virtual void Save(const FString& PlayerKey, const FCVRProfile& Profile) = 0;
};
