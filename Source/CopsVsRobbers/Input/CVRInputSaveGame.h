#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CVRInputSaveGame.generated.h"

/** Preferencias de control locales (cada jugador en su PC). */
UCLASS()
class COPSVSROBBERS_API UCVRInputSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() FString Bindings;
	UPROPERTY() float MouseSensitivity = 1.f;
	UPROPERTY() bool bInvertY = false;

	static constexpr const TCHAR* Slot = TEXT("InputSettings");
};
