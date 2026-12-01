#include "Profile/CVRProfileSubsystem.h"
#include "Profile/CVRProfileSaveGame.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	class FLocalSaveGameStore final : public ICVRProfileStore
	{
	public:
		static FString Slot(const FString& Key)
		{
			// Las claves de Steam son numéricas; se sanea por si acaso.
			FString Safe = Key;
			for (TCHAR& C : Safe) { if (!FChar::IsAlnum(C)) C = TEXT('_'); }
			return TEXT("Profile_") + Safe;
		}

		virtual bool Load(const FString& Key, FCVRProfile& Out) override
		{
			if (const UCVRProfileSaveGame* S = Cast<UCVRProfileSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot(Key), 0)))
			{
				Out = S->Profile;
				return true;
			}
			return false;
		}

		virtual void Save(const FString& Key, const FCVRProfile& Profile) override
		{
			UCVRProfileSaveGame* S = Cast<UCVRProfileSaveGame>(UGameplayStatics::CreateSaveGameObject(UCVRProfileSaveGame::StaticClass()));
			S->Profile = Profile;
			// Síncrono: el perfil debe estar en disco antes de un cambio de mapa (el menú lo vuelve a leer).
			UGameplayStatics::SaveGameToSlot(S, Slot(Key), 0);
		}
	};
}

void UCVRProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Store = MakeUnique<FLocalSaveGameStore>();
}

FString UCVRProfileSubsystem::KeyFor(const APlayerState* PS)
{
	if (!PS) return FString();
	const FUniqueNetIdRepl& Id = PS->GetUniqueId();
	return Id.IsValid() ? Id.ToString() : PS->GetPlayerName();
}

FCVRProfile UCVRProfileSubsystem::LoadOrCreate(const FString& PlayerKey)
{
	FCVRProfile P;
	if (Store && !PlayerKey.IsEmpty()) Store->Load(PlayerKey, P);
	return P;
}

void UCVRProfileSubsystem::Save(const FString& PlayerKey, const FCVRProfile& Profile)
{
	if (Store && !PlayerKey.IsEmpty()) Store->Save(PlayerKey, Profile);
}
