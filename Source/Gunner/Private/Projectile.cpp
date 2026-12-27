#include "Projectile.h"
#include "GunnerZombie.h"
#include "GunnerGameMode.h"
#include "GunnerRoute.h"
#include "GunnerTracerComponent.h"
#include "Engine/World.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"

AProjectile::AProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;

    // 碰撞组件
    CollisionComponent =
        CreateDefaultSubobject<USphereComponent>(
            TEXT("CollisionComponent")
        );

    CollisionComponent->InitSphereRadius(8.0f);

    RootComponent = CollisionComponent;

    CollisionComponent->SetCollisionEnabled(
        ECollisionEnabled::NoCollision
    );

    // 子弹模型
    ProjectileMesh =
        CreateDefaultSubobject<UStaticMeshComponent>(
            TEXT("ProjectileMesh")
        );

    ProjectileMesh->SetupAttachment(RootComponent);

    ProjectileMesh->SetCollisionEnabled(
        ECollisionEnabled::NoCollision
    );

    // 子弹移动组件
    ProjectileMovement =
        CreateDefaultSubobject<UProjectileMovementComponent>(
            TEXT("ProjectileMovement")
        );

    ProjectileMovement->SetUpdatedComponent(
        CollisionComponent
    );

    ProjectileMovement->InitialSpeed = 3000.0f;
    ProjectileMovement->MaxSpeed = 3000.0f;

    ProjectileMovement->Velocity =
        FVector(0.0f, 1.0f, 0.0f);

    ProjectileMovement->bInitialVelocityInLocalSpace = false;

    ProjectileMovement->ProjectileGravityScale = 0.0f;

    ProjectileMovement->bRotationFollowsVelocity = true;

    // 最大生命周期，防止异常子弹残留
    InitialLifeSpan = 3.0f;
}

void AProjectile::BeginPlay()
{
    Super::BeginPlay();
    ProjectileMesh->SetCastShadow(false);
    PreviousLocation = GetActorLocation();
    AddTickPrerequisiteComponent(ProjectileMovement);
}

void AProjectile::ConfigurePellet(float Angle, UGunnerTracerComponent* Tracers)
{
    PelletEffects = Tracers;
    ProjectileMovement->Velocity = ProjectileMovement->Velocity.RotateAngleAxis(Angle, FVector::UpVector);
    SetActorRotation(ProjectileMovement->Velocity.Rotation());
    ProjectileMesh->SetRelativeScale3D(ProjectileMesh->GetRelativeScale3D() * FVector(0.68, 0.88, 0.88));
}

void AProjectile::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    const FVector Location = GetActorLocation();
    const AGunnerGameMode* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
    if (GM && GM->GetGamePhase() != EGunnerGamePhase::Playing)
    {
        Destroy();
        return;
    }
    TArray<FHitResult> Hits;
    const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ProjectileZombieSweep), false, this);
    GetWorld()->SweepMultiByObjectType(
        Hits, PreviousLocation, Location, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(CollisionComponent->GetScaledSphereRadius()), QueryParams);
    AGunnerZombie* Nearest = nullptr;
    float StopTime = 1.f;
    for (const FHitResult& Hit : Hits)
    {
        AGunnerZombie* Zombie = Cast<AGunnerZombie>(Hit.GetActor());
        if (Zombie && Zombie->IsAliveZombie() && Hit.Time <= StopTime)
        {
            Nearest = Zombie;
            StopTime = Hit.Time;
        }
    }
    if (GM && GM->GetRoute() &&
        GM->GetRoute()->TryHit(PreviousLocation, FMath::Lerp(PreviousLocation, Location, StopTime)))
    {
        Destroy();
        return;
    }
    if (Nearest)
    {
        Nearest->ReceiveProjectileDamage(Damage);
        Destroy();
        return;
    }
    if (auto* Effects = PelletEffects.Get())
    {
        Effects->PelletTrail(Location, ProjectileMovement->Velocity.GetSafeNormal());
    }
    PreviousLocation = Location;

    const bool bOutOfBounds =
        Location.X < RoadMinX ||
        Location.X > RoadMaxX ||
        Location.Y < RoadMinY ||
        Location.Y > RoadMaxY;

    if (bOutOfBounds)
    {
        Destroy();
    }
}
