#include "SGHealthComponent.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

USGHealthComponent::USGHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void USGHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(USGHealthComponent, Health);
}

float USGHealthComponent::ApplyDamage(float Amount, AController* Instigator)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || IsDead() || Amount <= 0.f)
	{
		return 0.f;
	}
	const float Applied = FMath::Min(Amount, Health);
	Health -= Applied;
	OnDamaged.Broadcast(GetOwner(), Applied, Instigator);
	if (IsDead())
	{
		OnDeath.Broadcast(GetOwner(), Instigator);
	}
	return Applied;
}
