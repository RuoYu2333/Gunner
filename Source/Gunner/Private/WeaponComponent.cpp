#include "WeaponComponent.h"
#include "GunnerGameMode.h"
#include "GunnerRoute.h"
#include "Projectile.h"
#include "GunnerZombie.h"
#include "GunnerTracerComponent.h"
#include "Engine/OverlapResult.h"
#include "Components/SceneComponent.h"
#include "PlayerFormation.h"
#include "Engine/World.h"
#include "TimerManager.h"

UWeaponComponent::UWeaponComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    Flame = { 0.62f, 0.44f, 1150.f, 166.f, FLinearColor(6.f, 0.96f, 0.025f) };
    Laser = { 1.5f, 0.68f, 3350.f, 27.f, FLinearColor(0.015f, 2.7f, 6.f) };
    Cannon = { 8.8f, 2.05f, 3800.f, 80.f, FLinearColor(4.0f, 0.12f, 6.f) };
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
        GetEffectiveFireInterval(),
        true
    );
}

float UWeaponComponent::GetEffectiveFireInterval() const
{
    const auto* Squad = GetOwner() ? Cast<APlayerFormation>(GetOwner()->GetOwner()) : nullptr;
    const auto Type = Squad ? Squad->GetWeaponType() : EGunnerWeapon::Rifle;
    const FGunnerBeam* Beam = GetBeam(Type);
    const float Multiplier = Beam ? Beam->IntervalScale : Type == EGunnerWeapon::Shotgun ? ShotgunIntervalScale : 1.f;
    return FMath::Max3(0.01f, MinFireInterval, FireInterval * Multiplier / RateScale);
}

float UWeaponComponent::EstimateGateHitsPerSecond(EGunnerWeapon Type, float HalfWidth, float Distance) const
{
    // 按门从远处滚到枪口的全过程估算。短程武器只能打到后半段，外侧弹丸会散出门外。
    const float Range = FMath::Max(1.f, Distance);
    float Hits = 1.f;
    if (const FGunnerBeam* Beam = GetBeam(Type))
    {
        Hits = FMath::Clamp(Beam->Range / Range, 0.f, 1.f) * (Type == EGunnerWeapon::Cannon ? 3.f : 1.f);
    }
    else if (Type == EGunnerWeapon::Shotgun)
    {
        Hits = 0.f;
        const int32 Count = FMath::Clamp(PelletCount, 1, 15);
        for (int32 i = 0; i < Count; ++i)
        {
            const float Angle = GunnerWeapon::SpreadAngle(i, Count, SpreadDegrees);
            const float Drift = Range * FMath::Abs(FMath::Tan(FMath::DegreesToRadians(Angle)));
            Hits += FMath::Min(1.f, HalfWidth / FMath::Max(1.f, Drift));
        }
    }
    return Hits / GetEffectiveFireInterval();
}

bool UWeaponComponent::IsFiring() const
{
    return GetWorld() && GetWorld()->GetTimerManager().IsTimerActive(FireTimerHandle);
}

void UWeaponComponent::SetAutoFire(bool bEnabled)
{
    bAutoFire = bEnabled;
    if (HasBegunPlay())
    {
        if (bEnabled)
        {
            StartFire();
        }
        else
        {
            StopFire();
        }
    }
}

void UWeaponComponent::SetFireInterval(float Seconds)
{
    FireInterval = FMath::Max(0.01f, Seconds);
    if (IsFiring())
    {
        StartFire();
    }
}

void UWeaponComponent::SetFireRateScale(float Scale)
{
    RateScale = FMath::Max(0.1f, Scale);
    if (IsFiring())
    {
        StartFire();
    }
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

const FGunnerBeam* UWeaponComponent::GetBeam(EGunnerWeapon Type) const
{
    switch (Type)
    {
    case EGunnerWeapon::Flamethrower: return &Flame;
    case EGunnerWeapon::Laser: return &Laser;
    case EGunnerWeapon::Cannon: return &Cannon;
    default: return nullptr;
    }
}

void UWeaponComponent::Fire()
{
    AActor* Owner = GetOwner();
    if (!Owner || !ProjectileClass || !GetWorld())
    {
        return;
    }
    AGunnerGameMode* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
    if (GM && GM->GetGamePhase() != EGunnerGamePhase::Playing)
    {
        return;
    }
    auto* Squad = Cast<APlayerFormation>(Owner->GetOwner());
    const auto Type = Squad ? Squad->GetWeaponType() : EGunnerWeapon::Rifle;
    AGunnerRoute* Road = GM ? GM->GetRoute() : nullptr;
    float Scale = Squad ? Squad->GetDamageScale() : 1.f;
    if (Road && Road->GetBoostSeconds() > 0.f)
    {
        Scale *= FMath::Max(1.f, Road->BoostMultiplier);
    }
    const FVector Start = Owner->GetActorLocation() + MuzzleOffset;
    if (GM)
    {
        GM->PlayVolley();
    }
    if (const FGunnerBeam* Beam = GetBeam(Type))
    {
        FireBeam(Squad, Road, Start, *Beam, Scale);
        return;
    }

    const bool bSpread = Type == EGunnerWeapon::Shotgun;
    const int32 Count = bSpread ? FMath::Clamp(PelletCount, 1, 15) : 1;
    FActorSpawnParameters Params;
    Params.Owner = Owner;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (int32 i = 0; i < Count; ++i)
    {
        AProjectile* Shot = GetWorld()->SpawnActor<AProjectile>(ProjectileClass, Start, FRotator(0, 90, 0), Params);
        if (Shot)
        {
            if (bSpread)
            {
                Shot->ConfigurePellet(GunnerWeapon::SpreadAngle(i, Count, SpreadDegrees), Squad->Tracers);
            }
            Shot->ScaleDamage(Scale * (bSpread ? PelletDamage : 1.f));
        }
    }
}

void UWeaponComponent::FireBeam(APlayerFormation* Squad, AGunnerRoute* Road, const FVector& Start,
    const FGunnerBeam& Beam, float Scale)
{
    const EGunnerWeapon Type = Squad->GetWeaponType();
    const bool bCone = Type == EGunnerWeapon::Flamethrower;
    const bool bCannon = Type == EGunnerWeapon::Cannon;
    const float Damage = ProjectileClass.GetDefaultObject()->GetBaseDamage() * Scale * Beam.DamageScale;
    // 先收集同一束射线可能击中的对象，再结算。贯穿和爆炸重叠时只伤害一次。
    const float Extra = bCannon ? FMath::Max(0.f, BlastRadius) : 0.f;
    const FVector Center = Start + FVector(0.f, Beam.Range * 0.5f, 0.f);
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByObjectType(Hits, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeBox(FVector(Beam.Radius + Extra, Beam.Range * 0.5f + Extra, 450.f)));
    TArray<AGunnerZombie*, TInlineAllocator<32>> Targets;
    FVector FirstImpact = FVector::ZeroVector;
    bool bHit = false;
    for (const FOverlapResult& Hit : Hits)
    {
        auto* Enemy = Cast<AGunnerZombie>(Hit.GetActor());
        if (!Enemy || !Enemy->IsAliveZombie())
        {
            continue;
        }
        const FVector P = Enemy->GetActorLocation();
        const float D = P.Y - Start.Y;
        if (D >= -Enemy->GetBodyRadius() && D <= Beam.Range + Enemy->GetBodyRadius() &&
            FMath::Abs(P.X - Start.X) <= Beam.WidthAt(D, bCone) + Enemy->GetBodyRadius())
        {
            Targets.AddUnique(Enemy);
            if (!bHit || P.Y < FirstImpact.Y)
            {
                FirstImpact = FVector(P.X, P.Y, Start.Z);
                bHit = true;
            }
        }
    }
    if (bHit && Extra > 0.f)
    {
        for (const FOverlapResult& Hit : Hits)
        {
            auto* Enemy = Cast<AGunnerZombie>(Hit.GetActor());
            if (Enemy && Enemy->IsAliveZombie() &&
                FVector::Dist2D(Enemy->GetActorLocation(), FirstImpact) <= Extra + Enemy->GetBodyRadius())
            {
                Targets.AddUnique(Enemy);
            }
        }
    }
    for (auto* Enemy : Targets)
    {
        Enemy->ReceiveProjectileDamage(Damage);
    }
    if (Road)
    {
        Road->HitWithBeam(Start, Beam, Type);
    }
    // 后排与前排的同列射线叠在一起，合并渲染以避免过曝，伤害仍逐人计算。
    if (Squad->Tracers && GetOwner()->GetRootComponent()->GetRelativeLocation().Y >= -1.f)
    {
        Squad->Tracers->Emit(Type, Beam, Start, bHit ? &FirstImpact : nullptr, Extra, GetEffectiveFireInterval());
    }
}
