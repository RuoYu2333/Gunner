#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "GunnerAttributeSet.generated.h"

// GAS 推荐写法：为每个 FGameplayAttributeData 生成 GetXxxAttribute / GetXxx / SetXxx / InitXxx 辅助函数
#define GUNNER_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
    GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * 玩家编队的 GAS 属性集：血量与最大血量。
 * 数值修改由 GameplayEffect 驱动，钳制逻辑集中在 PreAttributeChange / PostGameplayEffectExecute，
 * 蓝图可以基于本属性集创建新的 GameplayEffect（治疗、护盾、增伤等）扩展玩法。
 */
UCLASS()
class GUNNER_API UGunnerAttributeSet : public UAttributeSet
{
    GENERATED_BODY()

public:
    UGunnerAttributeSet();

    UPROPERTY(BlueprintReadOnly, Category = "Attributes")
    FGameplayAttributeData Health;
    GUNNER_ATTRIBUTE_ACCESSORS(UGunnerAttributeSet, Health);

    UPROPERTY(BlueprintReadOnly, Category = "Attributes")
    FGameplayAttributeData MaxHealth;
    GUNNER_ATTRIBUTE_ACCESSORS(UGunnerAttributeSet, MaxHealth);

    virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
    virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
};
