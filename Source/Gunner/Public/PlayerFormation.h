#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "PlayerFormation.generated.h"

class USceneComponent;
class ASoldier;
class AGunnerZombie;


UCLASS()
class GUNNER_API APlayerFormation : public APawn
{
    GENERATED_BODY()

public:
    APlayerFormation();

protected:
    virtual void BeginPlay() override;

public:
    virtual void Tick(float DeltaTime) override;

protected:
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
    // 玩家血量
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
        Category = "Player")
    float MaxHealth = 100.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly,
        Category = "Player")
    float Health = 100.0f;

    UFUNCTION(BlueprintCallable, Category = "Player")
    void ReceiveDamage(float Amount);

    UFUNCTION(BlueprintPure, Category = "Player")
    bool IsDefeated() const;

    float GetHealth() const { return Health; }

    float GetMaxHealth() const { return MaxHealth; }

    // 验证用无敌开关：命令行 -GunnerInvincible 时开启，受击只记日志不扣血
    UPROPERTY(EditAnywhere, BlueprintReadWrite,
        Category = "Player")
    bool bInvincible = false;

    UFUNCTION(BlueprintCallable, Category = "Formation")
    void AddSoldier();

private:
    float LastPointerX = 0.0f;

    bool bDragging = false;

    void UpdatePointerInput();

    void UpdateFormation();
};