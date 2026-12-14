#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GunnerHUD.generated.h"

class APlayerFormation;

UCLASS()
class GUNNER_API AGunnerHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    // 缓存编队引用，避免每帧遍历关卡
    APlayerFormation* ResolvePlayerFormation();

    TWeakObjectPtr<APlayerFormation> CachedFormation;
};
