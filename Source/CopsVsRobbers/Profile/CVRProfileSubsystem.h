#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Profile/CVRProfileStore.h"
#include "CVRProfileSubsystem.generated.h"

/** Carga y guarda perfiles de jugador. Solo se usa en la máquina con autoridad. */
UCLASS()
class COPSVSROBBERS_API UCVRProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Clave estable del jugador: id de Steam si existe; si no, nombre (solo desarrollo). */
	static FString KeyFor(const APlayerState* PS);

	FCVRProfile LoadOrCreate(const FString& PlayerKey);
	void Save(const FString& PlayerKey, const FCVRProfile& Profile);

	/** Permite sustituir el almacén (p. ej. backend online en servidor dedicado). */
	void SetStore(TUniquePtr<ICVRProfileStore> NewStore) { Store = MoveTemp(NewStore); }

private:
	TUniquePtr<ICVRProfileStore> Store;
};
