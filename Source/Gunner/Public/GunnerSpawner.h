#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunnerZombie.h"
#include "GunnerSpawner.generated.h"

class APlayerFormation;

/**
 * 波次里对某一种僵尸类型的权重：Weight 越大越容易被抽中（Weight=0 不会出）。
 * TypeId 需与 Spawner 的 ZombieTypes 中某个原型的 TypeId 一致。
 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerZombieTypeWeight
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Types")
    FName TypeId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Types", meta = (ClampMin = "0.0", UIMin = "0.0"))
    float Weight = 1.0f;
};

/**
 * 单个波次的配置：数量、节奏、出怪类型权重与僵尸属性倍率，全部可在蓝图里改。
 * 属性倍率会叠加在僵尸原型（ZombieTypes）算出的属性之上。
 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerWaveConfig
{
    GENERATED_BODY()

    // 本波僵尸数量
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "1", UIMin = "1"))
    int32 ZombieCount = 3;

    // 平均每只敌人的出生间隔。每组等待时间为实际出生只数乘以此间隔。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0.05", UIMin = "0.05"))
    float SpawnInterval = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (DisplayName = "每组同时出现数量", ClampMin = "1", ClampMax = "24"))
    int32 GroupSize = 1;

    // 本波开始前的等待时间（秒）：第一波是开局延迟，后续波次是波间间隔
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0.0", UIMin = "0.0"))
    float StartDelay = 1.0f;

    // 本波各类型的出现权重；为空时在 Spawner 的全部原型中等权随机
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Types")
    TArray<FGunnerZombieTypeWeight> TypeWeights;

    // 旧路径（Spawner 未配置 ZombieTypes 时生效）：本波指定僵尸蓝图类，为空则用 DefaultZombieClass
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Legacy")
    TSubclassOf<AGunnerZombie> ZombieClass;

    // 本波僵尸血量倍率（叠加在原型/蓝图属性上）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Stats", meta = (ClampMin = "0.05", UIMin = "0.05"))
    float HealthMultiplier = 1.0f;

    // 本波僵尸推进速度倍率
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Stats", meta = (ClampMin = "0.05", UIMin = "0.05"))
    float MoveSpeedMultiplier = 1.0f;

    // 本波僵尸接触伤害倍率
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave|Stats", meta = (ClampMin = "0.0", UIMin = "0.0"))
    float ContactDamageMultiplier = 1.0f;

    int32 NextGroupSize(int32 Remaining, int32 Alive, int32 AliveLimit) const
    {
        const int32 Count = FMath::Min(GroupSize, Remaining);
        return AliveLimit > 0 ? FMath::Clamp(AliveLimit - Alive, 0, Count) : Count;
    }
};

/** 仅作用于本局开头的几波。 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerOpeningWaves
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opening", meta = (DisplayName = "降低难度的波数", ClampMin = "0"))
    int32 WaveCount = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opening", meta = (DisplayName = "首波额外准备时间（秒）", ClampMin = "0"))
    float ExtraDelay = 4.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opening", meta = (DisplayName = "出怪间隔倍率", ClampMin = "0.05"))
    float IntervalScale = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opening", meta = (DisplayName = "敌人血量倍率", ClampMin = "0.05"))
    float HealthScale = .55f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opening", meta = (DisplayName = "敌人速度倍率", ClampMin = "0.05"))
    float SpeedScale = .8f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opening", meta = (DisplayName = "接触伤害倍率", ClampMin = "0"))
    float DamageScale = .5f;

    void Apply(FGunnerWaveConfig& Wave, int32 WaveIndex) const;
};

/** 从波次表最后一行向后计算，无需预先填满波次表。 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerWaveGrowth
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "每波增加敌人数", ClampMin = "0"))
    int32 EnemiesPerWave = 3;

    // 为 0 时沿用最后一行的每组数量。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "每隔几波每组增加一只", ClampMin = "0"))
    int32 WavesPerGroupIncrease = 4;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "每组数量上限", ClampMin = "1", ClampMax = "24"))
    int32 MaxGroupSize = 6;

    // 相对最后一波的血量，额外波数 n 的倍率为 1 + 一次系数 × n + 二次系数 × n²。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "血量一次系数", ClampMin = "0"))
    float HealthLinear = .25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "血量二次系数", ClampMin = "0"))
    float HealthQuadratic = .075f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "每波增加移动速度倍率", ClampMin = "0"))
    float SpeedPerWave = .105f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "移动速度倍率上限", ClampMin = "0.05"))
    float MaxSpeedMultiplier = 3.6f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "每波增加接触伤害倍率", ClampMin = "0"))
    float DamagePerWave = .04f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "接触伤害倍率上限", ClampMin = "0"))
    float MaxDamageMultiplier = 1.9f;

    // 每波提高出怪频率，同时缩短清场后的等待时间。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "每波增加出怪频率倍率", ClampMin = "0"))
    float SpawnRatePerWave = .32f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "最短出怪间隔（秒）", ClampMin = "0.05"))
    float MinSpawnInterval = .12f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (DisplayName = "最短波间等待（秒）", ClampMin = "0"))
    float MinWaveDelay = .6f;

    void Apply(FGunnerWaveConfig& Wave, int32 ExtraWaves) const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGunnerWaveStartedSignature, int32, WaveIndex, int32, TotalWaves);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGunnerWaveClearedSignature, int32, WaveIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGunnerAllWavesFinishedSignature);

/**
 * 持续刷怪 / 波次刷怪器。
 * 由 AGunnerGameMode 自动生成（SpawnerClass 可配），也可以在关卡里直接摆一个蓝图子类覆盖默认配置。
 * 每波流程：StartDelay 等待 -> 分组出怪 -> 清场 -> OnWaveCleared -> 下一波。
 */
UCLASS(Blueprintable)
class GUNNER_API AGunnerSpawner : public AActor
{
    GENERATED_BODY()

public:
    AGunnerSpawner();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    // ---------- 蓝图配置：僵尸原型 ----------

    /**
     * 僵尸原型表（通用生成系统的数据源）：网格/动画/体型/积分/血量·速度·伤害倍率/受击减速都配置在这里。
     * 非空时生成器统一用同一个僵尸类生成并按原型施加差异；为空时退回旧的按蓝图类生成路径。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Archetypes", meta = (TitleProperty = "TypeId"))
    TArray<FGunnerZombieArchetype> ZombieTypes;

    // ---------- 蓝图配置：波次 ----------

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|突围生成", meta = (DisplayName = "突围普通敌人体型倍率", ClampMin = "0.01"))
    float RouteBodyScale = 0.84f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|突围生成", meta = (DisplayName = "突围接触伤害倍率", ClampMin = "0"))
    float RouteDamageScale = 0.62f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|突围生成", meta = (DisplayName = "首领体型（绝对值）", ClampMin = "0.2", ClampMax = "4"))
    float BossBodyScale = 2.3f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|突围生成", meta = (DisplayName = "首领击杀分", ClampMin = "0"))
    int32 BossScore = 1000;

    // 两种模式共用的敌人蓝图，提供基础血量、速度、伤害和追踪行为。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves")
    TSubclassOf<AGunnerZombie> DefaultZombieClass;

    // 依次执行一次。开启无限波次时，表末一行还会作为后续成长的基准。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves", meta = (TitleProperty = "{ZombieCount} × {SpawnInterval} s"))
    TArray<FGunnerWaveConfig> Waves;

    // 将开局倍率叠加在波次表上，不修改原始波次。把波数设为 0 可以关闭。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|无尽开局", meta = (DisplayName = "开局难度"))
    FGunnerOpeningWaves Opening;

    // 关闭后仅执行表内的有限波次。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|无尽成长", meta = (DisplayName = "无限波次"))
    bool bInfiniteWaves = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|无尽成长", meta = (DisplayName = "波次成长", EditCondition = "bInfiniteWaves"))
    FGunnerWaveGrowth Growth;

    // 同屏存活僵尸上限，<=0 表示不限制；达到上限时暂停出怪，等有位置再继续
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves", meta = (ClampMin = "0"))
    int32 MaxAliveZombies = 24;

    // 进入关卡后自动开始刷怪；关闭后需在蓝图里调用 StartSpawning
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves")
    bool bAutoStart = true;

    // ---------- 蓝图配置：生成位置 ----------

    // 各条道路的 X 坐标，每次出怪随机挑一条
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Layout")
    TArray<float> LaneXs;

    // 出怪点相对编队的纵向距离（Y）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Layout")
    float SpawnDistanceY = 1150.0f;

    // 两侧道路额外拉远的距离，形成中间靠前的梯形站位
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Layout")
    float SideLaneExtraDistanceY = 160.0f;

    // ---------- 蓝图事件 ----------

    // WaveIndex 从 0 开始并持续递增，无限模式下 TotalWaves 为 0。
    UPROPERTY(BlueprintAssignable, Category = "Spawn|Events")
    FGunnerWaveStartedSignature OnWaveStarted;

    // 某波全部僵尸清空
    UPROPERTY(BlueprintAssignable, Category = "Spawn|Events")
    FGunnerWaveClearedSignature OnWaveCleared;

    // 有限模式下所有波次结束
    UPROPERTY(BlueprintAssignable, Category = "Spawn|Events")
    FGunnerAllWavesFinishedSignature OnAllWavesFinished;

    // ---------- 蓝图接口 ----------

    // 从第一波开始（已在运行中则忽略）
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void StartSpawning();

    // 停止继续出怪，已生成的僵尸不受影响
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void StopSpawning();

    // 清掉当前场上由本刷怪器生成的僵尸，并从第一波重开
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void RestartSpawning();

    // 替换波次表；下一次 StartSpawning / RestartSpawning 生效
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    void SetWaves(const TArray<FGunnerWaveConfig>& NewWaves);

    // 当前波次下标（从 0 开始），-1 表示尚未开始
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetCurrentWaveIndex() const { return CurrentWaveIndex; }

    // 无限波次返回 0。有限模式返回波次表长度。
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetWaveCount() const { return bInfiniteWaves ? 0 : Waves.Num(); }

    // 从 1 开始，与界面显示一致。可在开始前预览任意一波，包含开局和成长倍率。
    UFUNCTION(BlueprintPure, Category = "Spawn")
    bool GetWaveConfig(int32 WaveNumber, FGunnerWaveConfig& Config) const;

    // 当前波次的实际配置，包含波间准备阶段。
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Spawn|Waves", meta = (DisplayName = "当前波次配置"))
    FGunnerWaveConfig ActiveWave;

    // 还未出生以及已出生、仍存活的敌人总数。
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetEnemiesLeft() const;

    // 当前存活僵尸数量（只统计本刷怪器生成的）
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetAliveZombieCount() const;

    // 突围路线上同样使用 ZombieTypes 的模型、动画、积分和受击设置。
    UFUNCTION(BlueprintCallable, Category = "Spawn")
    AGunnerZombie* SpawnRouteEnemy(FName Type, FVector Feet, float HealthScale, bool bBoss);

    // 本波还剩多少只未出生
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetRemainingInWave() const { return RemainingInWave; }

    // 是否处于刷怪流程中（含波间等待与清场等待）
    UFUNCTION(BlueprintPure, Category = "Spawn")
    bool IsSpawning() const { return Phase != EPhase::Idle; }

private:
    enum class EPhase : uint8
    {
        Idle,
        BetweenWaves,
        Spawning,
        Clearing,
    };

    EPhase Phase = EPhase::Idle;
    int32 CurrentWaveIndex = -1;
    int32 RemainingInWave = 0;
    float PhaseTimer = 0.0f;

    // 只存弱引用，接触防线或死亡动画结束后自动失效。
    TArray<TWeakObjectPtr<AGunnerZombie>> AliveZombies;

    TWeakObjectPtr<APlayerFormation> Formation;

    APlayerFormation* ResolveFormation();
    void QueueWave(int32 WaveNumber);
    void BeginWave();

    // 按本波 TypeWeights 加权随机抽一个原型；ZombieTypes 为空时返回 nullptr（走旧路径）
    const FGunnerZombieArchetype* PickArchetype(const FGunnerWaveConfig& Wave) const;

    bool SpawnOneZombie(const FGunnerWaveConfig& Wave);
    void CleanupAliveZombies();
};
