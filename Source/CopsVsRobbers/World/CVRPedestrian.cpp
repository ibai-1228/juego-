#include "World/CVRPedestrian.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "AI/NavigationSystemBase.h"
#include "NavigationSystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ACVRPedestrian::ACVRPedestrian()
{
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	SetNetCullDistanceSquared(FMath::Square(15000.f));
}

void ACVRPedestrian::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACVRPedestrian, bPanicking);
	DOREPLIFETIME(ACVRPedestrian, bDead);
}

void ACVRPedestrian::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(WanderTimer, this, &ACVRPedestrian::Wander, FMath::FRandRange(4.f, 9.f), true, FMath::FRand() * 2.f);
	}
}

void ACVRPedestrian::Wander()
{
	if (bPanicking) return;
	AAIController* AI = Cast<AAIController>(GetController());
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Dest;
	if (AI && Nav && Nav->GetRandomReachablePointInRadius(GetActorLocation(), WanderRadius, Dest))
	{
		AI->MoveToLocation(Dest.Location, 50.f);
	}
}

void ACVRPedestrian::Panic(const FVector& ThreatLocation)
{
	if (!HasAuthority() || Health <= 0.f) return;
	bPanicking = true;
	OnRep_Panicking();

	AAIController* AI = Cast<AAIController>(GetController());
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (AI && Nav)
	{
		const FVector Away = (GetActorLocation() - ThreatLocation).GetSafeNormal2D();
		FNavLocation Dest;
		if (Nav->ProjectPointToNavigation(GetActorLocation() + Away * 2500.f, Dest, FVector(800.f)))
		{
			AI->MoveToLocation(Dest.Location, 100.f);
		}
	}
	GetWorldTimerManager().SetTimer(PanicTimer, this, &ACVRPedestrian::EndPanic, PanicDuration, false);
}

void ACVRPedestrian::EndPanic()
{
	bPanicking = false;
	OnRep_Panicking();
}

void ACVRPedestrian::OnRep_Panicking()
{
	GetCharacterMovement()->MaxWalkSpeed = bPanicking ? RunSpeed : WalkSpeed;
	OnPanicChanged(bPanicking);
}

float ACVRPedestrian::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f) return 0.f;
	Health -= Damage;
	if (Health <= 0.f)
	{
		GetWorldTimerManager().ClearAllTimersForObject(this);
		DetachFromControllerPendingDestroy();
		bDead = true;
		OnRep_Dead();
		SetLifeSpan(20.f);
	}
	else
	{
		Panic(DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation());
	}
	return Damage;
}

void ACVRPedestrian::OnRep_Dead()
{
	if (!bDead) return;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	OnKilled();
}
