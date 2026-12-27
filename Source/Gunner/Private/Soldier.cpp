#include "Soldier.h"
#include "WeaponComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "UObject/ConstructorHelpers.h"

ASoldier::ASoldier()
{
    PrimaryActorTick.bCanEverTick = false;
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Run(
        TEXT("/Game/Player/Meshes/Characters_Sam_SingleWeapon/SkeletalMeshes/Characters_Sam_SingleWeaponRun_Gun.Characters_Sam_SingleWeaponRun_Gun"));
    ArmedRun = Run.Object;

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

void ASoldier::BeginPlay()
{
    Super::BeginPlay();
    if (ArmedRun)
    {
        SoldierMesh->PlayAnimation(ArmedRun, true);
        SoldierMesh->SetPlayRate(RunPlayRate);
        SoldierMesh->SetPosition(FMath::FRand() * ArmedRun->GetPlayLength(), false);
    }
}
