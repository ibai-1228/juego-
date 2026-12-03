#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/CVRTypes.h"
#include "CVRSessionSubsystem.generated.h"

/**
 * Cómo se entra a una partida desde el menú principal.
 * Hoy: un jugador, crear partida (listen server) y unirse por IP. Las sesiones de Steam
 * (lista de servidores, invitaciones) se añaden aquí en la Fase 11 sin cambiar la interfaz.
 */
UCLASS(Config = Game)
class COPSVSROBBERS_API UCVRSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Sesion") ECVRTeam GetPreferredTeam() const { return PreferredTeam; }
	UFUNCTION(BlueprintCallable, Category = "Sesion") void SetPreferredTeam(ECVRTeam Team);

	UFUNCTION(BlueprintCallable, Category = "Sesion") void StartSinglePlayer();
	UFUNCTION(BlueprintCallable, Category = "Sesion") void HostGame();
	UFUNCTION(BlueprintCallable, Category = "Sesion") void JoinGame(const FString& Address);
	UFUNCTION(BlueprintCallable, Category = "Sesion") void ReturnToMainMenu();

	static FString TeamOption(ECVRTeam Team);

private:
	/** Ciudad generada por Scripts/build_city.py; si no existe se usa el mapa de pruebas. */
	UPROPERTY(Config) FString GameplayMap = TEXT("/Game/Maps/L_City");
	UPROPERTY(Config) FString FallbackGameplayMap = TEXT("/Game/Maps/L_Sandbox");
	FString ResolveGameplayMap() const;
	UPROPERTY(Config) FString MainMenuMap = TEXT("/Game/Maps/L_MainMenu");
	UPROPERTY(Config) ECVRTeam PreferredTeam = ECVRTeam::Robbers;
};
