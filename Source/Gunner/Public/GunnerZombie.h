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
};
