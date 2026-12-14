#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Projectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

UCLASS()
class GUNNER_API AProjectile : public AActor
{
    GENERATED_BODY()

public:
    AProjectile();

    virtual void Tick(float DeltaTime) override;

protected:
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Projectile")
    USphereComponent* CollisionComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Projectile")
    UStaticMeshComponent* ProjectileMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Projectile")
    UProjectileMovementComponent* ProjectileMovement;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Projectile")
    float Damage = 10.0f;

    // 道路边界

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Projectile|Bounds")
    float RoadMinX = -700.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Projectile|Bounds")
    float RoadMaxX = 700.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Projectile|Bounds")
    float RoadMinY = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Projectile|Bounds")
    float RoadMaxY = 5000.0f;

private:
    FVector PreviousLocation = FVector::ZeroVector;
};
