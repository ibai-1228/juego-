#include "World/CVRSafehouse.h"
#include "Characters/CVRCharacter.h"
#include "Core/CVRGameMode.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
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
	ACVRPlayerState* PS = By->GetPlayerState<ACVRPlayerState>();
	if (!PS || PS->GetWantedLevel() > 0) return;

	const int32 Gross = PS->GetCarriedCash();
	PS->TakeCarriedCash();
	const int32 Net = FMath::RoundToInt(Gross * (1.f - LaunderingFee));
	PS->AddBank(Net);
	if (ACVRGameMode* GM = GetWorld()->GetAuthGameMode<ACVRGameMode>()) GM->OnCashDeposited(PS, Net);
	if (auto* PC = Cast<ACVRPlayerController>(By->GetController()))
	{
		PC->Client_Notify(FText::Format(LOCTEXT("Done", "Blanqueados ${0}"), Net));
	}
}

#undef LOCTEXT_NAMESPACE
