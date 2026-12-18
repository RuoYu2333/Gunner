#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Pawn.h"
#include "PlayerFormation.generated.h"

class USceneComponent;
class ASoldier;
class AGunnerZombie;
class UAbilitySystemComponent;
class UGunnerAttributeSet;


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

    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Movement")
    float DragWorldWidth = 1400.0f;

    // 生成哪种子类僵尸；留空则退化为 AGunnerZombie 基类
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Spawn")
    TSubclassOf<AGunnerZombie> ZombieClass;

    // 士兵蓝图类型
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Formation")
    TSubclassOf<ASoldier> SoldierClass;

    // 初始人数
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Formation", meta = (ClampMin = "1"))
    int32 InitialSoldierCount = 1;

    // 士兵之间的距离
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Formation")
    float SoldierSpacing = 100.0f;

    // 当前编队中的所有士兵
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Formation")
    TArray<TObjectPtr<ASoldier>> Soldiers;

public:
    // 玩家初始最大血量：BeginPlay 时写入 GAS 属性集（真正的运行时数值在 UGunnerAttributeSet 上）
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Player")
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

    // 编队蓝图上配置的僵尸类；刷怪器在未单独配置 DefaultZombieClass 时用作兼容回退
    UFUNCTION(BlueprintPure, Category = "Spawn")
    TSubclassOf<AGunnerZombie> GetZombieClass() const { return ZombieClass; }

private:
    float LastPointerX = 0.0f;

    bool bDragging = false;

    void UpdatePointerInput();

    void UpdateFormation();
};