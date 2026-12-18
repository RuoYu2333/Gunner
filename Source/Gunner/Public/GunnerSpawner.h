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

    // 本波内相邻两只僵尸的出生间隔（秒）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0.05", UIMin = "0.05"))
    float SpawnInterval = 1.5f;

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
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGunnerWaveStartedSignature, int32, WaveIndex, int32, TotalWaves);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGunnerWaveClearedSignature, int32, WaveIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGunnerAllWavesFinishedSignature);

/**
 * 持续刷怪 / 波次刷怪器。
 * 由 AGunnerGameMode 自动生成（SpawnerClass 可配），也可以在关卡里直接摆一个蓝图子类覆盖默认配置。
 * 每波流程：StartDelay 等待 -> 按 SpawnInterval 逐只出怪 -> 本波全部死亡 -> OnWaveCleared -> 下一波。
 */
UCLASS()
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
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Archetypes")
    TArray<FGunnerZombieArchetype> ZombieTypes;

    // ---------- 蓝图配置：波次 ----------

    // 旧路径（未配置 ZombieTypes 时生效）：默认僵尸蓝图类
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves")
    TSubclassOf<AGunnerZombie> DefaultZombieClass;

    // 波次表：按顺序执行，前一波全部清空后进入下一波
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves")
    TArray<FGunnerWaveConfig> Waves;

    // 所有波次跑完后是否从第一波重新循环（无限刷怪）
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves")
    bool bLoopWaves = true;

    // 同屏存活僵尸上限，<=0 表示不限制；达到上限时暂停出怪，等有位置再继续
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn|Waves", meta = (ClampMin = "0"))
    int32 MaxAliveZombies = 12;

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

    // 某波开始（WaveIndex 从 0 开始）
    UPROPERTY(BlueprintAssignable, Category = "Spawn|Events")
    FGunnerWaveStartedSignature OnWaveStarted;

    // 某波全部僵尸清空
    UPROPERTY(BlueprintAssignable, Category = "Spawn|Events")
    FGunnerWaveClearedSignature OnWaveCleared;

    // 非循环模式下所有波次结束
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

    // 波次总数
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetWaveCount() const { return Waves.Num(); }

    // 当前存活僵尸数量（只统计本刷怪器生成的）
    UFUNCTION(BlueprintPure, Category = "Spawn")
    int32 GetAliveZombieCount() const;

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

    // 只存弱引用：僵尸被击杀 / 接触自爆 / 25s 寿命到期后自动失效
    TArray<TWeakObjectPtr<AGunnerZombie>> AliveZombies;

    TWeakObjectPtr<APlayerFormation> Formation;

    APlayerFormation* ResolveFormation();
    void BeginWave(int32 WaveIndex);
    void EnterNextWaveOrFinish();

    // 按本波 TypeWeights 加权随机抽一个原型；ZombieTypes 为空时返回 nullptr（走旧路径）
    const FGunnerZombieArchetype* PickArchetype(const FGunnerWaveConfig& Wave) const;

    bool SpawnOneZombie(const FGunnerWaveConfig& Wave);
    void CleanupAliveZombies();
};
