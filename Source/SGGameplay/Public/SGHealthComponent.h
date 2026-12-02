#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SGHealthComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FSGOnDeath, AActor* /*Victim*/, AController* /*Killer*/);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FSGOnDamaged, AActor* /*Victim*/, float /*Amount*/, AController* /*Instigator*/);

/** Server-owned health. Clients only read the replicated value. */
UCLASS(ClassGroup = (Stormglass), meta = (BlueprintSpawnableComponent))
class SGGAMEPLAY_API USGHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USGHealthComponent();

	/** Server only. Returns the damage actually applied. */
	float ApplyDamage(float Amount, AController* Instigator);

	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	bool IsDead() const { return Health <= 0.f; }

	/** Fires on the server when health reaches zero. */
	FSGOnDeath OnDeath;

	/** Fires on the server for every hit that takes health, the killing one included (before OnDeath). */
	FSGOnDamaged OnDamaged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float MaxHealth = 100.f;

	UPROPERTY(Replicated)
	float Health = 100.f;
};
