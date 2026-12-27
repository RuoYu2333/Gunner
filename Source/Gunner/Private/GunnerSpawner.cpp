#include "GunnerSpawner.h"

#include "GunnerGameMode.h"
#include "GunnerZombie.h"
#include "PlayerFormation.h"

#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AGunnerSpawner::AGunnerSpawner()
{
    PrimaryActorTick.bCanEverTick = true;

    LaneXs = { -320.0f, 0.0f, 320.0f };

    // ---------- 默认僵尸原型（所有类型共用 AGunnerZombie 类，差异全部由数据驱动） ----------
    // 模型/动画来自 ZombieKit 素材：Basic=Zombie_Basic（类默认）、Enhanced=Zombie_Chubby、
    // Runner=Zombie_Ribcage、Titan=Zombie_Arm
    static const ConstructorHelpers::FObjectFinder<USkeletalMesh> ChubbyMesh(
        TEXT("/Game/Enemies/Zombie/Zombie_Chubby/SkeletalMeshes/Zombie_Chubby.Zombie_Chubby"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> ChubbyWalk(
        TEXT("/Game/Enemies/Zombie/Zombie_Chubby/SkeletalMeshes/Zombie_ChubbyWalk.Zombie_ChubbyWalk"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> ChubbyHit(
        TEXT("/Game/Enemies/Zombie/Zombie_Chubby/SkeletalMeshes/Zombie_ChubbyHitReact.Zombie_ChubbyHitReact"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> ChubbyDeath(
        TEXT("/Game/Enemies/Zombie/Zombie_Chubby/SkeletalMeshes/Zombie_ChubbyDeath.Zombie_ChubbyDeath"));

    static const ConstructorHelpers::FObjectFinder<USkeletalMesh> RibcageMesh(
        TEXT("/Game/Enemies/Zombie/Zombie_Ribcage/SkeletalMeshes/Zombie_Ribcage.Zombie_Ribcage"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> RibcageWalk(
        TEXT("/Game/Enemies/Zombie/Zombie_Ribcage/SkeletalMeshes/Zombie_RibcageWalk.Zombie_RibcageWalk"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> RibcageHit(
        TEXT("/Game/Enemies/Zombie/Zombie_Ribcage/SkeletalMeshes/Zombie_RibcageHitReact.Zombie_RibcageHitReact"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> RibcageDeath(
        TEXT("/Game/Enemies/Zombie/Zombie_Ribcage/SkeletalMeshes/Zombie_RibcageDeath.Zombie_RibcageDeath"));

    static const ConstructorHelpers::FObjectFinder<USkeletalMesh> ArmMesh(
        TEXT("/Game/Enemies/Zombie/Zombie_Arm/SkeletalMeshes/Zombie_Arm.Zombie_Arm"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> ArmWalk(
        TEXT("/Game/Enemies/Zombie/Zombie_Arm/SkeletalMeshes/Zombie_ArmWalk.Zombie_ArmWalk"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> ArmHit(
        TEXT("/Game/Enemies/Zombie/Zombie_Arm/SkeletalMeshes/Zombie_ArmHitReact.Zombie_ArmHitReact"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> ArmDeath(
        TEXT("/Game/Enemies/Zombie/Zombie_Arm/SkeletalMeshes/Zombie_ArmDeath.Zombie_ArmDeath"));

    auto MakeArchetype = [](const TCHAR* Id, int32 Score, float DropPercent, float BodyScale,
        float HealthMul, float SpeedMul, float DamageMul, float SlowMultiplier, float SlowDuration,
        USkeletalMesh* InMesh, UAnimSequence* InWalk, UAnimSequence* InHit, UAnimSequence* InDeath)
    {
        FGunnerZombieArchetype Type;
        Type.TypeId = FName(Id);
        Type.ScoreValue = Score;
        Type.WeaponDropPercent = DropPercent;
        Type.BodyScale = BodyScale;
        Type.HealthMultiplier = HealthMul;
        Type.MoveSpeedMultiplier = SpeedMul;
        Type.ContactDamageMultiplier = DamageMul;
        Type.HitSlowSpeedMultiplier = SlowMultiplier;
        Type.HitSlowDuration = SlowDuration;
        Type.SkeletalMesh = InMesh;
        Type.WalkAnimation = InWalk;
        Type.HitAnimation = InHit;
        Type.DeathAnimation = InDeath;
        return Type;
    };

    ZombieTypes.Reset();
    // Basic：基础档 —— 100 血 / 80 速度 / 20 伤害 / 10 分，受击减速 x0.50 持续 0.8s
    ZombieTypes.Add(MakeArchetype(TEXT("Basic"), 10, 2.f, 1.00f, 1.00f, 1.00f, 1.00f, 0.50f, 0.80f,
        nullptr, nullptr, nullptr, nullptr));
    // Enhanced：皮糙肉厚 —— 150 血（x1.5）/ 72 速度（x0.9，较慢）/ 35 伤害（x1.75）/ 30 分，减速 x0.65
    ZombieTypes.Add(MakeArchetype(TEXT("Enhanced"), 30, 6.f, 1.15f, 1.50f, 0.90f, 1.75f, 0.65f, 0.80f,
        ChubbyMesh.Object, ChubbyWalk.Object, ChubbyHit.Object, ChubbyDeath.Object));
    // Runner：脆皮高速 —— 80 血（x0.8）/ 152 速度（x1.9，很快）/ 15 伤害（x0.75）/ 25 分，受击减速更狠 x0.35 持续 0.9s
    ZombieTypes.Add(MakeArchetype(TEXT("Runner"), 25, 4.f, 0.85f, 0.80f, 1.90f, 0.75f, 0.35f, 0.90f,
        RibcageMesh.Object, RibcageWalk.Object, RibcageHit.Object, RibcageDeath.Object));
    // Titan：巨型肉盾 —— 500 血（x5）/ 40 速度（x0.5，极慢）/ 50 伤害（x2.5）/ 50 分，受击几乎不减速 x0.95 持续 0.4s
    ZombieTypes.Add(MakeArchetype(TEXT("Titan"), 50, 12.f, 1.55f, 5.00f, 0.50f, 2.50f, 0.95f, 0.40f,
        ArmMesh.Object, ArmWalk.Object, ArmHit.Object, ArmDeath.Object));

    // 开局手工配置四波。后续以最后一行作为基准，根据实际波数动态生成。
    // 全部可在蓝图子类或关卡实例的 Details 面板里改，不用重编译
    auto MakeTypeWeight = [](const TCHAR* Id, float Weight)
    {
        FGunnerZombieTypeWeight Entry;
        Entry.TypeId = FName(Id);
        Entry.Weight = Weight;
        return Entry;
    };
    auto MakeWave = [](int32 Count, float Interval, float Delay,
        float HealthMul, float SpeedMul, float DamageMul, TArray<FGunnerZombieTypeWeight> Types)
    {
        FGunnerWaveConfig Wave;
        Wave.ZombieCount = Count;
        Wave.SpawnInterval = Interval;
        Wave.StartDelay = Delay;
        Wave.HealthMultiplier = HealthMul;
        Wave.MoveSpeedMultiplier = SpeedMul;
        Wave.ContactDamageMultiplier = DamageMul;
        Wave.TypeWeights = MoveTemp(Types);
        return Wave;
    };

    Waves.Reset();
    // 第 1 波：纯 Basic 热身
    Waves.Add(MakeWave(3, 1.50f, 1.0f, 1.00f, 1.00f, 1.00f,
        { MakeTypeWeight(TEXT("Basic"), 1.0f) }));
    // 第 2 波：Basic 为主，混入 Runner 试探
    Waves.Add(MakeWave(4, 1.30f, 2.0f, 1.15f, 1.05f, 1.00f,
        { MakeTypeWeight(TEXT("Basic"), 3.0f), MakeTypeWeight(TEXT("Runner"), 1.0f) }));
    // 第 3 波：Enhanced 登场，Runner 增加
    Waves.Add(MakeWave(5, 1.10f, 2.0f, 1.35f, 1.10f, 1.05f,
        { MakeTypeWeight(TEXT("Basic"), 3.0f), MakeTypeWeight(TEXT("Enhanced"), 2.0f), MakeTypeWeight(TEXT("Runner"), 2.0f) }));
    // 第 4 波：四类型混编，Titan 压阵
    Waves.Add(MakeWave(6, 0.90f, 2.5f, 1.60f, 1.15f, 1.10f,
        { MakeTypeWeight(TEXT("Basic"), 3.0f), MakeTypeWeight(TEXT("Enhanced"), 2.0f),
          MakeTypeWeight(TEXT("Runner"), 1.0f), MakeTypeWeight(TEXT("Titan"), 1.0f) }));
}

void FGunnerOpeningWaves::Apply(FGunnerWaveConfig& Wave, int32 WaveIndex) const
{
    if (WaveIndex < WaveCount)
    {
        Wave.SpawnInterval *= FMath::Max(.05f, IntervalScale);
        Wave.HealthMultiplier *= FMath::Max(.05f, HealthScale);
        Wave.MoveSpeedMultiplier *= FMath::Max(.05f, SpeedScale);
        Wave.ContactDamageMultiplier *= FMath::Max(0.f, DamageScale);
    }
}

void FGunnerWaveGrowth::Apply(FGunnerWaveConfig& Wave, int32 ExtraWaves) const
{
    if (ExtraWaves <= 0)
    {
        return;
    }
    // 每波直接从表末基准求值，不累乘上一波的结果，也不按怪物总数申请内存。
    const int64 Count = int64(Wave.ZombieCount) + int64(ExtraWaves) * FMath::Max(0, EnemiesPerWave);
    Wave.ZombieCount = int32(FMath::Clamp<int64>(Count, 1, MAX_int32));
    if (WavesPerGroupIncrease > 0)
    {
        const int32 GroupLimit = FMath::Max(Wave.GroupSize, FMath::Clamp(MaxGroupSize, 1, 24));
        Wave.GroupSize = int32(FMath::Min<int64>(int64(Wave.GroupSize) + ExtraWaves / WavesPerGroupIncrease, GroupLimit));
    }
    const double N = ExtraWaves;
    Wave.HealthMultiplier *= 1. + FMath::Max(0.f, HealthLinear) * N + FMath::Max(0.f, HealthQuadratic) * N * N;

    // 自定义上限不能让下一波反而比基准波更慢、更弱。
    Wave.MoveSpeedMultiplier = FMath::Min(Wave.MoveSpeedMultiplier + ExtraWaves * FMath::Max(0.f, SpeedPerWave),
        FMath::Max(Wave.MoveSpeedMultiplier, MaxSpeedMultiplier));
    Wave.ContactDamageMultiplier = FMath::Min(Wave.ContactDamageMultiplier + ExtraWaves * FMath::Max(0.f, DamagePerWave),
        FMath::Max(Wave.ContactDamageMultiplier, MaxDamageMultiplier));
    const float Rate = 1.f + ExtraWaves * FMath::Max(0.f, SpawnRatePerWave);
    Wave.SpawnInterval = FMath::Max(Wave.SpawnInterval / Rate, FMath::Min(Wave.SpawnInterval, MinSpawnInterval));
    Wave.StartDelay = FMath::Max(Wave.StartDelay / Rate, FMath::Min(Wave.StartDelay, MinWaveDelay));
}

bool AGunnerSpawner::GetWaveConfig(int32 WaveNumber, FGunnerWaveConfig& Config) const
{
    if (WaveNumber < 1 || Waves.IsEmpty() || (!bInfiniteWaves && WaveNumber > Waves.Num()))
    {
        Config = FGunnerWaveConfig();
        return false;
    }
    const int32 Index = WaveNumber - 1;
    Config = Waves[FMath::Min(Index, Waves.Num() - 1)];
    Growth.Apply(Config, WaveNumber - Waves.Num());
    Opening.Apply(Config, Index);
    if (Index == 0 && Opening.WaveCount > 0)
    {
        Config.StartDelay += FMath::Max(0.f, Opening.ExtraDelay);
    }
    Config.ZombieCount = FMath::Max(1, Config.ZombieCount);
    Config.GroupSize = FMath::Clamp(Config.GroupSize, 1, 24);
    Config.SpawnInterval = FMath::Max(.05f, Config.SpawnInterval);
    Config.StartDelay = FMath::Max(0.f, Config.StartDelay);
    return true;
}

void AGunnerSpawner::BeginPlay()
{
    Super::BeginPlay();

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s BeginPlay presets=%d infinite=%d autoStart=%d"),
        *GetName(), Waves.Num(), bInfiniteWaves ? 1 : 0, bAutoStart ? 1 : 0);

    if (bAutoStart)
    {
        // 开始界面阶段不自动出怪，等 AGunnerGameMode::StartGame 统一拉起
        const AGunnerGameMode* GameMode =
            GetWorld() ? GetWorld()->GetAuthGameMode<AGunnerGameMode>() : nullptr;
        if (GameMode && (GameMode->GetGamePhase() != EGunnerGamePhase::Playing || !GameMode->IsEndless()))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[Gunner] Spawner %s waiting for StartGame"), *GetName());
        }
        else
        {
            StartSpawning();
        }
    }
}

void AGunnerSpawner::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (Phase == EPhase::Idle)
    {
        return;
    }

    // 玩家失败后停止继续出怪（已生成的僵尸会在自己的 Tick 里停住）
    APlayerFormation* Target = ResolveFormation();
    if (Target && Target->IsDefeated())
    {
        StopSpawning();
        return;
    }

    CleanupAliveZombies();

    switch (Phase)
    {
    case EPhase::BetweenWaves:
    {
        PhaseTimer -= DeltaSeconds;
        if (PhaseTimer <= 0.0f)
        {
            BeginWave();
        }
        break;
    }

    case EPhase::Spawning:
    {
        const FGunnerWaveConfig& Wave = ActiveWave;

        if (RemainingInWave <= 0)
        {
            Phase = EPhase::Clearing;
            PhaseTimer = 0.0f;
            break;
        }

        PhaseTimer -= DeltaSeconds;
        if (PhaseTimer > 0.0f)
        {
            break;
        }

        // 剩余名额不足时只补到上限，不扣除未生成的名额。
        const int32 Batch = Wave.NextGroupSize(RemainingInWave, GetAliveZombieCount(), MaxAliveZombies);
        if (Batch <= 0)
        {
            PhaseTimer = 0.f;
            break;
        }
        int32 Spawned = 0;
        while (Spawned < Batch && SpawnOneZombie(Wave))
        {
            ++Spawned;
        }
        if (Spawned > 0)
        {
            PhaseTimer = FMath::Max(0.f, PhaseTimer + Spawned * Wave.SpawnInterval);
            if (RemainingInWave <= 0)
            {
                // 本波已全部出生，等场上的清完再进下一波
                Phase = EPhase::Clearing;
            }
        }
        else
        {
            // 编队还没就绪或生成失败：稍后重试，不推进本波进度
            PhaseTimer = 0.25f;
        }
        break;
    }

    case EPhase::Clearing:
    {
        if (GetAliveZombieCount() == 0)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[Gunner] Spawner %s wave %d cleared"),
                *GetName(), CurrentWaveIndex + 1);

            OnWaveCleared.Broadcast(CurrentWaveIndex);
            if (Phase == EPhase::Clearing)
            {
                QueueWave(int32(FMath::Min<int64>(int64(CurrentWaveIndex) + 2, MAX_int32)));
            }
        }
        break;
    }

    default:
        break;
    }
}

void AGunnerSpawner::StartSpawning()
{
    if (Phase != EPhase::Idle)
    {
        return;
    }

    if (Waves.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Gunner] Spawner %s has no waves configured"), *GetName());
        return;
    }

    CleanupAliveZombies();
    QueueWave(1);
}

void AGunnerSpawner::StopSpawning()
{
    if (Phase == EPhase::Idle)
    {
        return;
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s stopped at wave %d"),
        *GetName(), CurrentWaveIndex + 1);

    Phase = EPhase::Idle;
    RemainingInWave = 0;
    PhaseTimer = 0.0f;
}

void AGunnerSpawner::RestartSpawning()
{
    for (const TWeakObjectPtr<AGunnerZombie>& Zombie : AliveZombies)
    {
        if (AGunnerZombie* Alive = Zombie.Get())
        {
            Alive->Destroy();
        }
    }
    AliveZombies.Reset();

    Phase = EPhase::Idle;
    CurrentWaveIndex = -1;
    RemainingInWave = 0;
    PhaseTimer = 0.0f;

    StartSpawning();
}

void AGunnerSpawner::SetWaves(const TArray<FGunnerWaveConfig>& NewWaves)
{
    Waves = NewWaves;
}

int32 AGunnerSpawner::GetAliveZombieCount() const
{
    int32 Count = 0;
    for (const TWeakObjectPtr<AGunnerZombie>& Zombie : AliveZombies)
    {
        if (Zombie.IsValid() && Zombie->IsAliveZombie())
        {
            ++Count;
        }
    }
    return Count;
}

int32 AGunnerSpawner::GetEnemiesLeft() const
{
    return int32(FMath::Min<int64>(MAX_int32, int64(RemainingInWave) + GetAliveZombieCount()));
}

void AGunnerSpawner::QueueWave(int32 WaveNumber)
{
    if (!GetWaveConfig(WaveNumber, ActiveWave))
    {
        StopSpawning();
        if (!bInfiniteWaves)
        {
            OnAllWavesFinished.Broadcast();
        }
        return;
    }

    CurrentWaveIndex = WaveNumber - 1;
    RemainingInWave = ActiveWave.ZombieCount;
    PhaseTimer = ActiveWave.StartDelay;
    Phase = EPhase::BetweenWaves;
}

void AGunnerSpawner::BeginWave()
{
    const FGunnerWaveConfig& Wave = ActiveWave;
    Phase = EPhase::Spawning;
    PhaseTimer = 0.0f;

    // 本波类型配比拼成 "Basic:3,Runner:1" 形式，方便日志核对
    FString TypeSummary;
    for (const FGunnerZombieTypeWeight& Entry : Wave.TypeWeights)
    {
        if (Entry.Weight <= 0.0f)
        {
            continue;
        }
        if (!TypeSummary.IsEmpty())
        {
            TypeSummary += TEXT(",");
        }
        TypeSummary += FString::Printf(TEXT("%s:%.1f"), *Entry.TypeId.ToString(), Entry.Weight);
    }
    if (TypeSummary.IsEmpty())
    {
        TypeSummary = TEXT("all-equal");
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s wave %d start count=%d group=%d interval=%.2fs hp=x%.2f speed=x%.2f dmg=x%.2f types=[%s]"),
        *GetName(), CurrentWaveIndex + 1, RemainingInWave, Wave.GroupSize, Wave.SpawnInterval,
        Wave.HealthMultiplier, Wave.MoveSpeedMultiplier, Wave.ContactDamageMultiplier, *TypeSummary);

    OnWaveStarted.Broadcast(CurrentWaveIndex, GetWaveCount());
}

const FGunnerZombieArchetype* AGunnerSpawner::PickArchetype(const FGunnerWaveConfig& Wave) const
{
    if (ZombieTypes.Num() == 0)
    {
        return nullptr;
    }

    // 按本波 TypeWeights 加权随机；权重表为空或全部无效时退化为全部原型等权随机
    if (Wave.TypeWeights.Num() > 0)
    {
        float TotalWeight = 0.0f;
        for (const FGunnerZombieTypeWeight& Entry : Wave.TypeWeights)
        {
            if (Entry.Weight <= 0.0f)
            {
                continue;
            }
            const bool bExists = ZombieTypes.ContainsByPredicate(
                [&Entry](const FGunnerZombieArchetype& Archetype)
                {
                    return Archetype.TypeId == Entry.TypeId;
                });
            if (bExists)
            {
                TotalWeight += Entry.Weight;
            }
        }

        if (TotalWeight > 0.0f)
        {
            float Roll = FMath::FRandRange(0.0f, TotalWeight);
            for (const FGunnerZombieTypeWeight& Entry : Wave.TypeWeights)
            {
                if (Entry.Weight <= 0.0f)
                {
                    continue;
                }
                const FGunnerZombieArchetype* Found = ZombieTypes.FindByPredicate(
                    [&Entry](const FGunnerZombieArchetype& Archetype)
                    {
                        return Archetype.TypeId == Entry.TypeId;
                    });
                if (!Found)
                {
                    continue;
                }
                Roll -= Entry.Weight;
                if (Roll <= 0.0f)
                {
                    return Found;
                }
            }
        }
    }

    const int32 Index = FMath::RandRange(0, ZombieTypes.Num() - 1);
    return &ZombieTypes[Index];
}

bool AGunnerSpawner::SpawnOneZombie(const FGunnerWaveConfig& Wave)
{
    APlayerFormation* Target = ResolveFormation();
    UWorld* World = GetWorld();
    if (!Target || !World)
    {
        return false;
    }

    // 通用生成路径：按本波权重抽一个僵尸原型，所有类型共用同一个僵尸类，差异由原型数据施加
    const FGunnerZombieArchetype* Archetype = PickArchetype(Wave);

    TSubclassOf<AGunnerZombie> ClassToSpawn;
    if (Archetype)
    {
        // DefaultZombieClass 只作为统一基类（可换成带额外表现的蓝图子类），默认直接用 C++ AGunnerZombie
        if (DefaultZombieClass.Get())
        {
            ClassToSpawn = DefaultZombieClass;
        }
        else
        {
            ClassToSpawn = AGunnerZombie::StaticClass();
        }
    }
    else
    {
        // 旧路径（未配置 ZombieTypes）：本波指定 > Spawner 默认 > 编队上旧的 ZombieClass（迁移兼容） > C++ 基类
        ClassToSpawn = Wave.ZombieClass;
        if (!ClassToSpawn.Get())
        {
            ClassToSpawn = DefaultZombieClass;
        }
        if (!ClassToSpawn.Get())
        {
            ClassToSpawn = Target->GetZombieClass();
        }
        if (!ClassToSpawn.Get())
        {
            ClassToSpawn = TSubclassOf<AGunnerZombie>(AGunnerZombie::StaticClass());
        }
    }

    // 出生高度与横向占位按原型体型计算：胶囊中心 = 地面 + 胶囊半高，占位半径 = 基础半径 x 体型
    const float BodyScale = Archetype ? FMath::Clamp(Archetype->BodyScale, 0.2f, 4.0f) : 1.0f;
    const float HalfHeight = AGunnerZombie::StandingHalfHeight * BodyScale;
    const float NewRadius = AGunnerZombie::BaseCapsuleRadius * BodyScale;
    const float SeparationPadding = AGunnerZombie::MinSeparationPadding;

    const FVector Origin = Target->GetActorLocation();
    const float BaseSpawnY = Origin.Y + SpawnDistanceY;

    // 选出生车道与出生 Y，保证不与场上其他存活僵尸重叠：
    // 随机顺序遍历车道，横向会重叠的僵尸（|ΔX| < 双方半径和 + 间隔）要求新僵尸排在它身后（+Y）足够远处；
    // 优先选一个不需要排队的空闲车道，所有车道都拥挤时选最靠前的那个（仍然保证不重叠）。
    float LaneX = 0.0f;
    float SpawnY = BaseSpawnY;
    {
        TArray<float> CandidateLanes = LaneXs;
        if (CandidateLanes.Num() == 0)
        {
            CandidateLanes.Add(0.0f);
        }

        const int32 StartIndex = FMath::RandRange(0, CandidateLanes.Num() - 1);
        bool bFoundLane = false;
        float BestY = BaseSpawnY;

        for (int32 Offset = 0; Offset < CandidateLanes.Num(); ++Offset)
        {
            const float CandidateX = CandidateLanes[(StartIndex + Offset) % CandidateLanes.Num()];
            const float ExtraY = FMath::Abs(CandidateX) > KINDA_SMALL_NUMBER ? SideLaneExtraDistanceY : 0.0f;
            const float LaneBaseY = BaseSpawnY + ExtraY;
            float CandidateY = LaneBaseY;

            for (TActorIterator<AGunnerZombie> It(World); It; ++It)
            {
                const AGunnerZombie* Other = *It;
                if (!Other || !Other->IsAliveZombie())
                {
                    continue;
                }

                const FVector OtherLocation = Other->GetActorLocation();
                const float MinCenterDistance = NewRadius + Other->GetBodyRadius() + SeparationPadding;
                if (FMath::Abs(OtherLocation.X - CandidateX) >= MinCenterDistance)
                {
                    // 横向错开，不会重叠
                    continue;
                }

                // 同列：至少排在该僵尸身后 MinCenterDistance 处（Y 越大越靠后）
                CandidateY = FMath::Max(CandidateY, OtherLocation.Y + MinCenterDistance);
            }

            if (!bFoundLane || CandidateY < BestY - 1.0f)
            {
                bFoundLane = true;
                BestY = CandidateY;
                LaneX = CandidateX;
                SpawnY = CandidateY;
            }

            if (CandidateY <= LaneBaseY + 1.0f)
            {
                // 该车道无需排队，随机到的第一个空闲车道即采用
                LaneX = CandidateX;
                SpawnY = CandidateY;
                break;
            }
        }
    }

    const FVector Position(LaneX, SpawnY, Origin.Z + HalfHeight);
    const FTransform SpawnTransform(FRotator(0.0f, 180.0f, 0.0f), Position);

    // 延迟生成：先把原型属性/波次倍率/编队引用全部就位，再触发 BeginPlay，保证第一帧 Tick 数值正确
    AGunnerZombie* Zombie = World->SpawnActorDeferred<AGunnerZombie>(
        ClassToSpawn, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

    if (!Zombie)
    {
        return false;
    }

    if (Archetype)
    {
        Zombie->ApplyArchetype(*Archetype);
    }
    Zombie->ApplyStatMultipliers(
        Wave.HealthMultiplier, Wave.MoveSpeedMultiplier, Wave.ContactDamageMultiplier);
    Zombie->SetFormation(Target);

    UGameplayStatics::FinishSpawningActor(Zombie, SpawnTransform);

    AliveZombies.Add(Zombie);
    --RemainingInWave;

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s spawned %s type=%s class=%s lane=%.0f Y=%.0f wave=%d hp=%.0f speed=%.0f dmg=%.0f score=%d slow=%.2f/%.2fs scale=%.2f remain=%d alive=%d"),
        *GetName(), *Zombie->GetName(), *Zombie->GetTypeId().ToString(), *Zombie->GetClass()->GetName(), LaneX,
        SpawnY, CurrentWaveIndex + 1, Zombie->GetHealth(), Zombie->GetMoveSpeed(), Zombie->GetContactDamage(),
        Zombie->GetScoreValue(), Zombie->GetHitSlowSpeedMultiplier(), Zombie->GetHitSlowDuration(), BodyScale,
        RemainingInWave, GetAliveZombieCount());

    return true;
}

AGunnerZombie* AGunnerSpawner::SpawnRouteEnemy(FName Type, FVector Feet, float HealthScale, bool bBoss)
{
    APlayerFormation* Target = ResolveFormation();
    if (!Target)
    {
        return nullptr;
    }
    const FGunnerZombieArchetype* Found = ZombieTypes.FindByPredicate(
        [Type](const FGunnerZombieArchetype& Entry) { return Entry.TypeId == Type; });
    FGunnerZombieArchetype Spec = Found ? *Found : FGunnerZombieArchetype();
    Spec.BodyScale = FMath::Clamp(bBoss ? BossBodyScale : Spec.BodyScale * RouteBodyScale, 0.2f, 4.f);
    if (bBoss)
    {
        Spec.ScoreValue = BossScore;
        Spec.HitSlowSpeedMultiplier = 1.0f;
    }
    Feet.Z += AGunnerZombie::StandingHalfHeight * Spec.BodyScale;
    const FTransform Transform(FRotator(0, 180, 0), Feet);
    AGunnerZombie* Zombie = GetWorld()->SpawnActorDeferred<AGunnerZombie>(
        DefaultZombieClass ? DefaultZombieClass.Get() : AGunnerZombie::StaticClass(),
        Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Zombie)
    {
        Zombie->ApplyArchetype(Spec);
        Zombie->ApplyStatMultipliers(HealthScale, 1.0f, RouteDamageScale);
        Zombie->SetFormation(Target);
        Zombie->SetRouteMovement(bBoss);
        UGameplayStatics::FinishSpawningActor(Zombie, Transform);
        CleanupAliveZombies();
        AliveZombies.Add(Zombie);
    }
    return Zombie;
}

APlayerFormation* AGunnerSpawner::ResolveFormation()
{
    APlayerFormation* Target = Formation.Get();
    if (IsValid(Target))
    {
        return Target;
    }

    // 延迟查找：Spawner 的 BeginPlay 可能早于编队的 BeginPlay
    Target = Cast<APlayerFormation>(
        UGameplayStatics::GetActorOfClass(this, APlayerFormation::StaticClass()));
    Formation = Target;
    return Target;
}

void AGunnerSpawner::CleanupAliveZombies()
{
    AliveZombies.RemoveAll([](const TWeakObjectPtr<AGunnerZombie>& Zombie)
    {
        return !Zombie.IsValid();
    });
}
