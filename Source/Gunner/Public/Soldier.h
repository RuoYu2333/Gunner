#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Soldier.generated.h"

class USkeletalMeshComponent;
class UWeaponComponent;

UCLASS()
class GUNNER_API ASoldier : public AActor
{
    GENERATED_BODY()

public:
    ASoldier();

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Soldier")
    USkeletalMeshComponent* SoldierMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Weapon")
    UWeaponComponent* WeaponComponent;
};