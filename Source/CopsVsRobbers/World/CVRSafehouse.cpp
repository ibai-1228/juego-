#include "World/CVRSafehouse.h"
#include "Characters/CVRCharacter.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRPlayerState.h"
#include "Components/BoxComponent.h"

#define LOCTEXT_NAMESPACE "CVRSafehouse"

ACVRSafehouse::ACVRSafehouse()
{
	bReplicates = true;
	InteractBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	InteractBox->SetBoxExtent(FVector(60.f));
	InteractBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractBox->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
	RootComponent = InteractBox;
}

bool ACVRSafehouse::CanInteract(const ACVRCharacter* By) const
{
	const ACVRPlayerState* PS = By ? By->GetPlayerState<ACVRPlayerState>() : nullptr;
	return PS && By->GetTeam() == ECVRTeam::Robbers && PS->GetCarriedCash() > 0;
}

FText ACVRSafehouse::GetInteractPrompt(const ACVRCharacter* By) const
{
	const ACVRPlayerState* PS = By ? By->GetPlayerState<ACVRPlayerState>() : nullptr;
	if (PS && PS->GetWantedLevel() > 0) return LOCTEXT("Hot", "Te están buscando: pierde a la policía primero");
	return LOCTEXT("Deposit", "Mantén [E] para blanquear el botín");
}

void ACVRSafehouse::OnInteractCompleted(ACVRCharacter* By)
{
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->LaunderLoot(By, LaunderingFee);
}

#undef LOCTEXT_NAMESPACE
