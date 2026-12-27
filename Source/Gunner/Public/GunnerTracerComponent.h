#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GunnerWeapon.h"
#include "GunnerTracerComponent.generated.h"

/** 每支编队共用一组世界空间粒子。伤害由武器结算，视觉残影不重复造成伤害。 */
UCLASS()
class GUNNER_API UGunnerTracerComponent : public UInstancedStaticMeshComponent
{
    GENERATED_BODY()
public:
    UGunnerTracerComponent();
    virtual void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
    void PelletTrail(const FVector& End, const FVector& Direction);
    void Emit(EGunnerWeapon Type, const FGunnerBeam& Beam, FVector Start, const FVector* Hit, float Blast, float Interval);

private:
    struct FPulse
    {
        EGunnerWeapon Type;
        FGunnerBeam Beam;
        FVector Start;
        FVector Impact;
        float Blast;
        float Age;
        float Duration;
        bool bHit;
    };
    TArray<FPulse> Pulses;
    TArray<FTransform> Trails;
    TArray<FTransform> Parts;
    TArray<float> Colors;
    void Particle(FVector Center, FVector Size, FLinearColor Tint, float Alpha, FQuat R = FQuat::Identity);
    void RenderPulse(const FPulse& Pulse);
};
