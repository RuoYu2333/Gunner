#include "GunnerZombie.h"
#include "PlayerFormation.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AGunnerZombie::AGunnerZombie()
{
    PrimaryActorTick.bCanEverTick = true;
    Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Hurtbox"));
    SetRootComponent(Capsule);
    Capsule->InitCapsuleSize(72.0f, StandingHalfHeight);
    Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Capsule->SetCollisionObjectType(ECC_Pawn);
    Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
    Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
    Capsule->SetGenerateOverlapEvents(true);

    Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ZombieMesh"));
    Mesh->SetupAttachment(Capsule);
    Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -StandingHalfHeight));
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
    Mesh->SetSkeletalMesh(ZombieMesh.Object);
    if (ColorMaterial.Succeeded())
    {
        for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
        {
            Mesh->SetMaterial(Index, ColorMaterial.Object);
        }
    }
    if (const USkeletalMesh* SkeletalMesh = Mesh->GetSkeletalMeshAsset())
    {
        const FBoxSphereBounds Bounds = SkeletalMesh->GetImportedBounds();
        if (Bounds.BoxExtent.Z > UE_SMALL_NUMBER)
        {
            const float Scale = StandingHalfHeight / Bounds.BoxExtent.Z;
            Mesh->SetRelativeScale3D(FVector(Scale));
            Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, -Bounds.Origin.Z * Scale));
        }
    }
    WalkAnimation = Walk.Object;
    HitAnimation = Hit.Object;
    DeathAnimation = Death.Object;

    if (!ZombieMesh.Succeeded())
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

void AGunnerZombie::BeginPlay()
{
    Super::BeginPlay();

    if (WalkAnimation)
    {
        Mesh->PlayAnimation(WalkAnimation, true);
    }
    SetLifeSpan(25.0f);

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Zombie %s spawned Y=%.0f mesh=%s formation=%s"),
        *GetName(),
        GetActorLocation().Y,
        Mesh->GetSkeletalMeshAsset() ? TEXT("ok") : TEXT("null"),
        Formation.IsValid() ? TEXT("ok") : TEXT("null"));
}

void AGunnerZombie::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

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
                TEXT("[Gunner] Zombie %s stalled target=%s defeated=%d Y=%.0f"),
                *GetName(),
                IsValid(Target) ? *Target->GetName() : TEXT("null"),
                (IsValid(Target) && Target->IsDefeated()) ? 1 : 0,
                GetActorLocation().Y);
        }
        return;
    }

    const float GapY = GetActorLocation().Y - Target->GetActorLocation().Y;

    if (bLogTick)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Gunner] Zombie %s Y=%.0f GapY=%.0f"),
            *GetName(), GetActorLocation().Y, GapY);
    }

    if (GapY <= StopDistanceY)
    {
        if (!bReached)
        {
            bReached = true;
            UE_LOG(LogTemp, Warning,
                TEXT("[Gunner] Zombie %s contact GapY=%.0f damage=%.0f"),
                *GetName(), GapY, ContactDamage);
            Target->ReceiveDamage(ContactDamage);

            // 自爆消失：Destroy 之后不能再访问任何成员
            Destroy();
        }
        return;
    }

    AddActorWorldOffset(FVector(0.0f, -GetCurrentMoveSpeed() * DeltaSeconds, 0.0f), true);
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

void AGunnerZombie::SetFormation(APlayerFormation* InFormation)
{
    Formation = InFormation;

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] Zombie %s bound to %s"),
        *GetName(),
        InFormation ? *InFormation->GetName() : TEXT("null"));
}

void AGunnerZombie::ReceiveProjectileDamage(float Damage)
{
    if (Health <= 0.0f || Damage <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(0.0f, Health - Damage);
    UE_LOG(LogTemp, Verbose, TEXT("Zombie %s took %.1f damage and has %.1f health"), *GetName(), Damage, Health);
    if (Health == 0.0f)
    {
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SetActorTickEnabled(false);
        if (DeathAnimation)
        {
            Mesh->PlayAnimation(DeathAnimation, false);
        }
        SetLifeSpan(DeathAnimation ? DeathAnimation->GetPlayLength() + 0.4f : 0.4f);
        return;
    }

    // 受击减速：按蓝图配置刷新减速（倍率 >=1 或时长 <=0 时无效果）
    ApplySlow(HitSlowSpeedMultiplier, HitSlowDuration);

    if (HitAnimation)
    {
        Mesh->PlayAnimation(HitAnimation, false);
        HitTimeRemaining = FMath::Min(0.25f, HitAnimation->GetPlayLength());
    }
}
