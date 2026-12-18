#include "GunnerGameMode.h"

#include "GunnerHUD.h"
#include "GunnerSpawner.h"

#include "Engine/World.h"
#include "EngineUtils.h"

AGunnerGameMode::AGunnerGameMode()
{
    HUDClass = AGunnerHUD::StaticClass();
    SpawnerClass = AGunnerSpawner::StaticClass();
}

void AGunnerGameMode::BeginPlay()
{
    Super::BeginPlay();

    // 关卡里已经摆了 Spawner（比如手动放置的蓝图子类）就复用，否则自动创建一个
    for (TActorIterator<AGunnerSpawner> It(GetWorld()); It; ++It)
    {
        Spawner = *It;
        break;
    }

    if (!Spawner.IsValid())
    {
        UClass* ClassToSpawn = SpawnerClass.Get()
            ? SpawnerClass.Get()
            : AGunnerSpawner::StaticClass();

        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        Spawner = GetWorld()->SpawnActor<AGunnerSpawner>(
            ClassToSpawn, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] GameMode %s spawner=%s class=%s"),
        *GetName(),
        Spawner.IsValid() ? *Spawner->GetName() : TEXT("null"),
        Spawner.IsValid() ? *Spawner->GetClass()->GetName() : TEXT("null"));
}

void AGunnerGameMode::NotifyPlayerDefeated()
{
    if (bPlayerDefeated)
    {
        return;
    }

    bPlayerDefeated = true;

    UE_LOG(LogTemp, Warning, TEXT("Gunner: player defeated, waiting for restart"));
}
