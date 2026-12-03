#include "Online/CVRSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

void UCVRSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadConfig();
}

void UCVRSessionSubsystem::SetPreferredTeam(ECVRTeam Team)
{
	if (Team == ECVRTeam::None) return;
	PreferredTeam = Team;
	SaveConfig(); // Saved/Config/<plataforma>/Game.ini del jugador
}

FString UCVRSessionSubsystem::TeamOption(ECVRTeam Team)
{
	return Team == ECVRTeam::Police ? TEXT("Team=Police") : TEXT("Team=Robbers");
}

FString UCVRSessionSubsystem::ResolveGameplayMap() const
{
	return FPackageName::DoesPackageExist(GameplayMap) ? GameplayMap : FallbackGameplayMap;
}

void UCVRSessionSubsystem::StartSinglePlayer()
{
	UGameplayStatics::OpenLevel(this, FName(*ResolveGameplayMap()), true, TeamOption(PreferredTeam));
}

void UCVRSessionSubsystem::HostGame()
{
	UGameplayStatics::OpenLevel(this, FName(*ResolveGameplayMap()), true, TEXT("listen?") + TeamOption(PreferredTeam));
}

void UCVRSessionSubsystem::JoinGame(const FString& Address)
{
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (!PC || Address.TrimStartAndEnd().IsEmpty()) return;
	PC->ClientTravel(Address.TrimStartAndEnd() + TEXT("?") + TeamOption(PreferredTeam), TRAVEL_Absolute);
}

void UCVRSessionSubsystem::ReturnToMainMenu()
{
	UGameplayStatics::OpenLevel(this, FName(*MainMenuMap), true);
}
