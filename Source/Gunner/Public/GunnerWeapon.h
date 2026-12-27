#pragma once

#include "CoreMinimal.h"
#include "GunnerWeapon.generated.h"

// 等级顺序与枚举一致，1 级是原有的自动步枪。
UENUM(BlueprintType)
enum class EGunnerWeapon : uint8
{
    Rifle UMETA(DisplayName = "步枪"),
    Shotgun UMETA(DisplayName = "散弹枪"),
    Flamethrower UMETA(DisplayName = "喷火器"),
    Laser UMETA(DisplayName = "激光枪"),
    Cannon UMETA(DisplayName = "激光炮")
};

namespace GunnerWeapon
{
    inline int32 Level(EGunnerWeapon Type) { return int32(Type) + 1; }

    inline EGunnerWeapon Next(EGunnerWeapon Type)
    {
        return Type < EGunnerWeapon::Cannon ? EGunnerWeapon(int32(Type) + 1) : EGunnerWeapon::Cannon;
    }

    inline const TCHAR* Name(EGunnerWeapon Type)
    {
        switch (Type)
        {
        case EGunnerWeapon::Shotgun: return TEXT("散弹枪");
        case EGunnerWeapon::Flamethrower: return TEXT("喷火器");
        case EGunnerWeapon::Laser: return TEXT("激光枪");
        case EGunnerWeapon::Cannon: return TEXT("激光炮");
        default: return TEXT("步枪");
        }
    }

    inline float SpreadAngle(int32 Index, int32 Total, float HalfAngle)
    {
        return Total > 1 ? (2.f * Index / (Total - 1) - 1.f) * HalfAngle : 0.f;
    }
}

/** 伤害相对 BP_Projectile 的 Damage，间隔相对 WeaponComponent 的 FireInterval。 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerBeam
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (DisplayName = "单次伤害倍率", ClampMin = "0"))
    float DamageScale = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (DisplayName = "开火间隔倍率", ClampMin = "0.01"))
    float IntervalScale = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (DisplayName = "射程（厘米）", ClampMin = "1"))
    float Range = 3200.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (DisplayName = "攻击半宽（喷火为末端半宽）", ClampMin = "1"))
    float Radius = 25.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (DisplayName = "弹道发光颜色"))
    FLinearColor Color = FLinearColor::White;

    float WidthAt(float Distance, bool bCone) const
    {
        return bCone ? Radius * FMath::Clamp(Distance / FMath::Max(1.f, Range), 0.f, 1.f) : Radius;
    }
};
