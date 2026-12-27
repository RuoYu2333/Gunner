#include "GunnerRoute.h"

#include "GunnerGameMode.h"
#include "GunnerSpawner.h"
#include "GunnerZombie.h"
#include "PlayerFormation.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void AGunnerRoute::StartEndlessSupplies(AGunnerSpawner* InSpawner)
{
    Spawner = InSpawner;
    Squad = Cast<APlayerFormation>(UGameplayStatics::GetActorOfClass(this, APlayerFormation::StaticClass()));
    if (Squad.IsValid())
    {
        Origin = Squad->GetActorLocation();
        NextSupply = FMath::Max(0.f, FirstSupplyTime);
    }
}

float AGunnerRoute::GetWeaponDropPercent(const AGunnerZombie* Enemy) const
{
    if (!Squad.IsValid() || !IsValid(Enemy) || Squad->GetWeaponType() == EGunnerWeapon::Cannon)
    {
        return 0.f;
    }
    const float Scale = Squad->IsOnRoute() ? RouteDropMultiplier : EndlessDropMultiplier;
    return FMath::Clamp(Enemy->GetWeaponDropPercent() * Scale, 0.f, 100.f);
}

void AGunnerRoute::EnemyKilled(AGunnerZombie* Enemy)
{
    const float Percent = GetWeaponDropPercent(Enemy);
    if (Percent >= 100.f || (Percent > 0.f && FMath::FRand() * 100.f < Percent))
    {
        UE_LOG(LogTemp, Display, TEXT("[Gunner] Upgrade roll succeeded type=%s chance=%.2f%%"),
            *Enemy->GetTypeId().ToString(), Percent);
        DropWeapon(Enemy->GetActorLocation());
    }
}

void AGunnerRoute::DropWeapon(FVector WorldLocation)
{
    const auto* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
    if (!Squad.IsValid() || !GM || GM->GetGamePhase() != EGunnerGamePhase::Playing)
    {
        return;
    }
    // 掉落沿原击杀车道靠近。近身击杀和边缘敌人也留出足够的接取时间与空间。
    FWeaponDrop& Drop = Drops.AddDefaulted_GetRef();
    const float Edge = FMath::Max(0.f, Squad->RoadHalfWidth - Squad->GetFrontHalfWidth());
    const float Y = FMath::Max(GetPickupY() + 240.f, float(WorldLocation.Y));
    Drop.Start = FVector(FMath::Clamp(float(WorldLocation.X), -Edge, Edge), Y, Origin.Z);
    Drop.Duration = FMath::Max(FMath::Max(.2f, MinCatchTime), (Y - GetPickupY()) / FMath::Max(1.f, DropSpeed));
    UE_LOG(LogTemp, Display, TEXT("[Gunner] Weapon drop t=%.2f x=%.0f travel=%.2f"), Elapsed, Drop.Start.X, Drop.Duration);
    OnWeaponDropped.Broadcast(Drop.Start);
}

bool AGunnerRoute::GetNearestWeaponDrop(FVector& Location, float& SecondsRemaining) const
{
    Location = FVector::ZeroVector;
    SecondsRemaining = 0.f;
    bool bFound = false;
    for (const auto& Drop : Drops)
    {
        const float Remaining = Drop.Duration - Drop.Age;
        if (!bFound || Remaining < SecondsRemaining)
        {
            Location = Drop.Position(GetPickupY());
            SecondsRemaining = FMath::Max(0.f, Remaining);
            bFound = true;
        }
    }
    return bFound;
}

bool AGunnerRoute::CanCatch(float X) const
{
    return Squad.IsValid() && FMath::Abs(Squad->GetActorLocation().X - X) <=
        DropRadius + Squad->GetFrontHalfWidth() * Layout.PickupWidthScale;
}

void AGunnerRoute::GrantWeapon()
{
    if (Squad->AdvanceWeapon())
    {
        Announce(FString::Printf(TEXT("武器升级   Lv.%d  %s"), Squad->GetWeaponLevel(),
            GunnerWeapon::Name(Squad->GetWeaponType())));
    }
    else
    {
        Squad->UpgradeWeapon(false);
        Announce(TEXT("武器已满级   威力 +1"));
    }
}

void AGunnerRoute::UpdateDrops(float DeltaSeconds)
{
    for (int32 i = Drops.Num() - 1; i >= 0 && !Squad->IsDefeated(); --i)
    {
        FWeaponDrop& Drop = Drops[i];
        Drop.Age += DeltaSeconds;
        if (Drop.Age < Drop.Duration)
        {
            continue;
        }
        if (CanCatch(Drop.Start.X))
        {
            Drops.RemoveAtSwap(i);
            GrantWeapon();
            if (const auto* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
            {
                GM->PlayPickup();
            }
        }
        else if (Drop.Age > Drop.Duration + .35f)
        {
            Drops.RemoveAtSwap(i);
            Announce(TEXT("错过武器升级"), true);
        }
    }
}
