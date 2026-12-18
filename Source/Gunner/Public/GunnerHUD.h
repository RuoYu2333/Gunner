#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GunnerHUD.generated.h"

class APlayerFormation;
class AGunnerSpawner;
class AGunnerGameMode;

UCLASS()
class GUNNER_API AGunnerHUD : public AHUD
{
    GENERATED_BODY()

public:
    AGunnerHUD();

    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;

private:
    // 按钮标识：与 GetButtonRect 的 Index 对应（Primary=0, Secondary=1, Tertiary=2）
    enum class EMenuButton : uint8
    {
        None,
        Primary,
        Secondary,
        Tertiary,
    };

    // 缓存编队引用，避免每帧遍历关卡
    APlayerFormation* ResolvePlayerFormation();

    // 缓存刷怪器引用（可能由 GameMode 在 BeginPlay 里才生成，所以允许为空）
    AGunnerSpawner* ResolveSpawner();

    AGunnerGameMode* ResolveGameMode();

    // 统一的按钮布局：主菜单/结算 2 个按钮，暂停界面 3 个按钮
    FBox2D GetButtonRect(int32 ButtonIndex, int32 ButtonCount, float ViewWidth, float ViewHeight) const;

    // 菜单/暂停界面的鼠标悬停与点击检测（含暂停键 F / Android 返回、Enter/Space、R 快捷键）
    void UpdateMenuInput();

    void DrawMainMenu(float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode);
    void DrawPauseMenu(float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode);
    void DrawGameOver(float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode);
    void DrawPlayingHud(float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode);
    void DrawButton(const FBox2D& Rect, const FString& Label, bool bHovered, UFont* Font, float FontScale);

#if !UE_BUILD_SHIPPING
    // 仅调试：-GunnerPausePreview 下自动走一遍 暂停 -> 截屏 -> 继续
    void RunDebugPreview();
#endif

    TWeakObjectPtr<APlayerFormation> CachedFormation;

    TWeakObjectPtr<AGunnerSpawner> CachedSpawner;

    TWeakObjectPtr<AGunnerGameMode> CachedGameMode;

    EMenuButton HoveredButton = EMenuButton::None;

    // 上一帧左键状态，用于点击边沿检测（只在按下的第一帧触发一次）
    bool bMouseWasDown = false;
};
