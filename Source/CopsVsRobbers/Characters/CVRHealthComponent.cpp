#include "Characters/CVRHealthComponent.h"
#include "Net/UnrealNetwork.h"

UCVRHealthComponent::UCVRHealthComponent()
{
	SetIsReplicatedByDefault(true);
}

void UCVRHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UCVRHealthComponent, Health);
	DOREPLIFETIME(UCVRHealthComponent, Armor);
}

void UCVRHealthComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority()) Health = MaxHealth;
}

float UCVRHealthComponent::ApplyDamage(float Amount, AController* DamageInstigator)
{
	if (!GetOwner()->HasAuthority() || Amount <= 0.f || Health <= 0.f) return 0.f;

	const float Absorbed = FMath::Min(Armor, Amount * ArmorAbsorption);
	Armor -= Absorbed;
	const float Old = Health;
	Health = FMath::Clamp(Health - (Amount - Absorbed), 0.f, MaxHealth);
	OnRep_Health(Old);

	if (Health <= 0.f) OnHealthDepleted.Broadcast(DamageInstigator);
	return Old - Health;
}

void UCVRHealthComponent::Heal(float Amount)
{
	if (!GetOwner()->HasAuthority()) return;
	const float Old = Health;
	Health = FMath::Clamp(Health + Amount, 0.f, MaxHealth);
	OnRep_Health(Old);
}

void UCVRHealthComponent::ResetHealth()
{
	Heal(MaxHealth);
}

void UCVRHealthComponent::SetArmor(float NewArmor)
{
	if (GetOwner()->HasAuthority()) Armor = FMath::Clamp(NewArmor, 0.f, MaxArmor);
}

void UCVRHealthComponent::OnRep_Health(float OldHealth)
{
	OnHealthChanged.Broadcast(Health, Health - OldHealth);
}
