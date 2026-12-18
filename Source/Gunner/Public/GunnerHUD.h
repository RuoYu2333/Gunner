#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GunnerHUD.generated.h"

class APlayerFormation;
class AGunnerSpawner;

UCLASS()
class GUNNER_API AGunnerHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    // 缓存编队引用，避免每帧遍历关卡
    APlayerFormation* ResolvePlayerFormation();

    // 缓存刷怪器引用（可能由 GameMode 在 BeginPlay 里才生成，所以允许为空）
    AGunnerSpawner* ResolveSpawner();

    TWeakObjectPtr<APlayerFormation> CachedFormation;

    TWeakObjectPtr<AGunnerSpawner> CachedSpawner;
};
