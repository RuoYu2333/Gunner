#include "WeaponComponent.h"
#include "Projectile.h"
#include "Engine/World.h"
#include "TimerManager.h"

UWeaponComponent::UWeaponComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UWeaponComponent::BeginPlay()
{
    Super::BeginPlay();

    if (bAutoFire)
    {
        StartFire();
    }
}

void UWeaponComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    StopFire();

    Super::EndPlay(EndPlayReason);
}

void UWeaponComponent::StartFire()
{
    if (!GetWorld() || !ProjectileClass)
    {
        return;
    }

    GetWorld()->GetTimerManager().SetTimer(
        FireTimerHandle,
        this,
        &UWeaponComponent::Fire,
        FireInterval,
        true
    );
}

void UWeaponComponent::StopFire()
{
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(
            FireTimerHandle
        );
    }
}

void UWeaponComponent::Fire()
{
    AActor* Owner = GetOwner();

    if (!Owner || !ProjectileClass || !GetWorld())
    {
        return;
    }

    const FVector SpawnLocation =
        Owner->GetActorLocation() + MuzzleOffset;

    const FVector FireDirection =
        FVector(0.0f, 1.0f, 0.0f);

    const FRotator SpawnRotation =
        FireDirection.Rotation();

    FActorSpawnParameters SpawnParams;

    SpawnParams.Owner = Owner;

    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    GetWorld()->SpawnActor<AProjectile>(
        ProjectileClass,
        SpawnLocation,
        SpawnRotation,
        SpawnParams
    );
}