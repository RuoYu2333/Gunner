#include "GunnerAttributeSet.h"

#include "GameplayEffectExtension.h"

UGunnerAttributeSet::UGunnerAttributeSet()
{
    InitHealth(100.0f);
    InitMaxHealth(100.0f);
}

void UGunnerAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
    Super::PreAttributeChange(Attribute, NewValue);

    if (Attribute == GetHealthAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
    }
    else if (Attribute == GetMaxHealthAttribute())
    {
        NewValue = FMath::Max(1.0f, NewValue);
    }
}

void UGunnerAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
    Super::PostGameplayEffectExecute(Data);

    if (Data.EvaluatedData.Attribute == GetHealthAttribute())
    {
        // GE 结算后再钳一次，防止加法越过 [0, MaxHealth]
        SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
    }
}
