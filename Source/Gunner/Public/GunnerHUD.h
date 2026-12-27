#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GunnerHUD.generated.h"

class APlayerFormation;
class AGunnerSpawner;
class AGunnerGameMode;

UCLASS(Blueprintable)
class GUNNER_API AGunnerHUD : public AHUD
{
    GENERATED_BODY()

public:
    AGunnerHUD();

    virtual void Tick(float DeltaSeconds) override;
    virtual void DrawHUD() override;

protected:
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "底色"))
    FLinearColor Ink = FLinearColor(.006f, .018f, .04f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "面板"))
    FLinearColor Panel = FLinearColor(.018f, .048f, .08f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "边框"))
    FLinearColor Border = FLinearColor(.075f, .16f, .24f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "文字"))
    FLinearColor Paper = FLinearColor(.95f, .98f, 1.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "次要文字"))
    FLinearColor Muted = FLinearColor(.55f, .74f, .84f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "生命与治疗"))
    FLinearColor Mint = FLinearColor(.08f, .94f, .68f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "主按钮与奖励"))
    FLinearColor Gold = FLinearColor(1.f, .65f, .085f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "危险"))
    FLinearColor Coral = FLinearColor(1.f, .115f, .09f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "正数门"))
    FLinearColor PositiveGate = FLinearColor(.006f, .44f, 1.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|配色", meta = (DisplayName = "武器升级"))
    FLinearColor UpgradeColor = FLinearColor(.75f, .40f, 1.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "首领提前预警（秒）", ClampMin = "0"))
    float BossWarningSeconds = 3.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "低血量比例", ClampMin = "0", ClampMax = "1"))
    float LowHealthFraction = 0.3f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "显示新手引导"))
    bool bShowHints = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "选门引导结束时间", ClampMin = "0", EditCondition = "bShowHints", EditConditionHides))
    float GateHintEnd = 3.6f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "物资引导开始时间", ClampMin = "0", EditCondition = "bShowHints", EditConditionHides))
    float BarrelHintStart = 5.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "物资引导时长", ClampMin = "0", EditCondition = "bShowHints", EditConditionHides))
    float BarrelHintDuration = 2.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "受伤闪屏时长", ClampMin = "0"))
    float DamageFlashSeconds = 0.333333f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|提示", meta = (DisplayName = "受伤闪屏强度", ClampMin = "0", ClampMax = "1"))
    float DamageFlashOpacity = 0.17f;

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

    // 点击和绘制使用同一套屏幕坐标。
    FBox2D GetButtonRect(int32 ButtonIndex, int32 ButtonCount, float ViewWidth, float ViewHeight) const;
    FBox2D PauseRect(float W, float H) const;

    // 菜单/暂停界面的鼠标悬停与点击检测（含暂停键 F / Android 返回、Enter/Space、R 快捷键）
    void UpdateMenuInput();

    void DrawMenu(float W, float H, AGunnerGameMode* GM);
    void DrawStatus(float W, float H, AGunnerGameMode* GM);
    void DrawObjects(class AGunnerRoute* Road, APlayerFormation* Squad);
    void DrawWeaponDrops(AGunnerRoute* Road, APlayerFormation* Squad);
    void TextAt(const FString& Label, float X, float Y, float Size, FLinearColor Color, bool bBold = true);
    float Unit = 1.f;
    TArray<FBox2D> PickupLabels;

#if !UE_BUILD_SHIPPING
    // 仅调试：-GunnerPausePreview 下自动走一遍 暂停 -> 截屏 -> 继续
    void RunDebugPreview();
    void RunFlowTest();
    void RunGrowthTest();
#endif

    TWeakObjectPtr<APlayerFormation> CachedFormation;

    TWeakObjectPtr<AGunnerSpawner> CachedSpawner;

    TWeakObjectPtr<AGunnerGameMode> CachedGameMode;

    EMenuButton HoveredButton = EMenuButton::None;

    // 上一帧左键状态，用于点击边沿检测（只在按下的第一帧触发一次）
    bool bMouseWasDown = false;
};
