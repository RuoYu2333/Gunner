#include "Soldier.h"
#include "WeaponComponent.h"
#include "Components/SkeletalMeshComponent.h"

ASoldier::ASoldier()
{
    PrimaryActorTick.bCanEverTick = false;

    SoldierMesh =
        CreateDefaultSubobject<USkeletalMeshComponent>(
            TEXT("SoldierMesh")
        );

    RootComponent = SoldierMesh;

    SoldierMesh->SetCollisionEnabled(
        ECollisionEnabled::NoCollision
    );

    WeaponComponent =
        CreateDefaultSubobject<UWeaponComponent>(
            TEXT("WeaponComponent")
        );
}