#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Soldier.generated.h"

class USkeletalMeshComponent;
class UAnimSequence;
class UWeaponComponent;

UCLASS()
class GUNNER_API ASoldier : public AActor
{
    GENERATED_BODY()

public:
    ASoldier();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Soldier|Animation")
    TObjectPtr<UAnimSequence> ArmedRun;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Soldier|Animation", meta = (ClampMin = "0.01"))
    float RunPlayRate = 1.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Soldier")
    USkeletalMeshComponent* SoldierMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Weapon")
    UWeaponComponent* WeaponComponent;
};
