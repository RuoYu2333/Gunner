#include "GunnerHUD.h"

#include "GunnerGameMode.h"
#include "GunnerRoute.h"
#include "GunnerZombie.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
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

namespace
{
    float HudScale(float W, float H)
    {
        return FMath::Min(W/480.f, H/820.f);
    }
}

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

FBox2D AGunnerHUD::GetButtonRect(int32 Index, int32 Count, float W, float H) const
{
    const float S = HudScale(W, H);
    const FVector2D Size(308.f * S, 55.f * S);
    const FVector2D TopLeft(W * .5f - Size.X * .5f,
        H * .62f + (Index - (Count - 1) * .5f) * 68.f * S - Size.Y * .5f);
    return FBox2D(TopLeft, TopLeft + Size);
}

FBox2D AGunnerHUD::PauseRect(float W, float H) const
{
    const float S = HudScale(W, H);
    const FVector2D TopLeft(W * .5f + 178.f * S, 14.f * S);
    return FBox2D(TopLeft, TopLeft + FVector2D(48, 48) * S);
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
    AGunnerGameMode* GM = ResolveGameMode();
    APlayerController* PC = GetOwningPlayerController();
    if (!GM || !PC)
    {
        return;
    }
    int32 W = 0, H = 0;
    PC->GetViewportSize(W, H);
    float X = 0.f, Y = 0.f;
    bool bTouch = false;
    PC->GetInputTouchState(ETouchIndex::Touch1, X, Y, bTouch);
    const bool bPointer = bTouch || PC->GetMousePosition(X, Y);
    const bool bDown = bTouch || PC->IsInputKeyDown(EKeys::LeftMouseButton);
    const bool bClick = bDown && !bMouseWasDown && bPointer;
    bMouseWasDown = bDown;
    const FVector2D Point(X, Y);
    const EGunnerGamePhase Phase = GM->GetGamePhase();
    const bool bPaused = Phase == EGunnerGamePhase::Paused;
    const bool bMenu = Phase == EGunnerGamePhase::MainMenu;
    const bool bToggle = PC->WasInputKeyJustPressed(EKeys::F)
#if PLATFORM_ANDROID
        || PC->WasInputKeyJustPressed(EKeys::Android_Back)
#endif
        ;

    HoveredButton = EMenuButton::None;
    if (Phase == EGunnerGamePhase::Playing)
    {
        if (bToggle || (bClick && PauseRect(W, H).IsInside(Point)))
        {
            GM->PauseGame();
        }
        return;
    }
    if (bPaused && bToggle)
    {
        GM->ResumeGame();
        return;
    }

    const int32 Count = (bPaused || bMenu) ? 3 : 2;
    if (bPointer && W > 0 && H > 0)
    {
        for (int32 i = 0; i < Count; ++i)
        {
            if (GetButtonRect(i, Count, W, H).IsInside(Point))
            {
                HoveredButton = static_cast<EMenuButton>(i + 1);
                break;
            }
        }
    }
    EMenuButton Action = bClick ? HoveredButton : EMenuButton::None;
    if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Enter))
    {
        Action = EMenuButton::Primary;
    }
    if (PC->WasInputKeyJustPressed(EKeys::R) && !bMenu)
    {
        Action = bPaused ? EMenuButton::Secondary : EMenuButton::Primary;
    }
    if (Action == EMenuButton::Primary)
    {
        if (bMenu) GM->StartGame();
        else if (bPaused) GM->ResumeGame();
        else GM->RestartGame();
    }
    else if (Action == EMenuButton::Secondary)
    {
        if (bMenu) GM->StartEndless();
        else if (bPaused) GM->RestartGame();
        else GM->ReturnToMainMenu();
    }
    else if (Action == EMenuButton::Tertiary)
    {
        if (bMenu) GM->QuitGame();
        else GM->ReturnToMainMenu();
    }
}

void AGunnerHUD::TextAt(const FString& Label, float X, float Y, float Size, FLinearColor Color, bool bBold)
{
    if (Label.IsEmpty() || !GEngine || !GEngine->GetLargeFont())
    {
        return;
    }
    FSlateFontInfo Info(GEngine->GetLargeFont(), FMath::Max(7.f, FMath::RoundToFloat(Size * .75f)),
        bBold ? TEXT("Bold") : TEXT("Regular"));
    FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Label), Info, Color);
    Item.bCentreX = Item.bCentreY = true;
    if (Size > 22.f && Color != Ink)
    {
        Item.EnableShadow(FLinearColor(0.004f, 0.01f, 0.025f, .6f), FVector2D(1, 2));
    }
    Canvas->DrawItem(Item);
}

void AGunnerHUD::DrawHUD()
{
    Super::DrawHUD();
    AGunnerGameMode* GM = ResolveGameMode();
    if (!Canvas || !GM || Canvas->SizeX <= 0 || Canvas->SizeY <= 0)
    {
        return;
    }
    const float W = Canvas->SizeX;
    const float H = Canvas->SizeY;
    Unit = HudScale(W, H);
    if (GM->GetGamePhase() != EGunnerGamePhase::MainMenu)
    {
        DrawStatus(W, H, GM);
    }
    if (GM->GetGamePhase() != EGunnerGamePhase::Playing)
    {
        DrawMenu(W, H, GM);
    }
}

void AGunnerHUD::DrawMenu(float W, float H, AGunnerGameMode* GM)
{
    const float X = W * .5f;
    const float S = Unit;
    const EGunnerGamePhase Phase = GM->GetGamePhase();
    const bool bMenu = Phase == EGunnerGamePhase::MainMenu;
    const bool bPause = Phase == EGunnerGamePhase::Paused;
    const bool bWin = Phase == EGunnerGamePhase::Victory;
    const FLinearColor Accent = (bWin || bMenu) ? Gold : bPause ? Mint : Coral;
    DrawRect(FLinearColor(.005f, .023f, .047f, .68f), 0, 0, W, H);
    const float Mid = H * .35f;
    const float Top = Mid - 117*S;
    const float Bottom = GetButtonRect(2, 3, W, H).Max.Y + 28*S;

    DrawRect(FLinearColor(.007f, .025f, .052f, .89f), X-182*S, Top, 364*S, Bottom-Top);
    DrawRect(Accent, X-182*S, Top, 364*S, 4*S);
    TextAt(bMenu ? TEXT("0 1    /    H A R B O R    R U N") : GM->IsEndless() ? TEXT("ENDLESS") : TEXT("HARBOR RUN"),
        X, Mid-81*S, 14*S, Accent);
    TextAt(bMenu ? TEXT("GUNNER") : bPause ? TEXT("已暂停") : bWin ? TEXT("突围成功") : TEXT("防线失守"),
        X, Mid-27*S, (bMenu ? 65.f : 43.f)*S, Paper);
    FString Line1, Line2;
    if (bMenu || bPause)
    {
#if PLATFORM_ANDROID
        Line1 = TEXT("左右滑动移动，队员自动射击");
#else
        Line1 = TEXT("左右拖动或按 A / D 移动，自动射击");
#endif
        Line2 = GM->IsEndless() ? TEXT("集火数字门增员，接住紫色标记升级武器") :
            TEXT("射击数字门增员，打破物资桶后靠近拾取");
    }
    else
    {
        Line1 = FString::Printf(TEXT("得分  %06d     击杀  %d"), GM->GetScore(), GM->GetKills());
        if (GM->IsEndless() && GM->GetSpawner())
        {
            Line1 = FString::Printf(TEXT("第 %d 波    %s"), GM->GetSpawner()->GetCurrentWaveIndex()+1, *Line1);
        }
        Line2 = bWin ? TEXT("巨型感染者已消灭，桥面安全") :
            GM->IsEndless() ? TEXT("优先消灭靠近防线的目标") : TEXT("横移避开感染者，保存队伍火力");
    }
    TextAt(Line1, X, Mid+32*S, 17*S, Paper);
    TextAt(Line2, X, Mid+60*S, 15*S, Muted, false);

    const int32 Count = bMenu || bPause ? 3 : 2;
    const TCHAR* Labels[] = {
        bMenu ? TEXT("公路突围") : bPause ? TEXT("继续战斗") : TEXT("再来一局"),
        bMenu ? TEXT("无尽防线") : bPause ? TEXT("重新开始") : TEXT("返回主菜单"),
        bMenu ? TEXT("退出游戏") : TEXT("返回主菜单")
    };
    for (int32 i = 0; i < Count; ++i)
    {
        const FBox2D B = GetButtonRect(i, Count, W, H);
        const bool bHover = static_cast<int32>(HoveredButton) == i+1;
        const bool bPrimary = i == 0;
        const FVector2D Size = B.GetSize();
        DrawRect(bHover ? Paper : bPrimary ? Gold : Border, B.Min.X, B.Min.Y, Size.X, Size.Y);
        const float Inset = 2*S;
        DrawRect(bPrimary ? (bHover ? Paper : Gold) : (bHover ? Border : Panel),
            B.Min.X+Inset, B.Min.Y+Inset, Size.X-2*Inset, Size.Y-2*Inset);
        TextAt(Labels[i], X, B.GetCenter().Y, (bPrimary ? 22.f : 18.f)*S, bPrimary ? Ink : Paper);
        if (bPrimary)
        {
            for (int32 k = 0; k < 2; ++k)
            {
                const float ArrowX = B.Max.X - (32.f - k*8.f)*S;
                DrawLine(ArrowX, B.GetCenter().Y-6*S, ArrowX+5*S, B.GetCenter().Y, Ink, 3*S);
                DrawLine(ArrowX, B.GetCenter().Y+6*S, ArrowX+5*S, B.GetCenter().Y, Ink, 3*S);
            }
        }
    }
}

void AGunnerHUD::DrawObjects(AGunnerRoute* Road, APlayerFormation* Squad)
{
    const float S = Unit;
    PickupLabels.Reset();
    const float PlayerX = Squad->GetActorLocation().X;
    const TArray<FRouteRow>& Rows = Road->GetRows();
    for (int32 i = Rows.Num()-1; i >= 0; --i)
    {
        const FRouteRow& Row = Rows[i];
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const float X = Side == 0 ? Row.Layout.Lane : -Row.Layout.Lane;
            const FRouteSide& Choice = Side == 0 ? Row.Left : Row.Right;
            const FVector Feet(X, Row.Y, Road->GetFloor());
            const FVector P = Project(Feet);
            const FVector High = Project(Feet + FVector(0, 0, 245));
            const bool bChosen = (PlayerX > 0.f) == (Side == 0) && Row.Covers(PlayerX, Squad->GetFrontHalfWidth() * Row.Layout.PickupWidthScale);
            const bool bFlash = Choice.FlashUntil > Road->GetElapsed();
            if (Choice.IsGate())
            {
                const float W = FMath::Abs(Project(Feet + FVector(Row.Layout.GatePostOffset()-5.f,0,0)).X-P.X)*2;
                const float H = FMath::Max(float(P.Y-High.Y), 42.f*S);
                const float Left = P.X - W/2;
                const float Top = P.Y - H;
                const int32 Gain = Choice.UncappedResult(1) - 1;
                FLinearColor Color = Gain > 0 ? PositiveGate : Gain < 0 ? Coral : Border;
                FLinearColor Glass = Color * (bFlash ? 1.4f : .65f);
                Glass.A = .67f;
                PickupLabels.Emplace(FVector2D(Left, Top), FVector2D(Left+W, Top+H));
                DrawRect(Glass, Left, Top, W, H);
                DrawRect(Color, Left, Top, W, 4*S);
                DrawRect(Color, Left, Top + H-5*S, W, 5*S);
                if (bChosen)
                {
                    DrawRect(Paper, Left, Top+H, W, 3*S);
                }
                const FString Number = Choice.Reward == ERouteReward::Multiply ?
                    FString::Printf(TEXT("×%d"), Choice.Value) : FString::Printf(TEXT("%+d"), Choice.Value);
                TextAt(Number, P.X, Top+H*.46f, FMath::Min(H*.7f, 42*S) * (bFlash ? 1.1f : 1.f), Paper);
                if (!Squad->IsOnRoute() && Top > 116*S)
                {
                    const FString Ceiling = Choice.Reward == ERouteReward::Multiply ?
                        FString::Printf(TEXT("最高 ×%d"), Choice.Limit) : FString::Printf(TEXT("最高 %+d"), Choice.Limit);
                    const float BadgeWidth = FMath::Min(W, 88*S);
                    PickupLabels.Emplace(FVector2D(P.X-BadgeWidth*.5f, Top-25*S), FVector2D(P.X+BadgeWidth*.5f, Top));
                    DrawRect(Ink, P.X-BadgeWidth*.5f, Top-25*S, BadgeWidth, 25*S);
                    TextAt(Ceiling, P.X, Top-13*S, 14*S, Gold);
                }
                if (!Choice.IsReady() && Choice.ShotsPerStep > 12)
                {
                    const float Fraction = float(Choice.Hits) / Choice.ShotsPerStep;
                    DrawRect(Panel, P.X-W*.325f, P.Y-10*S, W*.65f, 3*S);
                    DrawRect(Gold, P.X-W*.325f, P.Y-10*S, W*.65f * Fraction, 3*S);
                }
                else if (!Choice.IsReady() && Choice.ShotsPerStep > 1)
                {
                    const float Length = (W*.65f) / Choice.ShotsPerStep;
                    for (int32 j = 0; j < Choice.ShotsPerStep; ++j)
                    {
                        DrawRect(j < Choice.Hits ? Gold : Panel, P.X-W*.325f+j*Length, P.Y-10*S, FMath::Max(Length*.65f, Length-2*S), 3*S);
                    }
                }
            }
            else
            {
                const bool bOpen = Choice.IsReady();
                const float Y = bOpen ? P.Y-30*S : FMath::Max(float(High.Y)-12*S, 96*S);
                if (P.Y < 124*S)
                {
                    continue;
                }
                const bool bMaxWeapon = Choice.Reward == ERouteReward::Weapon && Squad->GetWeaponType() == EGunnerWeapon::Cannon;
                const FLinearColor Badge = Choice.Reward == ERouteReward::Medkit ? Mint :
                    Choice.Reward == ERouteReward::Weapon && !bMaxWeapon ? UpgradeColor : Gold;
                const float Width = FMath::Clamp(float(FMath::Abs(P.X-Canvas->SizeX*.5f)*1.32), 54*S, 78*S);
                PickupLabels.Emplace(FVector2D(P.X-Width*.5f, Y-13*S), FVector2D(P.X+Width*.5f, Y+14*S));
                DrawRect(bOpen ? Badge : Ink, P.X-Width*.5f, Y-13*S, Width, 26*S);
                DrawRect(Badge, P.X-Width*.5f, Y+12*S, Width, 2*S);
                TextAt(bMaxWeapon ? TEXT("威力") : Choice.Label(), P.X, Y, 16*S, bOpen ? Ink : Badge);
                if (bOpen)
                {
                    const float Age = Road->GetElapsed() - Choice.FlashUntil + Road->HitFlashDuration;
                    if (Age < .4f)
                    {
                        FLinearColor Spark = Gold;
                        Spark.A = 1.f - Age / .4f;
                        for (int32 Ray = 0; Ray < 12; ++Ray)
                        {
                            const float A = Ray * PI / 6.f;
                            const FVector2D Direction(FMath::Cos(A), FMath::Sin(A));
                            const FVector2D Start = FVector2D(P.X, Y) + Direction * (S*(20.f + Age*135.f));
                            const FVector2D End = Start + Direction * (S*12.f*Spark.A);
                            DrawLine(Start.X, Start.Y, End.X, End.Y, Spark, S*3.f);
                        }
                    }
                    const float Lift = 3*S*FMath::Sin(Road->GetElapsed()*9.f);
                    DrawLine(P.X-9*S, Y+19*S+Lift, P.X, Y+26*S+Lift, Badge, 4*S);
                    DrawLine(P.X+9*S, Y+19*S+Lift, P.X, Y+26*S+Lift, Badge, 4*S);
                }
                else
                {
                    TextAt(FString::FromInt(Choice.Value), P.X, (P.Y+High.Y)*.5f,
                        (bFlash ? 32.f : 26.f)*S, bFlash ? Gold : Paper);
                }
                if (bChosen)
                {
                    DrawRect(Paper, P.X-Width*.35f, P.Y+3*S, Width*.7f, 3*S);
                }
            }
        }
    }
}

void AGunnerHUD::DrawWeaponDrops(AGunnerRoute* Road, APlayerFormation* Squad)
{
    const float S = Unit;
    for (const auto& Drop : Road->GetDrops())
    {
        const FVector Location = Drop.Position(Road->GetPickupY());
        const FVector P = Project(Location);
        const FVector Feet = Project(FVector(Location.X, Location.Y, Road->GetFloor()));
        const float X = P.X;
        const float Y = FMath::Max(float(P.Y), 145.f * S);
        const bool bReady = Road->CanCatch(Location.X);
        const float Bob = FMath::Sin(Drop.Age * 7.f);
        const FLinearColor Violet(.32f, .035f, .88f);
        const FLinearColor Edge = bReady ? Mint : UpgradeColor;
        // 落点高亮随编队横移切换，双箭头与物资桶的文字标记分开。
        const float R = (21.f + Bob) * S;
        const float Landing = FMath::Max(float(Feet.Y), Y + R + 7*S);
        DrawRect(Ink, X-27*S, Landing-3*S, 54*S, 7*S);
        DrawRect(Edge, X-24*S, Landing-S, 48*S, 3*S);
        auto Diamond = [&](float Radius, FLinearColor Color)
        {
            const float Half = Radius * .707107f;
            FCanvasTileItem Tile(FVector2D(X-Half, Y-Half), FVector2D(2*Half, 2*Half), Color);
            Tile.PivotPoint = FVector2D(.5, .5);
            Tile.Rotation = FRotator(0, 45, 0);
            Canvas->DrawItem(Tile);
        };
        Diamond(R + 4*S, Ink);
        Diamond(R + 2*S, Edge);
        Diamond(R - S, Violet);
        for (float Sign : {-1.f, 1.f})
        {
            const float SparkX = X + Sign * (R + (10 + Bob * 3) * S);
            DrawRect(Paper, SparkX-S, Y-4*S, 2*S, 8*S);
            DrawRect(Paper, SparkX-4*S, Y-S, 8*S, 2*S);
        }
        for (int32 i = 0; i < 2; ++i)
        {
            const float H = Y + (i*9 - 2 + Bob * 2)*S;
            DrawLine(X-9*S, H, X, H-7*S, Paper, 4*S);
            DrawLine(X, H-7*S, X+9*S, H, Paper, 4*S);
        }
        // 保持拾取坐标不动。优先上方，再向桥中线一侧、外侧和下方寻找空位。
        const float Inward = X < Canvas->SizeX * .5f ? 1.f : -1.f;
        const FVector2D Half(40*S, 11*S);
        const FVector2D Positions[] = {
            {X, Y-42*S}, {X+Inward*82*S, Y}, {X-Inward*82*S, Y}, {X, Landing+20*S}
        };
        for (const FVector2D& At : Positions)
        {
            const FBox2D Box(At-Half, At+Half);
            if (Box.Min.X < 4*S || Box.Max.X > Canvas->SizeX-4*S || Box.Min.Y < 85*S ||
                Box.Max.Y > Canvas->SizeY-52*S || PickupLabels.ContainsByPredicate(
                    [&](const FBox2D& Other) { return Other.ExpandBy(4*S).Intersect(Box); }))
            {
                continue;
            }
            PickupLabels.Add(Box);
            DrawRect(Ink, Box.Min.X, Box.Min.Y, 80*S, 22*S);
            DrawRect(Edge, Box.Min.X, Box.Max.Y-S, 80*S, 2*S);
            TextAt(Squad->GetWeaponType() == EGunnerWeapon::Cannon ? TEXT("威力 +1") : TEXT("武器升级"),
                At.X, At.Y, 14*S, Paper);
            break;
        }
    }
}

void AGunnerHUD::DrawStatus(float W, float H, AGunnerGameMode* GM)
{
    APlayerFormation* Squad = ResolvePlayerFormation();
    if (!Squad)
    {
        return;
    }
    const float S = Unit;
    const float X = W*.5f;
    AGunnerRoute* Road = GM->GetRoute();
    if (Road)
    {
        DrawObjects(Road, Squad);
        DrawWeaponDrops(Road, Squad);
    }

    const float DamageFlash = DamageFlashSeconds > 0.f ?
        FMath::Max(0.f, 1.f - (GetWorld()->GetTimeSeconds() - Squad->GetLastDamageTime()) / DamageFlashSeconds) : 0.f;
    if (DamageFlash > 0.f)
    {
        DrawRect(FLinearColor(1.f, .04f, .02f, DamageFlash*DamageFlashOpacity), 0.f, 0.f, W, H);
    }
    // 顶部为战斗信息和进度，留空底部用于拖拽。
    DrawRect(Ink, X-226*S, 14*S, 397*S, 67*S);
    DrawRect(Panel, X-226*S, 14*S, 397*S, 38*S);
    DrawRect(Mint, X-226*S, 14*S, 4*S, 38*S);
    const float HP = Squad->GetHealth() / FMath::Max(Squad->GetMaxHealth(), 1.f);
    TextAt(FString::Printf(TEXT("HP  %.0f"), Squad->GetHealth()), X-175*S, 30*S, 16*S, Paper);
    DrawRect(Border, X-210*S, 44*S, 70*S, 4*S);
    DrawRect(HP > LowHealthFraction ? Mint : Coral, X-210*S, 44*S, 70*HP*S, 4*S);
    TextAt(FString::Printf(TEXT("队员  %02d"), Squad->GetSquadSize()), X-76*S, 33*S, 18*S, Gold);
    TextAt(FString::Printf(TEXT("得分  %06d"), GM->GetScore()), X+81*S, 33*S, 17*S, Paper);
    const FBox2D Button = PauseRect(W,H);
    DrawRect(Ink, Button.Min.X, Button.Min.Y, Button.GetSize().X, Button.GetSize().Y);
    for (float Offset : {-7.f, 3.f})
    {
        DrawRect(Paper, Button.GetCenter().X + Offset*S, Button.GetCenter().Y - 9*S, 5*S, 18*S);
    }

    const float T = Road ? Road->GetElapsed() : 0.f;
    if (GM->IsEndless())
    {
        if (AGunnerSpawner* Spawner = ResolveSpawner())
        {
            const int32 Number = Spawner->GetCurrentWaveIndex()+1;
            TextAt(FString::Printf(TEXT("第 %d 波"), Number),
                X-185*S, 66*S, (Number >= 1000 ? 12.f : 15.f)*S, Paper);
            TextAt(FString::Printf(TEXT("剩余 %d"), Spawner->GetEnemiesLeft()),
                X-108*S, 66*S, 14*S, Muted);
        }
    }
    else if (Road)
    {
        AGunnerZombie* Boss = Road->GetBoss();
        const float Progress = Boss ? Boss->GetHealthFraction() : Road->GetProgress();
        TextAt(Boss ? TEXT("首领") : FString::Printf(TEXT("突围%d%%"), FMath::FloorToInt(Progress*100.f)),
            X-186*S, 66*S, 14*S, Boss ? Coral : Paper);
        DrawRect(Border, X-150*S, 64*S, 70*S, 5*S);
        DrawRect(Boss ? Coral : Mint, X-150*S, 64*S, 70*S*Progress, 5*S);
    }
    const auto Type = Squad->GetWeaponType();
    const FLinearColor Accent = Type == EGunnerWeapon::Cannon ? UpgradeColor :
        Type == EGunnerWeapon::Laser ? FLinearColor(.05f,.84f,1.f) :
        Type == EGunnerWeapon::Flamethrower ? FLinearColor(1.f,.31f,.06f) : Gold;
    DrawRect(Accent, X-67*S, 55*S, 37*S, 22*S);
    TextAt(FString::Printf(TEXT("Lv.%d"), Squad->GetWeaponLevel()), X-48*S, 66*S, 14*S, Ink);
    TextAt(GunnerWeapon::Name(Type), X+1*S, 66*S, 15*S, Paper);
    TextAt(FString::Printf(TEXT("威力 %d   射速 %d"), Squad->GetPower()+1, Squad->GetRapid()+1),
        X+100*S, 66*S, 14*S, Gold);
    if (!Road)
    {
        return;
    }

    FString Notice;
    float GateProgress = -1.f;
    FLinearColor Tint = Paper;
    if (Road->GetMessageTime() > 0.f)
    {
        Notice = Road->GetMessage();
        Tint = Road->IsWarning() ? Coral : Mint;
    }
    else if (!GM->IsEndless() && T > Road->BossTime - BossWarningSeconds && T < Road->BossTime)
    {
        Notice = TEXT("警报   巨型感染者接近");
        Tint = Coral;
    }
    else if (bShowHints && !Road->GetDrops().IsEmpty() && Squad->GetWeaponType() != EGunnerWeapon::Cannon)
    {
        Notice = TEXT("接住紫色标记，升级全队武器");
        Tint = UpgradeColor;
    }
    else if (bShowHints && GM->IsEndless() && !Road->GetRows().IsEmpty())
    {
        const FRouteRow& Row = Road->GetRows()[0];
        const float PlayerX = Squad->GetActorLocation().X;
        const FRouteSide& Side = PlayerX > 0.f ? Row.Left : Row.Right;
        if (Side.IsGate() && Row.Covers(PlayerX) && Side.HitsToGain() > 0)
        {
            Notice = PlayerX > 0.f ? TEXT("左门转正") : TEXT("右门转正");
            GateProgress = Side.GainProgress();
            Tint = Gold;
        }
        else if (Row.Left.IsGate() || Row.Right.IsGate())
        {
            if (T < GateHintEnd || !Row.Covers(PlayerX))
            {
                Notice = TEXT("射击提高数字，蓝门增员，红门减员");
            }
        }
        else if (T < Road->FirstSupplyTime + Road->SupplyInterval + BarrelHintDuration)
        {
            Notice = TEXT("打破物资桶，靠近领取强化");
        }
    }
    else if (bShowHints && !GM->IsEndless() && T < GateHintEnd)
    {
        Notice = TEXT("左右移动选门，射击提高数字");
    }
    else if (bShowHints && !GM->IsEndless() && T > BarrelHintStart && T < BarrelHintStart + BarrelHintDuration)
    {
        Notice = TEXT("打破物资桶，靠近领取强化");
    }
    if (!Notice.IsEmpty())
    {
        const float NoticeY = H - 32*S;
        DrawRect(FLinearColor(.008f, .02f, .045f, .88f), X-144*S, NoticeY-16*S, 288*S, 32*S);
        if (GateProgress >= 0.f)
        {
            TextAt(Notice, X-96*S, NoticeY, 16*S, Paper);
            DrawRect(Border, X-49*S, NoticeY-3*S, 130*S, 6*S);
            DrawRect(Tint, X-49*S, NoticeY-3*S, 130*S*GateProgress, 6*S);
            TextAt(FString::Printf(TEXT("%d%%"), FMath::FloorToInt(GateProgress*100.f)), X+111*S, NoticeY, 16*S, Tint);
        }
        else
        {
            TextAt(Notice, X, NoticeY, 16*S, Tint);
        }
    }
    if (Road->GetBoostSeconds() > 0.f)
    {
        DrawRect(Gold, X-62*S, 88*S, 124*S, 25*S);
        TextAt(FString::Printf(TEXT("火力爆发  %.1fs"), Road->GetBoostSeconds()), X, 100*S, 15*S, Ink);
    }
}

#if !UE_BUILD_SHIPPING
void AGunnerHUD::RunDebugPreview()
{
    static const bool bFlowTest = FParse::Param(FCommandLine::Get(), TEXT("GunnerFlowTest"));
    if (!GIsEditor && bFlowTest)
    {
        RunFlowTest();
        return;
    }
    static const bool bGrowthTest = FParse::Param(FCommandLine::Get(), TEXT("GunnerGrowthTest"));
    if (!GIsEditor && bGrowthTest)
    {
        RunGrowthTest();
        return;
    }

    // 用真实时间而不是 DeltaSeconds：暂停期间 HUD 仍在 Tick，但世界 DeltaSeconds 可能为 0。
    // 进度放在静态变量里，重载关卡后新 HUD 实例能接着走完截图流程。
    static double PreviewStart = 0.0;
    static int32 PreviewStep = 0;
    static bool bFinished = false;
    static double WaveShotNextTime = 0.0;

    if (!GIsEditor && FParse::Param(FCommandLine::Get(), TEXT("GunnerEndlessTest")))
    {
        auto* GM = ResolveGameMode();
        auto* Player = ResolvePlayerFormation();
        if (!GM || !Player || !GM->GetRoute() || bFinished)
        {
            return;
        }
        const AGunnerRoute* Road = GM->GetRoute();
        const float Now = Road->GetElapsed();
        static int32 Level = 0;
        static float LevelStart = 0.f;
        static int32 Shot = 0;
        static bool bDrop = false;
        static bool bSolo = false;
        static bool bRecruited = false;
        static bool bLateGate = false;
        static bool bLateResult = false;
        if (Now < .5f && Player->GetSquadSize() == 1)
        {
            bSolo = true;
        }
        if (Now < 5.f && Player->GetSquadSize() > 1 && GM->GetKills() == 0)
        {
            bRecruited = true;
        }
        if (Player->GetWeaponLevel() != Level)
        {
            Level = Player->GetWeaponLevel();
            LevelStart = Now;
            Shot = 0;
        }
        const auto& Rows = Road->GetRows();
        if (!bLateGate && Road->GetEndlessGateStage() == 8 && !Rows.IsEmpty() &&
            Rows[0].Left.IsGate() && Rows[0].Left.Value < 0 && Rows[0].Y - Road->GetPickupY() < 1650.f)
        {
            bLateGate = true;
            FScreenshotRequest::RequestScreenshot(TEXT("Supply_GateLate"), false, false);
        }
        else if (bLateGate && !bLateResult && !Rows.IsEmpty() && Rows[0].Y - Road->GetPickupY() < 300.f)
        {
            bLateResult = true;
            FScreenshotRequest::RequestScreenshot(TEXT("Supply_GateFinish"), false, false);
        }
        else if (!bDrop && !Road->GetDrops().IsEmpty() && Road->GetDrops()[0].Age > .7f)
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Supply_Drop"), false, false);
            bDrop = true;
        }
        else if (Shot < 8 && Now > LevelStart + (Level == 1 ? 2.f : .5f) + Shot * .12f)
        {
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Supply_L%d_%d"), Level, Shot++), false, false);
        }
        if (Now > 250.f || GM->IsPlayerDefeated())
        {
            bFinished = true;
            // 掉落是独立概率事件，随机一局不保证满级。
            const bool bPass = bSolo && bRecruited && bLateGate && bLateResult && !GM->IsPlayerDefeated() && Player->GetPower() > 0;
            UE_LOG(LogTemp, Display, TEXT("[Gunner] Endless test %s t=%.1f kills=%d level=%d power=%d rapid=%d solo=%d recruited=%d late=%d"),
                bPass ? TEXT("passed") : TEXT("failed"), Now, GM->GetKills(), Level, Player->GetPower(), Player->GetRapid(),
                bSolo, bRecruited, bLateGate);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }

    const bool bPausePreview = FParse::Param(FCommandLine::Get(), TEXT("GunnerPausePreview"));
    const bool bUiShot = FParse::Param(FCommandLine::Get(), TEXT("GunnerUiShot"));
    const bool bWaveShot = FParse::Param(FCommandLine::Get(), TEXT("GunnerWaveShot"));

    const bool bIdleTest = FParse::Param(FCommandLine::Get(), TEXT("GunnerIdleTest"));
    if (!GIsEditor && (bIdleTest || FParse::Param(FCommandLine::Get(), TEXT("GunnerRouteTest"))))
    {
        AGunnerGameMode* GM = ResolveGameMode();
        if (!GM || !GM->GetRoute())
        {
            return;
        }
        const float T = GM->GetRoute()->GetElapsed();
        static constexpr float Points[] = {1.f, 2.65f, 5.35f, 7.4f, 10.4f, 13.2f, 17.7f, 21.f, 26.f, 34.f, 42.f, 51.f, 58.5f, 62.f};
        if (!bIdleTest && PreviewStep < UE_ARRAY_COUNT(Points) && T >= Points[PreviewStep])
        {
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("RouteTest_%02d"), PreviewStep++), false, false);
        }
        if (!bFinished && (GM->GetGamePhase() != EGunnerGamePhase::Playing || T > 80.f))
        {
            bFinished = true;
            FScreenshotRequest::RequestScreenshot(bIdleTest ? TEXT("RouteTest_Idle") : TEXT("RouteTest_Result"), false, false);
            FTimerHandle End;
            GetWorldTimerManager().SetTimer(End, []() { FPlatformMisc::RequestExit(false); }, .6f, false);
        }
        return;
    }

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
