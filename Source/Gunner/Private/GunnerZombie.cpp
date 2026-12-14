#include "GunnerZombie.h"
#include "PlayerFormation.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
}

void AGunnerZombie::BeginPlay()
{
    Super::BeginPlay();

    if (WalkAnimation)
    {
        Mesh->PlayAnimation(WalkAnimation, true);
    }
    SetLifeSpan(25.0f);
}

void AGunnerZombie::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (HitTimeRemaining > 0.0f)
    {
        HitTimeRemaining -= DeltaSeconds;
        if (HitTimeRemaining <= 0.0f && WalkAnimation)
        {
            Mesh->PlayAnimation(WalkAnimation, true);
        }
        return;
    }

    APlayerFormation* Target = Formation.Get();
    if (!IsValid(Target) || Target->IsDefeated())
    {
        // 目标已销毁或已失败时停止推进，避免继续吃伤害
        return;
    }

    const float GapY = GetActorLocation().Y - Target->GetActorLocation().Y;
    if (GapY <= StopDistanceY)
    {
        if (!bReached)
        {
            bReached = true;
            Target->ReceiveDamage(ContactDamage);

            // 自爆消失：Destroy 之后不能再访问任何成员
            Destroy();
        }
        return;
    }

    AddActorWorldOffset(FVector(0.0f, -MoveSpeed * DeltaSeconds, 0.0f), true);
}

void AGunnerZombie::SetFormation(APlayerFormation* InFormation)
{
    Formation = InFormation;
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

    if (HitAnimation)
    {
        Mesh->PlayAnimation(HitAnimation, false);
        HitTimeRemaining = FMath::Min(0.25f, HitAnimation->GetPlayLength());
    }
}
