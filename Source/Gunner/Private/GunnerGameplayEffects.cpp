#include "GunnerGameplayEffects.h"

#include "GunnerAttributeSet.h"

const FName UGunnerHealthDeltaGameplayEffect::HealthDeltaDataName(TEXT("HealthDelta"));

UGunnerHealthDeltaGameplayEffect::UGunnerHealthDeltaGameplayEffect()
{
    // 瞬时生效：修改属性后立即结算
    DurationPolicy = EGameplayEffectDurationType::Instant;

    FGameplayModifierInfo Modifier;
    Modifier.Attribute = UGunnerAttributeSet::GetHealthAttribute();
    Modifier.ModifierOp = EGameplayModOp::Additive;

    FSetByCallerFloat ByCaller;
    ByCaller.DataName = HealthDeltaDataName;
    Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(ByCaller);

    Modifiers.Add(Modifier);
}
