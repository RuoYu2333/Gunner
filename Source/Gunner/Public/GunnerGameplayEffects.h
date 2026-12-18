#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GunnerGameplayEffects.generated.h"

/**
 * 血量增减的瞬时 GameplayEffect。
 * 通过 SetByCaller（DataName = "HealthDelta"）传入带符号的数值：负值扣血、正值回血。
 * 上下限钳制由 UGunnerAttributeSet 负责。
 *
 * 蓝图里也可以直接基于 UGunnerAttributeSet 配置新的 GameplayEffect 扩展玩法。
 */
UCLASS()
class GUNNER_API UGunnerHealthDeltaGameplayEffect : public UGameplayEffect
{
    GENERATED_BODY()

public:
    // SetByCaller 使用的 DataName
    static const FName HealthDeltaDataName;

    UGunnerHealthDeltaGameplayEffect();
};
