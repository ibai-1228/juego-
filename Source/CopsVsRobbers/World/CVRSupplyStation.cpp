#include "World/CVRSupplyStation.h"
#include "Characters/CVRCharacter.h"
#include "Characters/CVRHealthComponent.h"
#include "Catalog/CVRCatalogSubsystem.h"
#include "Core/CVRPlayerState.h"
#include "Core/CVRPlayerController.h"
#include "Components/BoxComponent.h"

#define LOCTEXT_NAMESPACE "CVRSupply"

ACVRSupplyStation::ACVRSupplyStation()
{
	bReplicates = true;
	InteractBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	InteractBox->SetBoxExtent(FVector(60.f));
	InteractBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractBox->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
	RootComponent = InteractBox;
}

bool ACVRSupplyStation::CanInteract(const ACVRCharacter* By) const
{
	return By && By->GetTeam() == Team;
}

FText ACVRSupplyStation::GetInteractPrompt(const ACVRCharacter* By) const
{
	return bOpensShop ? LOCTEXT("Shop", "Armería / Tienda") : LOCTEXT("Ammo", "Recoger munición");
}

void ACVRSupplyStation::OnInteractCompleted(ACVRCharacter* By)
{
	ACVRPlayerState* PS = By->GetPlayerState<ACVRPlayerState>();
	if (!PS) return;

	const float Now = GetWorld()->GetTimeSeconds();
	float& Last = LastUse.FindOrAdd(PS, -1000.f);
	if (Now - Last >= Cooldown)
	{
		Last = Now;
		By->RefillAmmo();
		// Chaleco: el mejor que posea el jugador.
		int32 BestArmor = 0;
		if (const UCVRCatalogSubsystem* Catalog = UCVRCatalogSubsystem::Get(this))
		{
			for (const FName& Id : PS->GetOwnedItems())
			{
				const FCVRShopItem* Item = Catalog->FindItem(Id);
				if (Item && Item->Category == ECVRItemCategory::Vest) BestArmor = FMath::Max(BestArmor, Item->Value);
			}
		}
		if (BestArmor > 0) By->GetHealth()->SetArmor(BestArmor);
	}
	if (bOpensShop)
	{
		if (auto* PC = Cast<ACVRPlayerController>(By->GetController())) PC->Client_OpenShop();
	}
}

#undef LOCTEXT_NAMESPACE
