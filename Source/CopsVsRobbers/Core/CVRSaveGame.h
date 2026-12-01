#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CVRSaveGame.generated.h"

/** Progresión persistente (guardada en el servidor por id de jugador). */
UCLASS()
class COPSVSROBBERS_API UCVRSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Bank = 0;
	UPROPERTY() int32 XP = 0;
	UPROPERTY() TArray<FName> OwnedItems;

	static FString SlotFor(const FString& PlayerId) { return FString::Printf(TEXT("Profile_%s"), *PlayerId); }
};
