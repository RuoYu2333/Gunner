#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunnerZombie.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class APlayerFormation;

UCLASS()
class GUNNER_API AGunnerZombie : public AActor
{
    GENERATED_BODY()

public:
    static constexpr float StandingHalfHeight = 132.0f;

    AGunnerZombie();
    virtual void Tick(float DeltaSeconds) override;
    void ReceiveProjectileDamage(float Damage);

    // 由生成方注入编队引用，用于到达判定与接触伤害
    void SetFormation(APlayerFormation* InFormation);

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

    // 推进速度（cm/s），默认值与旧硬编码 95 保持一致
    UPROPERTY(EditAnywhere, Category = "Zombie|Move")
    float MoveSpeed = 95.0f;

    // 与编队的纵向距离小于该值视为接触
    UPROPERTY(EditAnywhere, Category = "Zombie|Move")
    float StopDistanceY = 200.0f;

    // 接触时对编队造成的伤害
    UPROPERTY(EditAnywhere, Category = "Zombie|Combat")
    float ContactDamage = 20.0f;

    // 弱引用：编队被销毁后自动失效，避免悬挂指针
    TWeakObjectPtr<APlayerFormation> Formation;

    bool bReached = false;

    float Health = 30.0f;
    float HitTimeRemaining = 0.0f;
};
