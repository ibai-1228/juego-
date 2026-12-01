#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/CVRPlayerState.h"
#include "CVRProfileSaveGame.generated.h"

UCLASS()
class COPSVSROBBERS_API UCVRProfileSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame) FCVRProfile Profile;
};
