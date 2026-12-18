#include "WeaponComponent.h"
#include "GunnerGameMode.h"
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

    // 开始界面与结束界面不开火，进入战斗阶段后才射击
    if (const AGunnerGameMode* GameMode = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
    {
        if (GameMode->GetGamePhase() != EGunnerGamePhase::Playing)
        {
            return;
        }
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