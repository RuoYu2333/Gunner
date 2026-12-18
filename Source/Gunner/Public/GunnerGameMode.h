#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GunnerGameMode.generated.h"

class AGunnerSpawner;

UCLASS()
class GUNNER_API AGunnerGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AGunnerGameMode();

    virtual void BeginPlay() override;

    // 由编队血量归零时调用，只生效一次
    void NotifyPlayerDefeated();

    bool IsPlayerDefeated() const { return bPlayerDefeated; }

    // 当前刷怪器：关卡里预放置的优先，否则按 SpawnerClass 自动生成
    UFUNCTION(BlueprintPure, Category = "Spawn")
    AGunnerSpawner* GetSpawner() const { return Spawner.Get(); }

    // 关卡里没有预放置 Spawner 时自动生成的类，可换成 Spawner 蓝图子类
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Spawn")
    TSubclassOf<AGunnerSpawner> SpawnerClass;

private:
    bool bPlayerDefeated = false;

    TWeakObjectPtr<AGunnerSpawner> Spawner;
};
