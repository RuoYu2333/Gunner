#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunnerZombie.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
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
    UFUNCTION(BlueprintCallable, Category = "Zombie|Move")
    void SetMoveSpeed(float NewSpeed) { MoveSpeed = FMath::Max(0.0f, NewSpeed); }

    UFUNCTION(BlueprintPure, Category = "Zombie|Move")
    float GetMoveSpeed() const { return MoveSpeed; }

    // 波次属性倍率：在蓝图默认值基础上相乘，由 AGunnerSpawner 生成时调用
    UFUNCTION(BlueprintCallable, Category = "Zombie|Stats")
    void ApplyStatMultipliers(float HealthMultiplier, float MoveSpeedMultiplier, float ContactDamageMultiplier);

    /**
     * 蓝图可调用的减速接口：Duration 秒内移动速度乘以 SpeedMultiplier（0 = 定身，1 = 不减速）。
     * 重复调用取更慢的倍率与更长的剩余时间，不会被弱减速覆盖掉强减速。
     */
    UFUNCTION(BlueprintCallable, Category = "Zombie|Slow")
    void ApplySlow(float SpeedMultiplier, float Duration);

    UFUNCTION(BlueprintCallable, Category = "Zombie|Slow")
    void ClearSlow();

    UFUNCTION(BlueprintPure, Category = "Zombie|Slow")
    bool IsSlowed() const { return SlowTimeRemaining > 0.0f; }

    // 当前实际推进速度（已计入减速），cm/s
    UFUNCTION(BlueprintPure, Category = "Zombie|Move")
    float GetCurrentMoveSpeed() const;

protected:
    virtual void BeginPlay() override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Move",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "600.0"))
    float MoveSpeed = 95.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Move",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "600.0"))
    float StopDistanceY = 200.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Combat",
        meta = (ClampMin = "0.0"))
    float ContactDamage = 40.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Combat",
        meta = (ClampMin = "1.0"))
    float Health = 30.0f;

    // 受击减速：每次中弹（非致命）后移动速度乘以此倍率，0 = 定身、1 = 不减速
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Slow",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
    float HitSlowSpeedMultiplier = 0.5f;

    // 受击减速持续时间（秒）；连续命中会刷新持续时间
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Slow",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "3.0"))
    float HitSlowDuration = 0.8f;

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

    // 网格加载失败时的可见占位体，仅用于验证行走
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> DebugMesh;

    float LogAccumulator = 0.0f;


    TWeakObjectPtr<APlayerFormation> Formation;

    bool bReached = false;
    float HitTimeRemaining = 0.0f;

    // 当前生效的减速：剩余时间与倍率
    float SlowTimeRemaining = 0.0f;
    float ActiveSlowMultiplier = 1.0f;
};
