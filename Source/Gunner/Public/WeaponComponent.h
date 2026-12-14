#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponComponent.generated.h"

class AProjectile;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class GUNNER_API UWeaponComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UWeaponComponent();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void StartFire();

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void StopFire();

protected:
    virtual void BeginPlay() override;

    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;

    // 子弹蓝图
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Weapon")
    TSubclassOf<AProjectile> ProjectileClass;

    // 射击间隔
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Weapon", meta = (ClampMin = "0.01"))
    float FireInterval = 0.25f;

    // 枪口相对于士兵位置的世界坐标偏移
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Weapon")
    FVector MuzzleOffset = FVector(0.0f, 80.0f, 100.0f);

    // 是否自动射击
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Weapon")
    bool bAutoFire = true;

private:
    FTimerHandle FireTimerHandle;

    void Fire();
};