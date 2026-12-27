#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Pawn.h"
#include "GunnerWeapon.h"
#include "PlayerFormation.generated.h"

class USceneComponent;
class ASoldier;
class AGunnerZombie;
class UAbilitySystemComponent;
class UGunnerAttributeSet;
class UGunnerTracerComponent;
struct FOnAttributeChangeData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGunnerWeaponTypeChanged, EGunnerWeapon, NewWeapon);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGunnerSquadChanged, int32, PreviousSize, int32, CurrentSize);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGunnerWeaponChanged, int32, PowerLevel, int32, RapidLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGunnerHealthChanged, float, PreviousHealth, float, CurrentHealth);

UCLASS()
class GUNNER_API APlayerFormation : public APawn, public IAbilitySystemInterface
{
    GENERATED_BODY()

public:
    APlayerFormation();

protected:
    virtual void PostInitializeComponents() override;

    virtual void BeginPlay() override;

public:
    virtual void Tick(float DeltaTime) override;

protected:
    // GAS：能力系统组件与玩家属性集（血量/最大血量）
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities")
    TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities")
    TObjectPtr<UGunnerAttributeSet> AttributeSet;

    // 根组件
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Player")
    USceneComponent* SceneRoot;

    // 移动参数
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Movement")
    float TargetX = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement")
    float MinX = -700.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement")
    float MaxX = 700.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement")
    float MoveInterpSpeed = 10.0f;

    // 灵敏度，1400 对应鼠标或触点的实际位移，旧关卡的负数也取绝对值。
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement", meta = (DisplayName = "拖拽灵敏度（1400 为原速）"))
    float DragWorldWidth = 1400.0f;

    // 生成哪种子类僵尸；留空则退化为 AGunnerZombie 基类
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Spawn")
    TSubclassOf<AGunnerZombie> ZombieClass;

    // 士兵蓝图类型
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Formation")
    TSubclassOf<ASoldier> SoldierClass;

    // 无尽防线的初始人数。公路突围使用单独的 RouteInitialCount。
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Formation", meta = (DisplayName = "无尽初始人数", ClampMin = "1", ClampMax = "100"))
    int32 InitialSoldierCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (DisplayName = "无尽人数上限", ClampMin = "1", ClampMax = "100"))
    int32 EndlessSquadLimit = 20;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (DisplayName = "无尽每排人数", ClampMin = "1", ClampMax = "12"))
    int32 EndlessColumns = 5;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (DisplayName = "无尽前后间距", ClampMin = "1"))
    float EndlessRowSpacing = 88.f;

    // 无尽防线的士兵间距
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Formation", meta = (DisplayName = "无尽士兵间距", ClampMin = "1"))
    float SoldierSpacing = 100.0f;

    // 当前编队中的所有士兵
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Formation")
    TArray<TObjectPtr<ASoldier>> Soldiers;

public:
    // 玩家初始最大血量：BeginPlay 时写入 GAS 属性集（真正的运行时数值在 UGunnerAttributeSet 上）
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Player", meta = (ClampMin = "1"))
    float MaxHealth = 100.0f;

    UFUNCTION(BlueprintCallable, Category = "Player")
    void ReceiveDamage(float Amount);

    // 回血：走 GAS GameplayEffect（正值），由属性集钳制到 MaxHealth
    UFUNCTION(BlueprintCallable, Category = "Player")
    void Heal(float Amount);

    // 对血量施加带符号增量（负值扣血、正值回血），蓝图可用来做陷阱、持续伤害等扩展
    UFUNCTION(BlueprintCallable, Category = "Player|GAS")
    void ApplyHealthDelta(float Delta);

    UFUNCTION(BlueprintPure, Category = "Player")
    bool IsDefeated() const;

    UFUNCTION(BlueprintPure, Category = "Player")
    float GetHealth() const;

    UFUNCTION(BlueprintPure, Category = "Player")
    float GetMaxHealth() const;

    // IAbilitySystemInterface：蓝图/技能系统通过它获取 ASC 并施加 GameplayEffect
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

    // 验证用无敌开关：命令行 -GunnerInvincible 时开启，受击只记日志不扣血
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Player")
    bool bInvincible = false;

    UFUNCTION(BlueprintCallable, Category = "Formation")
    void AddSoldier();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|编队", meta = (DisplayName = "突围初始人数", ClampMin = "1", ClampMax = "100"))
    int32 RouteInitialCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|编队", meta = (DisplayName = "突围人数上限", ClampMin = "1", ClampMax = "100"))
    int32 SquadLimit = 20;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|编队", meta = (DisplayName = "突围每排人数", ClampMin = "1", ClampMax = "12"))
    int32 Columns = 5;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|编队", meta = (DisplayName = "突围左右间距", ClampMin = "1"))
    float RouteSpacing = 82.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|编队", meta = (DisplayName = "突围前后间距", ClampMin = "1"))
    float RouteRowSpacing = 88.f;

    // 设为 0 只扣血。始终保留最后一名队员。
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|编队", meta = (DisplayName = "突围受击减员数", ClampMin = "0", ClampMax = "100"))
    int32 CasualtiesPerHit = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|移动", meta = (DisplayName = "键盘移动速度", ClampMin = "0"))
    float KeyboardSpeed = 1220.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|移动", meta = (DisplayName = "可移动路面半宽", ClampMin = "1"))
    float RoadHalfWidth = 584.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gunner|移动", meta = (DisplayName = "单兵判定半宽", ClampMin = "0"))
    float SoldierHalfWidth = 35.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|强化", meta = (DisplayName = "初始威力强化次数", ClampMin = "0", ClampMax = "999"))
    int32 InitialPower = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|强化", meta = (DisplayName = "初始射速强化次数", ClampMin = "0", ClampMax = "999"))
    int32 InitialRapid = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|强化", meta = (DisplayName = "每级额外伤害倍率", ClampMin = "0"))
    float PowerPerLevel = 0.55f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|强化", meta = (DisplayName = "每级额外射速倍率", ClampMin = "0"))
    float RatePerLevel = 0.45f;

    UPROPERTY(BlueprintAssignable, Category = "Formation|Events")
    FGunnerSquadChanged OnSquadChanged;

    UPROPERTY(BlueprintAssignable, Category = "Formation|Events")
    FGunnerWeaponChanged OnWeaponLevelsChanged;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gunner|强化", meta = (DisplayName = "开局武器类型"))
    EGunnerWeapon InitialWeapon = EGunnerWeapon::Rifle;

    UPROPERTY(BlueprintAssignable, Category = "Formation|Events")
    FGunnerWeaponTypeChanged OnWeaponTypeChanged;

    UFUNCTION(BlueprintPure, Category = "Formation|Weapon")
    EGunnerWeapon GetWeaponType() const { return WeaponType; }

    UFUNCTION(BlueprintPure, Category = "Formation|Weapon")
    int32 GetWeaponLevel() const { return GunnerWeapon::Level(WeaponType); }

    UFUNCTION(BlueprintCallable, Category = "Formation|Weapon")
    void SetWeaponType(EGunnerWeapon NewWeapon);

    UFUNCTION(BlueprintCallable, Category = "Formation|Weapon")
    bool AdvanceWeapon();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Formation|Weapon")
    TObjectPtr<UGunnerTracerComponent> Tracers;

    UPROPERTY(BlueprintAssignable, Category = "Formation|Events")
    FGunnerHealthChanged OnHealthChanged;

    void BeginRoute();
    void CancelDrag() { bDragging = false; }
    UFUNCTION(BlueprintCallable, Category = "Formation")
    void SetSquadSize(int32 NewSize);

    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetSquadLimit() const { return FMath::Clamp(bOnRoute ? SquadLimit : EndlessSquadLimit, 1, 100); }

    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetEndlessInitialCount() const { return FMath::Clamp(InitialSoldierCount, 1, FMath::Clamp(EndlessSquadLimit, 1, 100)); }

    float EstimateGateHitsPerSecond(float HalfWidth, float Distance) const;

    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetRouteInitialCount() const { return FMath::Clamp(RouteInitialCount, 1, FMath::Clamp(SquadLimit, 1, 100)); }

    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetSquadSize() const { return Soldiers.Num(); }
    UFUNCTION(BlueprintPure, Category = "Formation")
    float GetFrontHalfWidth() const;
    UFUNCTION(BlueprintCallable, Category = "Formation|Weapon")
    void UpgradeWeapon(bool bRapid);

    UFUNCTION(BlueprintCallable, Category = "Formation|Weapon")
    void SetWeaponLevels(int32 NewPower, int32 NewRapid);

    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetPower() const { return Power; }
    UFUNCTION(BlueprintPure, Category = "Formation")
    int32 GetRapid() const { return Rapid; }
    UFUNCTION(BlueprintPure, Category = "Formation")
    float GetDamageScale() const { return 1.0f + Power * PowerPerLevel; }
    UFUNCTION(BlueprintPure, Category = "Formation")
    float GetRateScale() const { return 1.0f + Rapid * RatePerLevel; }
    UFUNCTION(BlueprintPure, Category = "Formation")
    bool IsOnRoute() const { return bOnRoute; }
    UFUNCTION(BlueprintPure, Category = "Formation")
    float GetLastDamageTime() const { return LastDamageTime; }

    // 编队蓝图上配置的僵尸类；刷怪器在未单独配置 DefaultZombieClass 时用作兼容回退
    UFUNCTION(BlueprintPure, Category = "Spawn")
    TSubclassOf<AGunnerZombie> GetZombieClass() const { return ZombieClass; }

private:
    EGunnerWeapon WeaponType = EGunnerWeapon::Rifle;
    bool bOnRoute = false;
    int32 Power = 0;
    int32 Rapid = 0;
    float LastDamageTime = -10.0f;
    float ClampToRoad(float X) const;
    float LastPointerX = 0.0f;

    bool bDragging = false;

    void UpdatePointerInput();

    void SpawnSoldier();
    int32 GetColumnCount() const { return FMath::Max(1, bOnRoute ? Columns : EndlessColumns); }
    void UpdateFormation();
    void HandleHealthChanged(const FOnAttributeChangeData& Change);
};
