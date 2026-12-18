#include "GunnerHUD.h"

#include "GunnerGameMode.h"
#include "GunnerSpawner.h"
#include "PlayerFormation.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

AGunnerHUD::AGunnerHUD()
{
    PrimaryActorTick.bCanEverTick = true;

    // 暂停界面依赖 HUD 在游戏暂停期间继续 Tick 来轮询鼠标/键盘并绘制
    PrimaryActorTick.bTickEvenWhenPaused = true;
}

APlayerFormation* AGunnerHUD::ResolvePlayerFormation()
{
    APlayerFormation* Formation = CachedFormation.Get();
    if (IsValid(Formation))
    {
        return Formation;
    }

    Formation = Cast<APlayerFormation>(
        UGameplayStatics::GetActorOfClass(this, APlayerFormation::StaticClass()));
    CachedFormation = Formation;

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] HUD bound to %s Health=%.0f"),
        Formation ? *Formation->GetName() : TEXT("null"),
        Formation ? Formation->GetHealth() : -1.0f);

    return Formation;
}

AGunnerSpawner* AGunnerHUD::ResolveSpawner()
{
    AGunnerSpawner* Spawner = CachedSpawner.Get();
    if (IsValid(Spawner))
    {
        return Spawner;
    }

    Spawner = Cast<AGunnerSpawner>(
        UGameplayStatics::GetActorOfClass(this, AGunnerSpawner::StaticClass()));
    CachedSpawner = Spawner;
    return Spawner;
}

AGunnerGameMode* AGunnerHUD::ResolveGameMode()
{
    AGunnerGameMode* GameMode = CachedGameMode.Get();
    if (IsValid(GameMode))
    {
        return GameMode;
    }

    GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AGunnerGameMode>() : nullptr;
    CachedGameMode = GameMode;
    return GameMode;
}

FBox2D AGunnerHUD::GetButtonRect(
    int32 ButtonIndex, int32 ButtonCount, float ViewWidth, float ViewHeight) const
{
    const float ButtonWidth = 320.0f;
    const float ButtonHeight = 64.0f;
    const float Spacing = 18.0f;

    // 按钮组整体垂直居中在屏幕 62% 处：上方留给标题/分数
    const int32 SafeCount = FMath::Max(1, ButtonCount);
    const float BlockHeight = SafeCount * ButtonHeight + (SafeCount - 1) * Spacing;
    const float StartY = ViewHeight * 0.62f - BlockHeight * 0.5f;

    const float Top = StartY + ButtonIndex * (ButtonHeight + Spacing);
    const float Left = ViewWidth * 0.5f - ButtonWidth * 0.5f;

    return FBox2D(FVector2D(Left, Top), FVector2D(Left + ButtonWidth, Top + ButtonHeight));
}

void AGunnerHUD::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    UpdateMenuInput();

#if !UE_BUILD_SHIPPING
    RunDebugPreview();
#endif
}

void AGunnerHUD::UpdateMenuInput()
{
    AGunnerGameMode* GameMode = ResolveGameMode();
    APlayerController* PC = GetOwningPlayerController();
    if (!GameMode || !PC)
    {
        return;
    }

    const EGunnerGamePhase Phase = GameMode->GetGamePhase();

    // 暂停切换键：PC 上是 F 键，Android 上是系统返回键（AKEYCODE_BACK 在输入层映射为 EKeys::Android_Back）
#if PLATFORM_ANDROID
    const bool bPauseTogglePressed = PC->WasInputKeyJustPressed(EKeys::Android_Back);
#else
    const bool bPauseTogglePressed = PC->WasInputKeyJustPressed(EKeys::F);
#endif

    // 战斗中按暂停键进入暂停，暂停中再按一次继续
    if (bPauseTogglePressed)
    {
        if (Phase == EGunnerGamePhase::Playing)
        {
            // 同步左键状态：按住鼠标/手指拖拽时按暂停键，不能被当成一次菜单点击
            bMouseWasDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
            GameMode->PauseGame();
            return;
        }
        if (Phase == EGunnerGamePhase::Paused)
        {
            bMouseWasDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
            GameMode->ResumeGame();
            return;
        }
    }

    // 战斗阶段没有菜单按钮，同时复位按键状态，避免点击「开始」的那一下穿透到下一阶段
    if (Phase == EGunnerGamePhase::Playing)
    {
        HoveredButton = EMenuButton::None;
        bMouseWasDown = false;
        return;
    }

    const int32 ButtonCount = Phase == EGunnerGamePhase::Paused ? 3 : 2;

    int32 ViewWidth = 0;
    int32 ViewHeight = 0;
    PC->GetViewportSize(ViewWidth, ViewHeight);

    float MouseX = 0.0f;
    float MouseY = 0.0f;
    const bool bHasMouse = PC->GetMousePosition(MouseX, MouseY);

    const bool bMouseDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
    const bool bClicked = bMouseDown && !bMouseWasDown;
    bMouseWasDown = bMouseDown;

    // 命中测试：鼠标当前悬停在哪个按钮上
    EMenuButton NewHovered = EMenuButton::None;
    if (bHasMouse && ViewWidth > 0 && ViewHeight > 0)
    {
        const FVector2D MousePosition(MouseX, MouseY);
        for (int32 Index = 0; Index < ButtonCount; ++Index)
        {
            if (GetButtonRect(Index, ButtonCount, ViewWidth, ViewHeight).IsInside(MousePosition))
            {
                NewHovered = static_cast<EMenuButton>(Index + 1);
                break;
            }
        }
    }
    HoveredButton = NewHovered;

    bool bActivatePrimary = false;
    bool bActivateSecondary = false;
    bool bActivateTertiary = false;

    if (bClicked)
    {
        switch (HoveredButton)
        {
        case EMenuButton::Primary:   bActivatePrimary = true;   break;
        case EMenuButton::Secondary: bActivateSecondary = true; break;
        case EMenuButton::Tertiary:  bActivateTertiary = true;  break;
        default: break;
        }
    }

    // 键盘快捷键：Enter / Space 触发主按钮；R 重开；暂停键（PC: F / Android: 返回）已在上面处理
    if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar))
    {
        bActivatePrimary = true;
    }
    if (PC->WasInputKeyJustPressed(EKeys::R))
    {
        if (Phase == EGunnerGamePhase::GameOver)
        {
            bActivatePrimary = true;
        }
        else if (Phase == EGunnerGamePhase::Paused)
        {
            bActivateSecondary = true;
        }
    }

    if (bActivatePrimary)
    {
        if (Phase == EGunnerGamePhase::MainMenu)
        {
            GameMode->StartGame();
        }
        else if (Phase == EGunnerGamePhase::GameOver)
        {
            GameMode->RestartGame();
        }
        else if (Phase == EGunnerGamePhase::Paused)
        {
            GameMode->ResumeGame();
        }
    }
    else if (bActivateSecondary)
    {
        if (Phase == EGunnerGamePhase::Paused)
        {
            GameMode->RestartGame();
        }
        else if (Phase == EGunnerGamePhase::GameOver)
        {
            // 结算界面的退出返回开始菜单，不直接关程序
            GameMode->ReturnToMainMenu();
        }
        else
        {
            // 开始界面的退出才真正退出程序
            GameMode->QuitGame();
        }
    }
    else if (bActivateTertiary && Phase == EGunnerGamePhase::Paused)
    {
        GameMode->ReturnToMainMenu();
    }
}

void AGunnerHUD::DrawHUD()
{
    Super::DrawHUD();

    if (!Canvas)
    {
        return;
    }

    AGunnerGameMode* GameMode = ResolveGameMode();
    UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
    const float ViewWidth = static_cast<float>(Canvas->SizeX);
    const float ViewHeight = static_cast<float>(Canvas->SizeY);

    if (GameMode && GameMode->GetGamePhase() == EGunnerGamePhase::MainMenu)
    {
        DrawMainMenu(ViewWidth, ViewHeight, Font, GameMode);
        return;
    }

    if (GameMode && GameMode->GetGamePhase() == EGunnerGamePhase::GameOver)
    {
        DrawGameOver(ViewWidth, ViewHeight, Font, GameMode);
        return;
    }

    if (GameMode && GameMode->GetGamePhase() == EGunnerGamePhase::Paused)
    {
        // 暂停时保留战斗 HUD 作为背景，再叠暂停遮罩与按钮
        DrawPlayingHud(ViewWidth, ViewHeight, Font, GameMode);
        DrawPauseMenu(ViewWidth, ViewHeight, Font, GameMode);
        return;
    }

    DrawPlayingHud(ViewWidth, ViewHeight, Font, GameMode);
}

void AGunnerHUD::DrawMainMenu(
    float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode)
{
    // 半透明遮罩，透出后面的场景
    DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f), 0.0f, 0.0f, ViewWidth, ViewHeight);

    const float CenterX = ViewWidth * 0.5f;

    if (Font)
    {
        float TextWidth = 0.0f;
        float TextHeight = 0.0f;

        const FString Title(TEXT("GUNNER"));
        GetTextSize(Title, TextWidth, TextHeight, Font, 3.4f);
        DrawText(Title, FLinearColor(0.95f, 0.82f, 0.25f, 1.0f),
            CenterX - TextWidth * 0.5f, ViewHeight * 0.20f, Font, 3.4f);

        const FString Subtitle(TEXT("DRAG TO DODGE  -  AUTO FIRE"));
        GetTextSize(Subtitle, TextWidth, TextHeight, Font, 1.0f);
        DrawText(Subtitle, FLinearColor(0.85f, 0.85f, 0.85f, 1.0f),
            CenterX - TextWidth * 0.5f, ViewHeight * 0.20f + 82.0f, Font, 1.0f);
    }

    DrawButton(GetButtonRect(0, 2, ViewWidth, ViewHeight), TEXT("START"),
        HoveredButton == EMenuButton::Primary, Font, 1.4f);
    DrawButton(GetButtonRect(1, 2, ViewWidth, ViewHeight), TEXT("QUIT"),
        HoveredButton == EMenuButton::Secondary, Font, 1.4f);
}

void AGunnerHUD::DrawPauseMenu(
    float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode)
{
    DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.65f), 0.0f, 0.0f, ViewWidth, ViewHeight);

    const float CenterX = ViewWidth * 0.5f;

    if (Font)
    {
        float TextWidth = 0.0f;
        float TextHeight = 0.0f;

        const FString Title(TEXT("PAUSED"));
        GetTextSize(Title, TextWidth, TextHeight, Font, 3.0f);
        DrawText(Title, FLinearColor(0.95f, 0.82f, 0.25f, 1.0f),
            CenterX - TextWidth * 0.5f, ViewHeight * 0.20f, Font, 3.0f);

        // 与暂停切换键保持一致的提示文案
#if PLATFORM_ANDROID
        const FString Hint(TEXT("BACK TO RESUME"));
#else
        const FString Hint(TEXT("F TO RESUME"));
#endif
        GetTextSize(Hint, TextWidth, TextHeight, Font, 0.95f);
        DrawText(Hint, FLinearColor(0.85f, 0.85f, 0.85f, 0.9f),
            CenterX - TextWidth * 0.5f, ViewHeight * 0.20f + 76.0f, Font, 0.95f);
    }

    DrawButton(GetButtonRect(0, 3, ViewWidth, ViewHeight), TEXT("RESUME"),
        HoveredButton == EMenuButton::Primary, Font, 1.4f);
    DrawButton(GetButtonRect(1, 3, ViewWidth, ViewHeight), TEXT("RESTART"),
        HoveredButton == EMenuButton::Secondary, Font, 1.4f);
    DrawButton(GetButtonRect(2, 3, ViewWidth, ViewHeight), TEXT("QUIT TO MENU"),
        HoveredButton == EMenuButton::Tertiary, Font, 1.2f);
}

void AGunnerHUD::DrawGameOver(
    float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode)
{
    DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.75f), 0.0f, 0.0f, ViewWidth, ViewHeight);

    const float CenterX = ViewWidth * 0.5f;
    const int32 Score = GameMode ? GameMode->GetScore() : 0;

    if (Font)
    {
        float TextWidth = 0.0f;
        float TextHeight = 0.0f;

        const FString Title(TEXT("GAME OVER"));
        GetTextSize(Title, TextWidth, TextHeight, Font, 3.0f);
        DrawText(Title, FLinearColor(0.95f, 0.25f, 0.2f, 1.0f),
            CenterX - TextWidth * 0.5f, ViewHeight * 0.18f, Font, 3.0f);

        const FString ScoreText = FString::Printf(TEXT("SCORE  %d"), Score);
        GetTextSize(ScoreText, TextWidth, TextHeight, Font, 1.9f);
        DrawText(ScoreText, FLinearColor(1.0f, 0.85f, 0.3f, 1.0f),
            CenterX - TextWidth * 0.5f, ViewHeight * 0.18f + 100.0f, Font, 1.9f);
    }

    DrawButton(GetButtonRect(0, 2, ViewWidth, ViewHeight), TEXT("RESTART"),
        HoveredButton == EMenuButton::Primary, Font, 1.4f);
    DrawButton(GetButtonRect(1, 2, ViewWidth, ViewHeight), TEXT("QUIT TO MENU"),
        HoveredButton == EMenuButton::Secondary, Font, 1.2f);
}

void AGunnerHUD::DrawPlayingHud(
    float ViewWidth, float ViewHeight, UFont* Font, AGunnerGameMode* GameMode)
{
    APlayerFormation* Formation = ResolvePlayerFormation();
    if (!Formation)
    {
        return;
    }

    const float MaxHealth = FMath::Max(1.0f, Formation->GetMaxHealth());
    const float HealthRatio = FMath::Clamp(Formation->GetHealth() / MaxHealth, 0.0f, 1.0f);

    const float BarWidth = 320.0f;
    const float BarHeight = 18.0f;
    const float BarX = ViewWidth * 0.5f - BarWidth * 0.5f;
    const float BarY = 40.0f;

    // 背景槽
    DrawRect(FLinearColor(0.05f, 0.05f, 0.05f, 0.75f),
        BarX - 2.0f, BarY - 2.0f, BarWidth + 4.0f, BarHeight + 4.0f);

    // 当前血量
    DrawRect(FLinearColor(0.85f, 0.15f, 0.12f, 0.95f),
        BarX, BarY, BarWidth * HealthRatio, BarHeight);

    if (Font)
    {
        const FString HealthText = FString::Printf(
            TEXT("HP  %.0f / %.0f"),
            Formation->GetHealth(),
            MaxHealth);

        DrawText(HealthText, FLinearColor::White,
            BarX, BarY + BarHeight + 8.0f, Font, 1.1f);

        // 当前得分（右上角）
        if (GameMode)
        {
            const FString ScoreText = FString::Printf(TEXT("SCORE  %d"), GameMode->GetScore());
            float TextWidth = 0.0f;
            float TextHeight = 0.0f;
            GetTextSize(ScoreText, TextWidth, TextHeight, Font, 1.1f);
            DrawText(ScoreText, FLinearColor(1.0f, 0.85f, 0.3f, 1.0f),
                ViewWidth - TextWidth - 24.0f, 24.0f, Font, 1.1f);
        }
    }

    // 波次与存活僵尸数（左上角）
    if (AGunnerSpawner* Spawner = ResolveSpawner())
    {
        const int32 WaveCount = Spawner->GetWaveCount();
        if (WaveCount > 0 && Font)
        {
            FString WaveText;
            if (Spawner->IsSpawning())
            {
                WaveText = FString::Printf(
                    TEXT("WAVE %d / %d    ALIVE %d"),
                    Spawner->GetCurrentWaveIndex() + 1,
                    WaveCount,
                    Spawner->GetAliveZombieCount());
            }
            else if (Spawner->GetCurrentWaveIndex() >= 0)
            {
                WaveText = TEXT("ALL WAVES CLEARED");
            }

            if (!WaveText.IsEmpty())
            {
                DrawText(WaveText, FLinearColor::White, 24.0f, 24.0f, Font, 1.1f);
            }
        }
    }
}

void AGunnerHUD::DrawButton(
    const FBox2D& Rect, const FString& Label, bool bHovered, UFont* Font, float FontScale)
{
    const FVector2D Min = Rect.Min;
    const FVector2D Max = Rect.Max;

    const FLinearColor BorderColor = bHovered
        ? FLinearColor(1.0f, 0.82f, 0.25f, 1.0f)
        : FLinearColor(0.55f, 0.55f, 0.6f, 0.9f);
    const FLinearColor FillColor = bHovered
        ? FLinearColor(0.28f, 0.14f, 0.08f, 0.95f)
        : FLinearColor(0.08f, 0.08f, 0.1f, 0.9f);

    // 2px 描边 + 内部填充
    DrawRect(BorderColor, Min.X, Min.Y, Max.X - Min.X, Max.Y - Min.Y);
    DrawRect(FillColor, Min.X + 2.0f, Min.Y + 2.0f,
        Max.X - Min.X - 4.0f, Max.Y - Min.Y - 4.0f);

    if (!Font)
    {
        return;
    }

    float TextWidth = 0.0f;
    float TextHeight = 0.0f;
    GetTextSize(Label, TextWidth, TextHeight, Font, FontScale);

    const FLinearColor TextColor = bHovered
        ? FLinearColor(1.0f, 0.95f, 0.8f, 1.0f)
        : FLinearColor::White;

    DrawText(Label, TextColor,
        (Min.X + Max.X - TextWidth) * 0.5f,
        (Min.Y + Max.Y - TextHeight) * 0.5f,
        Font, FontScale);
}

#if !UE_BUILD_SHIPPING
void AGunnerHUD::RunDebugPreview()
{
    // 用真实时间而不是 DeltaSeconds：暂停期间 HUD 仍在 Tick，但世界 DeltaSeconds 可能为 0。
    // 进度放在静态变量里，重载关卡后新 HUD 实例能接着走完截图流程。
    static double PreviewStart = 0.0;
    static int32 PreviewStep = 0;
    static bool bFinished = false;
    static double WaveShotNextTime = 0.0;

    const bool bPausePreview = FParse::Param(FCommandLine::Get(), TEXT("GunnerPausePreview"));
    const bool bUiShot = FParse::Param(FCommandLine::Get(), TEXT("GunnerUiShot"));
    const bool bWaveShot = FParse::Param(FCommandLine::Get(), TEXT("GunnerWaveShot"));

    if ((!bPausePreview && !bUiShot && !bWaveShot) || bFinished)
    {
        return;
    }

    AGunnerGameMode* GameMode = ResolveGameMode();
    if (!GameMode)
    {
        return;
    }

    const double Now = FPlatformTime::Seconds();
    if (PreviewStart <= 0.0)
    {
        PreviewStart = Now;
        return;
    }

    const double Elapsed = Now - PreviewStart;

    // -GunnerWaveShot：配合 -GunnerInvincible 长时间挂机，每 3 秒截一张图，用于核对各僵尸类型的模型/体型/减速
    if (bWaveShot)
    {
        if (WaveShotNextTime <= 0.0)
        {
            WaveShotNextTime = 2.0;
        }
        if (Elapsed >= WaveShotNextTime && PreviewStep < 60)
        {
            FScreenshotRequest::RequestScreenshot(
                FString::Printf(TEXT("Gunner_wave_%02d"), PreviewStep), true, true);
            ++PreviewStep;
            WaveShotNextTime = Elapsed + 3.0;
        }
        return;
    }

    // -GunnerUiShot：不改相机，对比「主菜单 -> 点击开始 -> 战斗 -> quit 回主菜单」四张图
    if (bUiShot)
    {
        if (PreviewStep == 0 && Elapsed >= 2.0)
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Gunner_ui_menu"), true, true);
            PreviewStep = 1;
        }
        else if (PreviewStep == 1 && Elapsed >= 2.6)
        {
            if (GameMode->GetGamePhase() == EGunnerGamePhase::MainMenu)
            {
                GameMode->StartGame();
            }
            PreviewStep = 2;
        }
        else if (PreviewStep == 2 && Elapsed >= 5.0)
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Gunner_ui_play"), true, true);
            PreviewStep = 3;
        }
        else if (PreviewStep == 3 && Elapsed >= 5.6)
        {
            // 走一遍「quit 返回主菜单」的重载路径（与按钮调用同一个函数）
            GameMode->ReturnToMainMenu();
            PreviewStep = 4;
        }
        else if (PreviewStep == 4 && Elapsed >= 8.5)
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Gunner_ui_back"), true, true);
            PreviewStep = 5;
            bFinished = true;
            if (!GIsEditor)
            {
                FTimerHandle QuitTimer;
                GetWorldTimerManager().SetTimer(QuitTimer, []()
                {
                    FPlatformMisc::RequestExit(false);
                }, 1.0f, false);
            }
        }
        return;
    }

    if (PreviewStep == 0 && Elapsed >= 3.0)
    {
        if (GameMode->GetGamePhase() == EGunnerGamePhase::Playing)
        {
            GameMode->PauseGame();
            PreviewStep = 1;
        }
    }
    else if (PreviewStep == 1 && Elapsed >= 4.0)
    {
        FScreenshotRequest::RequestScreenshot(TEXT("Gunner_pause"), true, true);
        PreviewStep = 2;
    }
    else if (PreviewStep == 2 && Elapsed >= 5.5)
    {
        GameMode->ResumeGame();
        PreviewStep = 3;
        bFinished = true;
    }
}
#endif
