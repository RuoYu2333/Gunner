#include "GunnerSpawner.h"

#include "GunnerZombie.h"
#include "PlayerFormation.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AGunnerSpawner::AGunnerSpawner()
{
    PrimaryActorTick.bCanEverTick = true;

    LaneXs = { -320.0f, 0.0f, 320.0f };

    // 默认 4 波：数量递增、间隔缩短、属性按倍率成长
    // 全部可在蓝图子类或关卡实例的 Details 面板里改，不用重编译
    auto MakeWave = [](int32 Count, float Interval, float Delay,
        float HealthMul, float SpeedMul, float DamageMul)
    {
        FGunnerWaveConfig Wave;
        Wave.ZombieCount = Count;
        Wave.SpawnInterval = Interval;
        Wave.StartDelay = Delay;
        Wave.HealthMultiplier = HealthMul;
        Wave.MoveSpeedMultiplier = SpeedMul;
        Wave.ContactDamageMultiplier = DamageMul;
        return Wave;
    };

    Waves.Reset();
    Waves.Add(MakeWave(3, 1.50f, 1.0f, 1.00f, 1.00f, 1.00f));
    Waves.Add(MakeWave(4, 1.30f, 2.0f, 1.20f, 1.05f, 1.00f));
    Waves.Add(MakeWave(5, 1.10f, 2.0f, 1.50f, 1.10f, 1.10f));
    Waves.Add(MakeWave(6, 0.90f, 2.5f, 2.00f, 1.15f, 1.20f));
}

void AGunnerSpawner::BeginPlay()
{
    Super::BeginPlay();

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s BeginPlay waves=%d loop=%d autoStart=%d"),
        *GetName(), Waves.Num(), bLoopWaves ? 1 : 0, bAutoStart ? 1 : 0);

    if (bAutoStart)
    {
        StartSpawning();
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
            BeginWave(CurrentWaveIndex);
        }
        break;
    }

    case EPhase::Spawning:
    {
        if (!Waves.IsValidIndex(CurrentWaveIndex))
        {
            StopSpawning();
            break;
        }

        const FGunnerWaveConfig& Wave = Waves[CurrentWaveIndex];

        if (RemainingInWave <= 0)
        {
            Phase = EPhase::Clearing;
            PhaseTimer = 0.0f;
            break;
        }

        // 同屏上限：满了就暂停出怪，不消耗本波剩余数量
        if (MaxAliveZombies > 0 && GetAliveZombieCount() >= MaxAliveZombies)
        {
            PhaseTimer = 0.0f;
            break;
        }

        PhaseTimer -= DeltaSeconds;
        if (PhaseTimer > 0.0f)
        {
            break;
        }

        if (SpawnOneZombie(Wave))
        {
            PhaseTimer = FMath::Max(0.05f, Wave.SpawnInterval);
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
                TEXT("[Gunner] Spawner %s wave %d/%d cleared"),
                *GetName(), CurrentWaveIndex + 1, Waves.Num());

            OnWaveCleared.Broadcast(CurrentWaveIndex);
            EnterNextWaveOrFinish();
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
    CurrentWaveIndex = 0;
    RemainingInWave = 0;
    Phase = EPhase::BetweenWaves;
    PhaseTimer = FMath::Max(0.0f, Waves[0].StartDelay);

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s start: wave 1/%d starts in %.2fs (alive=%d)"),
        *GetName(), Waves.Num(), PhaseTimer, AliveZombies.Num());
}

void AGunnerSpawner::StopSpawning()
{
    if (Phase == EPhase::Idle)
    {
        return;
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s stopped at wave %d/%d"),
        *GetName(), CurrentWaveIndex + 1, Waves.Num());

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
        if (Zombie.IsValid())
        {
            ++Count;
        }
    }
    return Count;
}

void AGunnerSpawner::BeginWave(int32 WaveIndex)
{
    if (!Waves.IsValidIndex(WaveIndex))
    {
        StopSpawning();
        return;
    }

    CurrentWaveIndex = WaveIndex;
    const FGunnerWaveConfig& Wave = Waves[WaveIndex];
    RemainingInWave = FMath::Max(1, Wave.ZombieCount);
    Phase = EPhase::Spawning;
    PhaseTimer = 0.0f;

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s wave %d/%d start count=%d interval=%.2fs hp=x%.2f speed=x%.2f dmg=x%.2f"),
        *GetName(), WaveIndex + 1, Waves.Num(), RemainingInWave, Wave.SpawnInterval,
        Wave.HealthMultiplier, Wave.MoveSpeedMultiplier, Wave.ContactDamageMultiplier);

    OnWaveStarted.Broadcast(WaveIndex, Waves.Num());
}

void AGunnerSpawner::EnterNextWaveOrFinish()
{
    const int32 Next = CurrentWaveIndex + 1;
    if (Next >= Waves.Num())
    {
        if (!bLoopWaves)
        {
            Phase = EPhase::Idle;
            RemainingInWave = 0;
            PhaseTimer = 0.0f;

            UE_LOG(LogTemp, Warning,
                TEXT("[Gunner] Spawner %s all %d waves finished"), *GetName(), Waves.Num());

            OnAllWavesFinished.Broadcast();
            return;
        }

        CurrentWaveIndex = 0;
    }
    else
    {
        CurrentWaveIndex = Next;
    }

    Phase = EPhase::BetweenWaves;
    PhaseTimer = FMath::Max(0.0f, Waves[CurrentWaveIndex].StartDelay);
}

bool AGunnerSpawner::SpawnOneZombie(const FGunnerWaveConfig& Wave)
{
    APlayerFormation* Target = ResolveFormation();
    UWorld* World = GetWorld();
    if (!Target || !World)
    {
        return false;
    }

    // 僵尸类优先级：本波指定 > Spawner 默认 > 编队上旧的 ZombieClass（迁移兼容） > C++ 基类
    TSubclassOf<AGunnerZombie> ClassToSpawn = Wave.ZombieClass;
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

    float LaneX = 0.0f;
    if (LaneXs.Num() > 0)
    {
        LaneX = LaneXs[FMath::RandRange(0, LaneXs.Num() - 1)];
    }

    const float ExtraY = FMath::Abs(LaneX) > KINDA_SMALL_NUMBER ? SideLaneExtraDistanceY : 0.0f;
    const FVector Origin = Target->GetActorLocation();
    const FVector Position(
        LaneX,
        Origin.Y + SpawnDistanceY + ExtraY,
        Origin.Z + AGunnerZombie::StandingHalfHeight);

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AGunnerZombie* Zombie = World->SpawnActor<AGunnerZombie>(
        ClassToSpawn, Position, FRotator(0.0f, 180.0f, 0.0f), SpawnParams);

    if (!Zombie)
    {
        return false;
    }

    // 先套本波属性倍率，再绑定编队，保证第一帧 Tick 前数值就位
    Zombie->ApplyStatMultipliers(
        Wave.HealthMultiplier, Wave.MoveSpeedMultiplier, Wave.ContactDamageMultiplier);
    Zombie->SetFormation(Target);

    AliveZombies.Add(Zombie);
    --RemainingInWave;

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Spawner %s spawned %s class=%s lane=%.0f wave=%d remain=%d alive=%d"),
        *GetName(), *Zombie->GetName(), *Zombie->GetClass()->GetName(), LaneX,
        CurrentWaveIndex + 1, RemainingInWave, GetAliveZombieCount());

    return true;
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
