#include "GunnerZombie.h"
#include "GunnerGameMode.h"
#include "PlayerFormation.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AGunnerZombie::AGunnerZombie()
{
    PrimaryActorTick.bCanEverTick = true;
    Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Hurtbox"));
    SetRootComponent(Capsule);
    Capsule->InitCapsuleSize(BaseCapsuleRadius, StandingHalfHeight);
    Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Capsule->SetCollisionObjectType(ECC_Pawn);
    Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
    Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
    Capsule->SetGenerateOverlapEvents(true);

    Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ZombieMesh"));
    Mesh->SetupAttachment(Capsule);
    Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -StandingHalfHeight));
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    // 类默认外观 = Basic 档（Zombie_Basic 网格 + 行走/受击/死亡动画 + 共享图集材质）
    static const ConstructorHelpers::FObjectFinder<USkeletalMesh> ZombieMesh(
        TEXT("/Game/Enemies/Zombie/Skel_Zombie.Skel_Zombie"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(
        TEXT("/Game/Enemies/Zombie/Anim_Walk.Anim_Walk"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> Hit(
        TEXT("/Game/Enemies/Zombie/Anim_HitReact.Anim_HitReact"));
    static const ConstructorHelpers::FObjectFinder<UAnimSequence> Death(
        TEXT("/Game/Enemies/Zombie/Anim_Death.Anim_Death"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> ColorMaterial(
        TEXT("/Game/Enemies/Zombie/M_ZombieColor.M_ZombieColor"));

    WalkAnimation = Walk.Object;
    HitAnimation = Hit.Object;
    DeathAnimation = Death.Object;
    MeshColorMaterial = ColorMaterial.Object;

    if (ZombieMesh.Succeeded())
    {
        SetupMeshVisual(ZombieMesh.Object, StandingHalfHeight);
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("[Gunner] Skel_Zombie failed to load, falling back to debug cube"));
    }

    // 网格缺失时挂一个可见占位体，保证行走过程肉眼可验证
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> DebugCube(
        TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!ZombieMesh.Succeeded() && DebugCube.Succeeded())
    {
        DebugMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DebugMesh"));
        DebugMesh->SetupAttachment(Capsule);
        DebugMesh->SetStaticMesh(DebugCube.Object);
        DebugMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // 100cm 立方体缩放到胶囊尺寸，便于看清朝向与位置
        DebugMesh->SetRelativeScale3D(FVector(1.44f, 1.44f, 2.64f));
    }
}

void AGunnerZombie::SetupMeshVisual(USkeletalMesh* NewMesh, float HalfHeight)
{
    if (!Mesh)
    {
        return;
    }

    if (NewMesh)
    {
        Mesh->SetSkeletalMesh(NewMesh);
    }

    // 整套素材共用 Zombie_Atlas 图集，不同网格统一套同一个共享材质，不依赖各网格自带材质
    if (MeshColorMaterial)
    {
        for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
        {
            Mesh->SetMaterial(Index, MeshColorMaterial);
        }
    }

    // 按目标胶囊高度自适应缩放网格，并把脚底对齐到胶囊底部
    if (const USkeletalMesh* SkeletalMesh = Mesh->GetSkeletalMeshAsset())
    {
        const FBoxSphereBounds Bounds = SkeletalMesh->GetImportedBounds();
        if (Bounds.BoxExtent.Z > UE_SMALL_NUMBER)
        {
            const float Scale = HalfHeight / Bounds.BoxExtent.Z;
            Mesh->SetRelativeScale3D(FVector(Scale));
            Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -Bounds.Origin.Z * Scale));
        }
    }
}

void AGunnerZombie::ApplyArchetype(const FGunnerZombieArchetype& Archetype)
{
    TypeId = Archetype.TypeId;
    ScoreValue = FMath::Max(0, Archetype.ScoreValue);
    WeaponDropPercent = FMath::Clamp(Archetype.WeaponDropPercent, 0.f, 100.f);

    // 体型：胶囊半高与半径一起缩放，Titan 更大、Runner 更小
    const float SafeScale = FMath::Clamp(Archetype.BodyScale, 0.2f, 4.0f);
    const float HalfHeight = StandingHalfHeight * SafeScale;
    if (Capsule)
    {
        Capsule->SetCapsuleSize(BaseCapsuleRadius * SafeScale, HalfHeight);
    }
    SetupMeshVisual(Archetype.SkeletalMesh, HalfHeight);

    // 动画为空时保留类默认动画（Basic 档）；非空则必须与该网格是同一套骨架
    if (Archetype.WalkAnimation)
    {
        WalkAnimation = Archetype.WalkAnimation;
    }
    if (Archetype.HitAnimation)
    {
        HitAnimation = Archetype.HitAnimation;
    }
    if (Archetype.DeathAnimation)
    {
        DeathAnimation = Archetype.DeathAnimation;
    }

    // 从具体蓝图类读取基础属性，运行时切换原型也不会把上一次的倍率重复相乘。
    const AGunnerZombie* Defaults = GetClass()->GetDefaultObject<AGunnerZombie>();
    Health = FMath::Max(1.0f, Defaults->Health * FMath::Max(0.01f, Archetype.HealthMultiplier));
    MoveSpeed = FMath::Max(0.0f, Defaults->MoveSpeed * FMath::Max(0.0f, Archetype.MoveSpeedMultiplier));
    ContactDamage = FMath::Max(0.0f, Defaults->ContactDamage * FMath::Max(0.0f, Archetype.ContactDamageMultiplier));

    InitialHealth = Health;

    // 受击减速也按类型区分：倍率 1 = 不减速
    HitSlowSpeedMultiplier = FMath::Clamp(Archetype.HitSlowSpeedMultiplier, 0.0f, 1.0f);
    HitSlowDuration = FMath::Max(0.0f, Archetype.HitSlowDuration);
    ClearSlow();
}

void AGunnerZombie::BeginPlay()
{
    Super::BeginPlay();

    if (WalkAnimation)
    {
        Mesh->PlayAnimation(WalkAnimation, true);
    }

    // 生命周期按实际推进时间动态计算：极慢的 Titan 也要来得及走到编队，不能在半路被回收
    const float TravelSeconds = 2200.0f / FMath::Max(GetCurrentMoveSpeed(), 1.0f);
    if (!bOnRoute)
    {
        SetLifeSpan(FMath::Max(25.0f, TravelSeconds + 12.0f));
    }
    InitialHealth = FMath::Max(Health, 1.0f);

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Zombie %s[%s] spawned Y=%.0f hp=%.0f speed=%.0f dmg=%.0f score=%d slow=%.2f/%.2fs mesh=%s formation=%s"),
        *GetName(),
        *TypeId.ToString(),
        GetActorLocation().Y,
        Health,
        MoveSpeed,
        ContactDamage,
        ScoreValue,
        HitSlowSpeedMultiplier,
        HitSlowDuration,
        Mesh->GetSkeletalMeshAsset() ? *Mesh->GetSkeletalMeshAsset()->GetName() : TEXT("null"),
        Formation.IsValid() ? TEXT("ok") : TEXT("null"));
}

void AGunnerZombie::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bOnRoute)
    {
        const AGunnerGameMode* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
        if (GM && GM->GetGamePhase() != EGunnerGamePhase::Playing)
        {
            return;
        }
    }

    LogAccumulator += DeltaSeconds;
    const bool bLogTick = LogAccumulator >= 2.0f;
    if (bLogTick)
    {
        LogAccumulator = 0.0f;
    }

    if (HitTimeRemaining > 0.0f)
    {
        HitTimeRemaining -= DeltaSeconds;
        if (HitTimeRemaining <= 0.0f && WalkAnimation)
        {
            Mesh->PlayAnimation(WalkAnimation, true);
        }
        // 注意：受击动画期间不再停步，移动速度统一由减速倍率控制
    }

    if (SlowTimeRemaining > 0.0f)
    {
        SlowTimeRemaining = FMath::Max(0.0f, SlowTimeRemaining - DeltaSeconds);
    }

    APlayerFormation* Target = Formation.Get();
    if (!IsValid(Target) || Target->IsDefeated())
    {
        // 目标已销毁或已失败时停止推进，避免继续吃伤害
        if (bLogTick)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[Gunner] Zombie %s[%s] stalled target=%s defeated=%d Y=%.0f"),
                *GetName(),
                *TypeId.ToString(),
                IsValid(Target) ? *Target->GetName() : TEXT("null"),
                (IsValid(Target) && Target->IsDefeated()) ? 1 : 0,
                GetActorLocation().Y);
        }
        return;
    }

    if (bOnRoute)
    {
        AdvanceOnRoute(Target, DeltaSeconds);
        return;
    }

    const float GapY = GetActorLocation().Y - Target->GetActorLocation().Y;

    if (bLogTick)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[Gunner] Zombie %s[%s] Y=%.0f GapY=%.0f speed=%.0f slowed=%d blocked=%d"),
            *GetName(), *TypeId.ToString(), GetActorLocation().Y, GapY,
            GetCurrentMoveSpeed(), IsSlowed() ? 1 : 0, bBlockedByAhead ? 1 : 0);
    }

    if (GapY <= StopDistanceY)
    {
        if (!bReached)
        {
            bReached = true;
            UE_LOG(LogTemp, Warning,
                TEXT("[Gunner] Zombie %s[%s] contact GapY=%.0f damage=%.0f"),
                *GetName(), *TypeId.ToString(), GapY, ContactDamage);
            Target->ReceiveDamage(ContactDamage);

            // 自爆消失：Destroy 之后不能再访问任何成员
            Destroy();
        }
        return;
    }

    // 推进并防重叠：同车道前方若有存活僵尸，最多跟到「双方半径之和 + 间隔」处，不超车、不穿插
    const float DesiredAdvance = GetCurrentMoveSpeed() * DeltaSeconds;
    float AllowedAdvance = DesiredAdvance;
    const FVector MyLocation = GetActorLocation();
    const float MyRadius = GetBodyRadius() + MinSeparationPadding;

    for (TActorIterator<AGunnerZombie> It(GetWorld()); It; ++It)
    {
        const AGunnerZombie* Other = *It;
        if (Other == this || !Other->IsAliveZombie())
        {
            continue;
        }

        const FVector OtherLocation = Other->GetActorLocation();
        const float MinCenterDistance = MyRadius + Other->GetBodyRadius();
        if (FMath::Abs(OtherLocation.X - MyLocation.X) >= MinCenterDistance)
        {
            // 横向错开，不在同一列，无需限速
            continue;
        }

        const float AheadGapY = MyLocation.Y - OtherLocation.Y;
        if (AheadGapY < -KINDA_SMALL_NUMBER)
        {
            // 对方在自己身后（Y 更大），由对方自己限速跟随
            continue;
        }

        const float ClearDistance = AheadGapY - MinCenterDistance;
        AllowedAdvance = FMath::Min(AllowedAdvance, FMath::Max(0.0f, ClearDistance));
    }

    bBlockedByAhead = AllowedAdvance < DesiredAdvance - UE_SMALL_NUMBER;
    if (AllowedAdvance > 0.0f)
    {
        AddActorWorldOffset(FVector(0.0f, -AllowedAdvance, 0.0f), true);
    }
}

void AGunnerZombie::SetRouteMovement(bool bBoss)
{
    bOnRoute = true;
    bIsBoss = bBoss;
}

void AGunnerZombie::AdvanceOnRoute(APlayerFormation* Target, float DeltaSeconds)
{
    RouteAge += DeltaSeconds;
    FVector Position = GetActorLocation();
    const FVector Player = Target->GetActorLocation();
    const float Gap = Position.Y - Player.Y;
    if (bIsBoss)
    {
        // 前半段横向压制，后半段直冲防线。冲线即失败，不能靠横移跳过首领。
        Position.X = BossAmplitude * FMath::Sin(RouteAge * BossAngularSpeed);
        Position.Y -= DeltaSeconds * (Gap > BossApproachDistance ? BossApproachSpeed :
            RouteAge < BossRushTime ? BossPressureSpeed : BossRushSpeed);
        if (Gap <= BossBreachDistance)
        {
            Target->ReceiveDamage(Target->GetMaxHealth());
            return;
        }
    }
    else
    {
        // 桥面向后滚动。靠近时追踪编队，最后一段锁定冲刺方向，留出横移窗口。
        Position.Y -= (RouteBaseSpeed + RouteSpeedScale * GetCurrentMoveSpeed()) * DeltaSeconds;
        if (Gap > ChaseStopDistance && Gap < ChaseStartDistance)
        {
            const float Speed = TypeId == TEXT("Runner") ? RunnerChaseSpeed : ChaseSpeed;
            Position.X = FMath::FInterpConstantTo(Position.X, Player.X, DeltaSeconds, Speed);
        }
        if (Position.Y - Player.Y <= ContactDistance)
        {
            if (FMath::Abs(Position.X - Player.X) <= Target->GetFrontHalfWidth() + GetBodyRadius() * ContactRadiusScale)
            {
                Target->ReceiveDamage(ContactDamage);
            }
            Destroy();
            return;
        }
    }
    SetActorLocation(Position);
}

void AGunnerZombie::ApplyStatMultipliers(
    float HealthMultiplier, float MoveSpeedMultiplier, float ContactDamageMultiplier)
{
    // 倍率下限保护：避免 0 或负数把血量/速度打到非法值
    Health = FMath::Max(1.0f, Health * FMath::Max(0.01f, HealthMultiplier));
    MoveSpeed = FMath::Max(0.0f, MoveSpeed * FMath::Max(0.0f, MoveSpeedMultiplier));
    ContactDamage = FMath::Max(0.0f, ContactDamage * FMath::Max(0.0f, ContactDamageMultiplier));
}

void AGunnerZombie::ApplySlow(float SpeedMultiplier, float Duration)
{
    if (Duration <= 0.0f)
    {
        return;
    }

    const float ClampedMultiplier = FMath::Clamp(SpeedMultiplier, 0.0f, 1.0f);
    if (ClampedMultiplier >= 1.0f)
    {
        return;
    }

    if (SlowTimeRemaining > 0.0f)
    {
        // 已有减速在生效：取更慢的倍率与更长的剩余时间，避免弱减速覆盖强减速
        ActiveSlowMultiplier = FMath::Min(ActiveSlowMultiplier, ClampedMultiplier);
        SlowTimeRemaining = FMath::Max(SlowTimeRemaining, Duration);
    }
    else
    {
        ActiveSlowMultiplier = ClampedMultiplier;
        SlowTimeRemaining = Duration;
    }
}

void AGunnerZombie::ClearSlow()
{
    SlowTimeRemaining = 0.0f;
    ActiveSlowMultiplier = 1.0f;
}

float AGunnerZombie::GetCurrentMoveSpeed() const
{
    const float SpeedScale = SlowTimeRemaining > 0.0f
        ? FMath::Clamp(ActiveSlowMultiplier, 0.0f, 1.0f)
        : 1.0f;
    return MoveSpeed * SpeedScale;
}

float AGunnerZombie::GetBodyRadius() const
{
    return Capsule ? Capsule->GetScaledCapsuleRadius() : 0.0f;
}

void AGunnerZombie::SetFormation(APlayerFormation* InFormation)
{
    Formation = InFormation;

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] Zombie %s[%s] bound to %s"),
        *GetName(), *TypeId.ToString(),
        InFormation ? *InFormation->GetName() : TEXT("null"));
}

void AGunnerZombie::ReceiveProjectileDamage(float Damage)
{
    if (Health <= 0.0f || Damage <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(0.0f, Health - Damage);
    UE_LOG(LogTemp, Verbose, TEXT("Zombie %s[%s] took %.1f damage and has %.1f health"),
        *GetName(), *TypeId.ToString(), Damage, Health);
    if (Health == 0.0f)
    {
        // 被子弹击杀才计分（接触自爆走 Tick 分支，不经过这里）
        if (AGunnerGameMode* GameMode = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
        {
            GameMode->NotifyZombieKilled(this);
        }

        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SetActorTickEnabled(false);
        if (DeathAnimation)
        {
            Mesh->PlayAnimation(DeathAnimation, false);
        }
        SetLifeSpan(DeathAnimation ? DeathAnimation->GetPlayLength() + 0.4f : 0.4f);
        return;
    }

    // 受击减速：按原型/蓝图配置刷新减速（倍率 >=1 或时长 <=0 时无效果）
    ApplySlow(HitSlowSpeedMultiplier, HitSlowDuration);

    if (HitAnimation)
    {
        Mesh->PlayAnimation(HitAnimation, false);
        HitTimeRemaining = FMath::Min(0.25f, HitAnimation->GetPlayLength());
    }
}
