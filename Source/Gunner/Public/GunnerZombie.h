#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunnerZombie.generated.h"

class UCapsuleComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAnimSequence;
class UMaterialInterface;
class APlayerFormation;

/**
 * 僵尸原型（类型）配置：一种僵尸类型的全部差异（模型/动画/体型/血量/速度/伤害/积分/受击减速）
 * 都用数据描述，由 AGunnerSpawner 按原型批量生成，不需要为每种类型单独做蓝图子类。
 * 属性倍率以 AGunnerZombie 的基础值（Basic 档：Health=100 / MoveSpeed=80 / ContactDamage=20）为基准相乘。
 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerZombieArchetype
{
    GENERATED_BODY()

    // 类型标识：日志与波次权重表按它匹配（如 Basic / Enhanced / Runner / Titan）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype")
    FName TypeId = TEXT("Basic");

    // 骨骼网格；为空时使用 AGunnerZombie 类默认网格（Zombie_Basic）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Visual")
    TObjectPtr<USkeletalMesh> SkeletalMesh = nullptr;

    // 行走 / 受击 / 死亡动画；为空时回退到类默认动画
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Visual")
    TObjectPtr<UAnimSequence> WalkAnimation = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Visual")
    TObjectPtr<UAnimSequence> HitAnimation = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Visual")
    TObjectPtr<UAnimSequence> DeathAnimation = nullptr;

    // 体型缩放：同时影响显示大小与受击胶囊（Titan 更大、Runner 更小）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Visual",
        meta = (ClampMin = "0.2", ClampMax = "4.0", UIMin = "0.2", UIMax = "4.0"))
    float BodyScale = 1.0f;

    // 击杀积分：被子弹击杀时计入总分
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Stats", meta = (ClampMin = "0"))
    int32 ScoreValue = 10;

    // 每个被击杀的敌人独立判定一次。百分数再乘以对应模式的掉率倍率。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Stats",
        meta = (DisplayName = "武器升级掉率（%）", ClampMin = "0", ClampMax = "100"))
    float WeaponDropPercent = 2.f;

    // 血量倍率（基础 100：Basic x1=100，Enhanced x1.5=150，Runner x0.8=80，Titan x5=500）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Stats", meta = (ClampMin = "0.05", UIMin = "0.05"))
    float HealthMultiplier = 1.0f;

    // 移动速度倍率（基础 80cm/s：Basic x1=80，Enhanced x0.9=72，Runner x1.9=152，Titan x0.5=40）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Stats", meta = (ClampMin = "0.05", UIMin = "0.05"))
    float MoveSpeedMultiplier = 1.0f;

    // 接触伤害倍率（基础 20：Basic x1=20，Enhanced x1.75=35，Runner x0.75=15，Titan x2.5=50）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Stats", meta = (ClampMin = "0.0", UIMin = "0.0"))
    float ContactDamageMultiplier = 1.0f;

    // 受击减速倍率：中弹后移动速度乘以该倍率（1 = 不减速，越小减速越狠；Runner 0.35，Titan 0.95）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Slow",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
    float HitSlowSpeedMultiplier = 0.5f;

    // 受击减速持续时间（秒）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Archetype|Slow",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "3.0"))
    float HitSlowDuration = 0.8f;
};

UCLASS(Blueprintable)
class GUNNER_API AGunnerZombie : public AActor
{
    GENERATED_BODY()

public:
    static constexpr float StandingHalfHeight = 132.0f;

    // 基础受击胶囊半径（Basic 档），体型缩放以此为基准
    static constexpr float BaseCapsuleRadius = 72.0f;

    // 防重叠预留间隔（cm）：生成排队与行进跟随都按「双方半径之和 + 该间隔」保持距离
    static constexpr float MinSeparationPadding = 16.0f;

    // 基础属性（Basic 档）：所有原型倍率都以这三个值为基准
    static constexpr float BaseHealth = 100.0f;
    static constexpr float BaseMoveSpeed = 80.0f;
    static constexpr float BaseContactDamage = 20.0f;

    AGunnerZombie();
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintCallable, Category = "Zombie|Combat")
    void ReceiveProjectileDamage(float Damage);

    // 由生成方注入编队引用，用于到达判定与接触伤害
    void SetFormation(APlayerFormation* InFormation);
    void SetRouteMovement(bool bBoss);
    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    float GetHealthFraction() const { return FMath::Clamp(Health / InitialHealth, 0.f, 1.f); }

    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    bool IsBoss() const { return bIsBoss; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    bool IsOnRoute() const { return bOnRoute; }

    /**
     * 按原型配置刷新外观、属性与受击减速。
     * 生成器在 FinishSpawning 之前调用（此时尚未 BeginPlay，第一帧 Tick 前数值已就位）；
     * 也可在蓝图里对已生成的僵尸调用。
     */
    UFUNCTION(BlueprintCallable, Category = "Zombie|Archetype")
    void ApplyArchetype(const FGunnerZombieArchetype& Archetype);

    UFUNCTION(BlueprintPure, Category = "Zombie|Archetype")
    FName GetTypeId() const { return TypeId; }

    UFUNCTION(BlueprintCallable, Category = "Zombie|Move")
    void SetMoveSpeed(float NewSpeed) { MoveSpeed = FMath::Max(0.0f, NewSpeed); }

    UFUNCTION(BlueprintPure, Category = "Zombie|Move")
    float GetMoveSpeed() const { return MoveSpeed; }

    // 波次属性倍率：在原型/蓝图默认值基础上相乘，由 AGunnerSpawner 生成时调用
    UFUNCTION(BlueprintCallable, Category = "Zombie|Stats")
    void ApplyStatMultipliers(float HealthMultiplier, float MoveSpeedMultiplier, float ContactDamageMultiplier);

    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    int32 GetScoreValue() const { return ScoreValue; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    float GetWeaponDropPercent() const { return bIsBoss ? 0.f : WeaponDropPercent; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    float GetHealth() const { return Health; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    float GetContactDamage() const { return ContactDamage; }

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

    // 受击减速参数（按原型/蓝图配置）：倍率 1 = 不减速，越小越狠
    UFUNCTION(BlueprintPure, Category = "Zombie|Slow")
    float GetHitSlowSpeedMultiplier() const { return HitSlowSpeedMultiplier; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Slow")
    float GetHitSlowDuration() const { return HitSlowDuration; }

    // 当前实际推进速度（已计入减速），cm/s
    UFUNCTION(BlueprintPure, Category = "Zombie|Move")
    float GetCurrentMoveSpeed() const;

    // 当前受击胶囊半径（已按体型缩放），用于生成排队与防重叠
    UFUNCTION(BlueprintPure, Category = "Zombie|Move")
    float GetBodyRadius() const;

    // 是否存活（被击杀后 Health 归零，不再参与占位/防重叠计算）
    UFUNCTION(BlueprintPure, Category = "Zombie|Stats")
    bool IsAliveZombie() const { return Health > 0.0f; }

protected:
    virtual void BeginPlay() override;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "基础推进速度", ClampMin = "0"))
    float RouteBaseSpeed = 360.f;

    // 实际推进速度为基础推进速度加原型当前速度乘以此系数。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "原型速度系数", ClampMin = "0"))
    float RouteSpeedScale = 1.65f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "开始追踪距离", ClampMin = "0"))
    float ChaseStartDistance = 1220.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "锁定冲刺方向距离", ClampMin = "0"))
    float ChaseStopDistance = 400.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "追踪横移速度", ClampMin = "0"))
    float ChaseSpeed = 74.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "疾行者横移速度", ClampMin = "0"))
    float RunnerChaseSpeed = 185.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "接触判定距离", ClampMin = "0"))
    float ContactDistance = 90.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|突围移动", meta = (DisplayName = "接触半径倍率", ClampMin = "0"))
    float ContactRadiusScale = 0.72f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "横向摆幅", ClampMin = "0"))
    float BossAmplitude = 320.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "横摆角速度（弧度/秒）", ClampMin = "0"))
    float BossAngularSpeed = 1.28f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "减速距离", ClampMin = "0"))
    float BossApproachDistance = 1400.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "接近速度", ClampMin = "1"))
    float BossApproachSpeed = 360.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "压制速度", ClampMin = "0"))
    float BossPressureSpeed = 64.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "登场后冲锋时间（秒）", ClampMin = "0"))
    float BossRushTime = 14.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "冲锋速度", ClampMin = "1"))
    float BossRushSpeed = 280.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领移动", meta = (DisplayName = "突破防线距离", ClampMin = "0"))
    float BossBreachDistance = 180.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Move",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "600.0"))
    float MoveSpeed = BaseMoveSpeed;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Move",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "600.0"))
    float StopDistanceY = 200.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Combat",
        meta = (ClampMin = "0.0"))
    float ContactDamage = BaseContactDamage;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Combat",
        meta = (ClampMin = "1.0"))
    float Health = BaseHealth;

    // 未使用原型时的基础掉率。ApplyArchetype 会用原型设置覆盖它。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Combat",
        meta = (DisplayName = "武器升级基础掉率（%）", ClampMin = "0", ClampMax = "100"))
    float WeaponDropPercent = 2.f;

    // 受击减速：每次中弹（非致命）后移动速度乘以此倍率，0 = 定身、1 = 不减速
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Slow",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
    float HitSlowSpeedMultiplier = 0.5f;

    // 受击减速持续时间（秒）；连续命中会刷新持续时间
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zombie|Slow",
        meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "3.0"))
    float HitSlowDuration = 0.8f;

private:
    void AdvanceOnRoute(APlayerFormation* Target, float DeltaSeconds);
    bool bOnRoute = false;
    bool bIsBoss = false;
    float InitialHealth = 1.0f;
    float RouteAge = 0.0f;
    // 设置骨骼网格并按 HalfHeight 自适应缩放，统一套用共享图集材质
    void SetupMeshVisual(USkeletalMesh* NewMesh, float HalfHeight);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zombie", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UCapsuleComponent> Capsule;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zombie", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USkeletalMeshComponent> Mesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zombie|Visual", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UMaterialInterface> MeshColorMaterial;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zombie|Visual", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAnimSequence> WalkAnimation;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zombie|Visual", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAnimSequence> HitAnimation;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Zombie|Visual", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAnimSequence> DeathAnimation;

    // 网格加载失败时的可见占位体，仅用于验证行走
    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> DebugMesh;

    // 当前生效的原型标识与击杀积分
    FName TypeId = TEXT("Basic");
    int32 ScoreValue = 10;

    float LogAccumulator = 0.0f;

    TWeakObjectPtr<APlayerFormation> Formation;

    bool bReached = false;
    float HitTimeRemaining = 0.0f;

    // 本帧是否被前方同车道僵尸挡住（仅日志诊断用）
    bool bBlockedByAhead = false;

    // 当前生效的减速：剩余时间与倍率
    float SlowTimeRemaining = 0.0f;
    float ActiveSlowMultiplier = 1.0f;
};
