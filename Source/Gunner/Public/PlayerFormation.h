#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "PlayerFormation.generated.h"

class USceneComponent;
class UStaticMeshComponent;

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
    // 根节点
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
    USceneComponent* SceneRoot;

    // 暂时用来显示玩家
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
    UStaticMeshComponent* PlayerMesh;

    // 当前想要移动到的 X
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
    float TargetX;

    // 道路左边界
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
    float MinX = -700.0f;

    // 道路右边界
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
    float MaxX = 700.0f;

    // 玩家跟随目标位置的平滑速度
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
    float MoveInterpSpeed = 10.0f;

    // 从屏幕拖动距离转换到世界坐标的倍率
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
    float DragWorldWidth = 1400.0f;

private:
    // 上一帧鼠标/触摸位置
    float LastPointerX = 0.0f;

    // 当前是否正在拖动
    bool bDragging = false;

    void UpdatePointerInput();
};