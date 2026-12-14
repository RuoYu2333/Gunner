#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunnerZombie.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UAnimSequence;

UCLASS()
class GUNNER_API AGunnerZombie : public AActor
{
    GENERATED_BODY()

public:
    static constexpr float StandingHalfHeight = 132.0f;

    AGunnerZombie();
    virtual void Tick(float DeltaSeconds) override;
    void ReceiveProjectileDamage(float Damage);

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY()
    TObjectPtr<UCapsuleComponent> Capsule;

    UPROPERTY()
    TObjectPtr<USkeletalMeshComponent> Mesh;

    UPROPERTY()
    TObjectPtr<UAnimSequence> WalkAnimation;

    UPROPERTY()
    TObjectPtr<UAnimSequence> HitAnimation;

    UPROPERTY()
    TObjectPtr<UAnimSequence> DeathAnimation;

    float Health = 30.0f;
    float HitTimeRemaining = 0.0f;
};
