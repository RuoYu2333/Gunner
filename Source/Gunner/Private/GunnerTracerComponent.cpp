#include "GunnerTracerComponent.h"
#include "GunnerGameMode.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UGunnerTracerComponent::UGunnerTracerComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    SetCastShadow(false);
    SetNumCustomDataFloats(4);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Weapon/Materials/M_GunnerTracer.M_GunnerTracer"));
    SetStaticMesh(Ball.Object);
    SetMaterial(0, Glow.Object);
}

void UGunnerTracerComponent::PelletTrail(const FVector& End, const FVector& Direction)
{
    Trails.Emplace(Direction.Rotation(), End - Direction * 49.f, FVector(1.2, .074, .074));
}

void UGunnerTracerComponent::Emit(EGunnerWeapon Type, const FGunnerBeam& Beam, FVector Start,
    const FVector* Hit, float Blast, float Interval)
{
    const float Duration = Type == EGunnerWeapon::Flamethrower ? FMath::Max(Interval, .19f) :
        Type == EGunnerWeapon::Cannon ? .30f : .135f;
    Pulses.Add({Type, Beam, Start, Hit ? *Hit : FVector::ZeroVector, Blast, 0.f, Duration, Hit != nullptr});
}

void UGunnerTracerComponent::Particle(FVector Center, FVector Size, FLinearColor Tint, float Alpha, FQuat R)
{
    Parts.Emplace(R, Center, Size / 100.);
    Colors.Append({Tint.R, Tint.G, Tint.B, FMath::Clamp(Alpha, 0.f, 1.f)});
}

void UGunnerTracerComponent::RenderPulse(const FPulse& Pulse)
{
    const float T = Pulse.Age / Pulse.Duration;
    const float Fade = 1.f - T;
    const float Range = Pulse.Beam.Range;
    const auto& P = Pulse.Start;
    const FLinearColor C = Pulse.Beam.Color;
    if (Pulse.Type == EGunnerWeapon::Flamethrower)
    {
        // 在枪口维持短焰芯，焰流越远越散，火星上扬后消退。
        Particle(P + FVector(0, 103, 0), FVector(23, 215, 23), FLinearColor(6, 3.5, .38), .82f * Fade);
        for (int32 i = 0; i < 15; ++i)
        {
            const float U = (i + T) / 15.f;
            const float D = Range * U;
            const float Noise = float(P.X) * .143f + i * 4.7f - T * 4.2f;
            const float Width = Pulse.Beam.WidthAt(D, true);
            const float Radius = 16.f + Width * (.19f + .08f * FMath::Sin(Noise));
            const FVector Q = P + FVector(FMath::Sin(Noise) * Width * .42f, D,
                FMath::Cos(Noise * 2.f) * Width * .21f + U * U * 88.f);
            const float Opacity = Fade * (1.f - .76f * U);
            const FQuat Direction(FVector::UpVector, .19f * FMath::Cos(Noise));
            Particle(Q, FVector(Radius * 2.7f, 200.f, Radius * 2.4f),
                FLinearColor(C.R, C.G * .11f, C.B), .56f * Opacity, Direction);
            Particle(Q, FVector(Radius * 1.15f, 154.f, Radius),
                FMath::Lerp(FLinearColor(6.f,3.2f,.2f), C, U), .94f * Opacity, Direction);
            if (i % 2)
            {
                Particle(Q + FVector(FMath::Cos(Noise) * Width, 65.f, 42.f + 90.f * T),
                    FVector(9, 44, 9), FLinearColor(9, 3, .18f), Fade, Direction);
            }
        }
    }
    else
    {
        const bool bHeavy = Pulse.Type == EGunnerWeapon::Cannon;
        const float R = (bHeavy ? 46.f : 14.f) * (1.f - .7f * T);
        const FVector Mid = P + FVector(0.f, Range * .5f, 0.f);
        Particle(Mid, FVector(R * 3.f, Range, R * 3.f), C, .21f * Fade);
        Particle(Mid, FVector(R, Range, R), C, .96f * Fade);
        Particle(Mid, FVector(R * .36f, Range, R * .36f), FLinearColor(7, 8, 10), Fade);
        Particle(P, FVector(R * 1.7f, R * 2.5f, R * 1.7f), C, Fade);
        if (bHeavy)
        {
            for (int32 i = 0; i < 8; ++i)
            {
                const float Y = Range * (i + T) / 8.f;
                const float X = R * FMath::Sin(T * 9.f + i * PI);
                Particle(P + FVector(X, Y, 0), FVector(9, 170, 9), C, Fade);
            }
        }
    }
    if (!Pulse.bHit)
    {
        return;
    }
    const bool bBlast = Pulse.Type == EGunnerWeapon::Cannon;
    const float Radius = bBlast ? Pulse.Blast : 65.f;
    const int32 Rays = bBlast ? 18 : 5;
    const float Extent = Radius * (1.f - Fade * Fade);
    Particle(Pulse.Impact, FVector(Radius * (bBlast ? 1.3f : .8f) * Fade), C, .68f * Fade);
    for (int32 i = 0; i < Rays; ++i)
    {
        const float A = i * 2.f * PI / Rays;
        const FVector Q = Pulse.Impact + FVector(FMath::Cos(A) * Extent, FMath::Sin(A) * Extent, T * 50.f);
        Particle(Q, FVector(bBlast ? Radius * .36f : 32.f, 10, 9), C, Fade,
            FQuat(FVector::UpVector, A + (bBlast ? PI * .5f : 0.f)));
    }
}

void UGunnerTracerComponent::TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Delta, TickType, Tick);
    if (Pulses.IsEmpty() && Trails.IsEmpty() && GetInstanceCount() == 0)
    {
        return;
    }
    const auto* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
    if (GM && GM->GetGamePhase() != EGunnerGamePhase::Playing)
    {
        Pulses.Reset();
        Trails.Reset();
    }
    Parts.Reset();
    Colors.Reset();
    for (const FTransform& Trail : Trails)
    {
        Parts.Add(Trail);
        Colors.Append({7.f, 1.3f, .03f, .85f});
    }
    Trails.Reset();
    for (FPulse& Pulse : Pulses)
    {
        RenderPulse(Pulse);
        Pulse.Age += Delta;
    }
    Pulses.RemoveAll([](const FPulse& Pulse) { return Pulse.Age >= Pulse.Duration; });

    if (Parts.IsEmpty())
    {
        ClearInstances();
        return;
    }
    const int32 OldCount = GetInstanceCount();
    if (Parts.Num() > OldCount)
    {
        TArray<FTransform> Added;
        Added.Append(Parts.GetData() + OldCount, Parts.Num() - OldCount);
        AddInstances(Added, false, true, false);
    }
    else if (OldCount > Parts.Num())
    {
        // 缩短尾部时隐藏多余实例，持续开火期间复用已经分配的空间。
        const FTransform Hidden(FQuat::Identity, GetComponentLocation(), FVector::ZeroVector);
        while (Parts.Num() < OldCount)
        {
            Parts.Add(Hidden);
        }
        Colors.SetNumZeroed(OldCount * 4);
    }
    SetCustomData(0, Parts.Num() - 1, Colors);
    BatchUpdateInstancesTransforms(0, Parts, true, true, true);
}
