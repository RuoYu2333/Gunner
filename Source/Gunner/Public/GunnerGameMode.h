#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GunnerGameMode.generated.h"

UCLASS()
class GUNNER_API AGunnerGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AGunnerGameMode();

    // 由编队血量归零时调用，只生效一次
    void NotifyPlayerDefeated();

    bool IsPlayerDefeated() const { return bPlayerDefeated; }

private:
    bool bPlayerDefeated = false;
};
