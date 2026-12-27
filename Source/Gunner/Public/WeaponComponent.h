#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GunnerWeapon.h"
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

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void SetFireRateScale(float Scale);

    UFUNCTION(BlueprintSetter)
    void SetFireInterval(float Seconds);

    UFUNCTION(BlueprintSetter)
    void SetAutoFire(bool bEnabled);

    UFUNCTION(BlueprintPure, Category = "Weapon")
    float GetEffectiveFireInterval() const;

    float EstimateGateHitsPerSecond(EGunnerWeapon Type, float HalfWidth, float Distance) const;

    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool IsFiring() const;

    UFUNCTION(BlueprintCallable, Category = "Weapon")
    void Fire();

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
    UPROPERTY(EditAnywhere, BlueprintSetter = SetFireInterval,
        Category = "Weapon", meta = (ClampMin = "0.01"))
    float FireInterval = 0.25f;

    // 强化后实际开火间隔的下限，单位为秒。
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.01"))
    float MinFireInterval = 0.055f;

    // 枪口相对于士兵位置的世界坐标偏移
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Weapon")
    FVector MuzzleOffset = FVector(0.0f, 80.0f, 100.0f);

    // 是否自动射击
    UPROPERTY(EditAnywhere, BlueprintSetter = SetAutoFire, Category = "Weapon")
    bool bAutoFire = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|散弹枪", meta = (DisplayName = "弹丸数量", ClampMin = "1", ClampMax = "15"))
    int32 PelletCount = 5;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|散弹枪", meta = (DisplayName = "散射半角（度）", ClampMin = "0", ClampMax = "60"))
    float SpreadDegrees = 14.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|散弹枪", meta = (DisplayName = "单颗伤害倍率", ClampMin = "0"))
    float PelletDamage = 0.58f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|散弹枪", meta = (DisplayName = "开火间隔倍率", ClampMin = "0.01"))
    float ShotgunIntervalScale = 1.4f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|能量武器", meta = (DisplayName = "三级 · 喷火器"))
    FGunnerBeam Flame;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|能量武器", meta = (DisplayName = "四级 · 激光枪"))
    FGunnerBeam Laser;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|能量武器", meta = (DisplayName = "五级 · 激光炮"))
    FGunnerBeam Cannon;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|能量武器", meta = (DisplayName = "激光炮首次命中爆炸半径", ClampMin = "0"))
    float BlastRadius = 235.f;

private:
    const FGunnerBeam* GetBeam(EGunnerWeapon Type) const;
    void FireBeam(class APlayerFormation* Squad, class AGunnerRoute* Road, const FVector& Start,
        const FGunnerBeam& Beam, float Scale);
    float RateScale = 1.0f;
    FTimerHandle FireTimerHandle;
};
