#include "PlayerFormation.h"
#include "Soldier.h"
#include "WeaponComponent.h"
#include "GunnerTracerComponent.h"
#include "GunnerZombie.h"
#include "GunnerGameMode.h"
#include "GunnerRoute.h"
#include "GunnerAttributeSet.h"
#include "GunnerGameplayEffects.h"

#include "AbilitySystemComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

APlayerFormation::APlayerFormation()
{
    PrimaryActorTick.bCanEverTick = true;

    AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
    AttributeSet = CreateDefaultSubobject<UGunnerAttributeSet>(TEXT("AttributeSet"));

    SceneRoot =
        CreateDefaultSubobject<USceneComponent>(
            TEXT("SceneRoot")
        );

    RootComponent = SceneRoot;
    Tracers = CreateDefaultSubobject<UGunnerTracerComponent>(TEXT("Tracers"));
    Tracers->SetupAttachment(RootComponent);
}

void APlayerFormation::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    WeaponType = InitialWeapon;

    if (AbilitySystemComponent)
    {
        // 单机项目直接把 Owner/Avatar 都设为编队自身；联机时应把 ASC 迁到 PlayerState
        AbilitySystemComponent->InitAbilityActorInfo(this, this);
        if (AttributeSet)
        {
            AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
            AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UGunnerAttributeSet::GetHealthAttribute())
                .AddUObject(this, &APlayerFormation::HandleHealthChanged);
        }
    }
}

UAbilitySystemComponent* APlayerFormation::GetAbilitySystemComponent() const
{
    return AbilitySystemComponent;
}

void APlayerFormation::BeginPlay()
{
    Super::BeginPlay();

    // 把编辑器/蓝图里配的初始血量写入 GAS 属性集（之后的增减都走 GameplayEffect）
    if (AttributeSet)
    {
        AttributeSet->InitMaxHealth(FMath::Max(1.0f, MaxHealth));
        AttributeSet->InitHealth(FMath::Max(1.0f, MaxHealth));
    }

    bInvincible = bInvincible || FParse::Param(FCommandLine::Get(), TEXT("GunnerInvincible"));

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Formation %s BeginPlay Health=%.0f Location=%s invincible=%d"),
        *GetName(), GetHealth(), *GetActorLocation().ToCompactString(), bInvincible ? 1 : 0);

    TargetX = GetActorLocation().X;

    // 自动开始时 GameMode 可能先于这个 Pawn 收到 BeginPlay。
    if (!bOnRoute)
    {
        SetWeaponLevels(InitialPower, InitialRapid);
        SetSquadSize(GetEndlessInitialCount());
    }
    UE_LOG(LogTemp, Display, TEXT("[Gunner] Squad size=%d spacing=%.1f X=[%.0f,%.0f]"),
        Soldiers.Num(), SoldierSpacing, MinX, MaxX);

    // 僵尸生成已迁移到 AGunnerSpawner（AGunnerGameMode 会自动创建，或复用关卡里摆放的实例）
    const FVector Origin = GetActorLocation();

    if (FParse::Param(FCommandLine::Get(), TEXT("GunnerCombatPreview")))
    {
        FTimerHandle FiringFrame;
        GetWorldTimerManager().SetTimer(FiringFrame, []()
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Gunner_firing"), false, false);
        }, 0.38f, false);
        FTimerHandle Closeup;
        GetWorldTimerManager().SetTimer(Closeup, [this, Origin]()
        {
            if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
            {
                const FVector Position(0.0f, Origin.Y + 440.0f, Origin.Z + 615.0f);
                const FVector Focus(0.0f, Origin.Y + 1100.0f, Origin.Z + 55.0f);
                ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(
                    Position, (Focus - Position).Rotation());
                if (Camera)
                {
                    Controller->SetViewTarget(Camera);
                }
            }
        }, 0.45f, false);
        FTimerHandle CloseupFrame;
        GetWorldTimerManager().SetTimer(CloseupFrame, []()
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Gunner_closeup"), false, false);
        }, 0.95f, false);
        FTimerHandle DeathFrame;
        GetWorldTimerManager().SetTimer(DeathFrame, []()
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Gunner_hit"), false, false);
        }, 1.65f, false);
        for (int32 Frame = 0; Frame < 15; ++Frame)
        {
            FTimerHandle PreviewFrame;
            GetWorldTimerManager().SetTimer(PreviewFrame, [Frame]()
            {
                FScreenshotRequest::RequestScreenshot(
                    FString::Printf(TEXT("Gunner_motion_%02d"), Frame), false, false);
            }, 0.5f + Frame * 0.1f, false);
        }
    }

    // 血量闭环验证模式：固定使用关卡相机（与正常游玩同一机位），定时截图后自动退出
    if (FParse::Param(FCommandLine::Get(), TEXT("GunnerHudPreview")))
    {
        // 3.0s 满血 / 9.0s 僵尸逼近 / 10.8s 首次撞击 / 12.0s 归零 / 14.0s 结算
        static const float HudCaptureTimes[] = { 3.0f, 9.0f, 10.8f, 12.0f, 14.0f };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(HudCaptureTimes); ++Index)
        {
            FTimerHandle HudFrame;
            GetWorldTimerManager().SetTimer(HudFrame, [Index]()
            {
                FScreenshotRequest::RequestScreenshot(
                    FString::Printf(TEXT("Gunner_hud_%02d"), Index), true, true);
            }, HudCaptureTimes[Index], false);
        }

        // 只在命令行独立运行时自动退出，避免在编辑器里把编辑器关掉
        if (!GIsEditor)
        {
            FTimerHandle QuitTimer;
            GetWorldTimerManager().SetTimer(QuitTimer, []()
            {
                FPlatformMisc::RequestExit(true);
            }, 17.0f, false);
        }
    }
}

void APlayerFormation::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // 只有战斗阶段才接受拖拽：开始界面与结束界面由 HUD 接管输入
    const AGunnerGameMode* GameMode = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
    if ((GameMode && GameMode->GetGamePhase() != EGunnerGamePhase::Playing) || IsDefeated())
    {
        bDragging = false;
        return;
    }

    UpdatePointerInput();

#if !UE_BUILD_SHIPPING
    // 回归录像只控制移动目标。射击、伤害、选门和拾取均走正常路径。
    static const bool bEndlessTest = FParse::Param(FCommandLine::Get(), TEXT("GunnerEndlessTest")) ||
        FParse::Param(FCommandLine::Get(), TEXT("GunnerGrowthTest"));
    if (bEndlessTest && GameMode && GameMode->IsEndless() && GameMode->GetRoute())
    {
        const AGunnerRoute* Road = GameMode->GetRoute();
        float Aim = 0.f;
        float Nearest = BIG_NUMBER;
        for (TActorIterator<AGunnerZombie> It(GetWorld()); It; ++It)
        {
            const FVector P = It->GetActorLocation();
            if (It->IsAliveZombie() && P.Y < Nearest)
            {
                Nearest = P.Y;
                Aim = P.X;
            }
        }
        if (!Road->GetRows().IsEmpty())
        {
            const FRouteRow& Row = Road->GetRows()[0];
            const bool bUrgent = Nearest - GetActorLocation().Y < 680.f;
            const bool bCollect = Row.Y - GetActorLocation().Y < 235.f;
            if (bCollect || (!bUrgent && (Row.Left.IsGate() || Row.Y - GetActorLocation().Y < 1000.f || Nearest == BIG_NUMBER)))
            {
                const bool bHeal = GetHealth() < GetMaxHealth() * .7f;
                const bool bRight = (Row.Left.Reward == ERouteReward::Medkit && !bHeal) ||
                    (Row.Right.Reward == ERouteReward::Medkit && bHeal);
                Aim = bRight ? -Row.Layout.Lane : Row.Layout.Lane;
            }
        }
        FVector Pickup;
        float Remaining;
        if (Road->GetNearestWeaponDrop(Pickup, Remaining) && Remaining < 1.f)
        {
            Aim = Pickup.X;
        }
        TargetX = ClampToRoad(FMath::FInterpConstantTo(TargetX, Aim, DeltaTime, KeyboardSpeed));
    }
    static const bool bTrial = FParse::Param(FCommandLine::Get(), TEXT("GunnerRouteTest"));
    if (bTrial && bOnRoute && GameMode && GameMode->GetRoute())
    {
        const float T = GameMode->GetRoute()->GetElapsed();
        const float Path[][2] = {
            {3.8f, 264}, {8.2f, -285}, {10.2f, 30}, {15.2f, 285},
            {18.5f, 0}, {22.1f, -285}, {25.4f, 0}, {29.f,-285},
            {32.f, 0}, {35.7f,285}, {40.f,0}, {42.3f,285},
            {46.f,0}, {50.f,-285}, {53.f,0}, {55.3f,285}
        };
        const float BossTime = GameMode->GetRoute()->BossTime;
        float Aim = T >= BossTime ? 315.f * FMath::Sin((T-BossTime+.35f)*1.28f) : 0.f;
        for (const auto& Step : Path)
        {
            if (T < Step[0])
            {
                Aim = Step[1];
                break;
            }
        }
        TargetX = FMath::FInterpConstantTo(TargetX, Aim, DeltaTime, 1120.f);
    }
#endif

    FVector Location = GetActorLocation();

    Location.X = FMath::FInterpTo(
        Location.X,
        TargetX,
        DeltaTime,
        MoveInterpSpeed
    );

    SetActorLocation(Location);
}

void APlayerFormation::AddSoldier()
{
    SetSquadSize(Soldiers.Num() + 1);
}

void APlayerFormation::SpawnSoldier()
{
    if (!SoldierClass || !GetWorld())
    {
        return;
    }

    FActorSpawnParameters SpawnParams;

    SpawnParams.Owner = this;

    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    ASoldier* NewSoldier =
        GetWorld()->SpawnActor<ASoldier>(
            SoldierClass,
            GetActorTransform(),
            SpawnParams
        );

    if (!NewSoldier)
    {
        return;
    }

    NewSoldier->AttachToActor(
        this,
        FAttachmentTransformRules::
        SnapToTargetNotIncludingScale
    );

    Soldiers.Add(NewSoldier);
    if (Rapid > 0 || WeaponType != EGunnerWeapon::Rifle)
    {
        if (UWeaponComponent* Weapon = NewSoldier->FindComponentByClass<UWeaponComponent>())
        {
            Weapon->SetFireRateScale(GetRateScale());
        }
    }
}

void APlayerFormation::BeginRoute()
{
    bOnRoute = true;
    TargetX = 0.0f;
    FVector Start = GetActorLocation();
    Start.X = 0.0f;
    SetActorLocation(Start);
    SetWeaponLevels(InitialPower, InitialRapid);
    SetSquadSize(GetRouteInitialCount());
}

void APlayerFormation::SetSquadSize(int32 NewSize)
{
    const int32 OldSize = Soldiers.Num();
    NewSize = FMath::Clamp(NewSize, 1, GetSquadLimit());
    while (Soldiers.Num() > NewSize)
    {
        if (ASoldier* Soldier = Soldiers.Pop())
        {
            Soldier->Destroy();
        }
    }
    const int32 Missing = NewSize - Soldiers.Num();
    for (int32 i = 0; i < Missing; ++i)
    {
        SpawnSoldier();
    }
    UpdateFormation();
    TargetX = ClampToRoad(TargetX);
    FVector Position = GetActorLocation();
    Position.X = ClampToRoad(Position.X);
    SetActorLocation(Position);
    if (Soldiers.Num() != OldSize)
    {
        OnSquadChanged.Broadcast(OldSize, Soldiers.Num());
    }
}

void APlayerFormation::SetWeaponType(EGunnerWeapon NewWeapon)
{
    if (NewWeapon == WeaponType || NewWeapon > EGunnerWeapon::Cannon)
    {
        return;
    }
    WeaponType = NewWeapon;
    for (ASoldier* Soldier : Soldiers)
    {
        if (auto* Weapon = IsValid(Soldier) ? Soldier->FindComponentByClass<UWeaponComponent>() : nullptr)
        {
            Weapon->SetFireRateScale(GetRateScale());
        }
    }
    OnWeaponTypeChanged.Broadcast(WeaponType);
    UE_LOG(LogTemp, Display, TEXT("[Gunner] Weapon level=%d type=%s"), GetWeaponLevel(), GunnerWeapon::Name(WeaponType));
}

bool APlayerFormation::AdvanceWeapon()
{
    if (WeaponType == EGunnerWeapon::Cannon)
    {
        return false;
    }
    SetWeaponType(GunnerWeapon::Next(WeaponType));
    return true;
}

void APlayerFormation::UpgradeWeapon(bool bRapid)
{
    SetWeaponLevels(Power + (bRapid ? 0 : 1), Rapid + (bRapid ? 1 : 0));
}

void APlayerFormation::SetWeaponLevels(int32 NewPower, int32 NewRapid)
{
    NewPower = FMath::Clamp(NewPower, 0, 999);
    NewRapid = FMath::Clamp(NewRapid, 0, 999);
    if (NewPower == Power && NewRapid == Rapid)
    {
        return;
    }
    Power = NewPower;
    if (NewRapid != Rapid)
    {
        Rapid = NewRapid;
        for (ASoldier* Soldier : Soldiers)
        {
            if (UWeaponComponent* Weapon = IsValid(Soldier) ? Soldier->FindComponentByClass<UWeaponComponent>() : nullptr)
            {
                Weapon->SetFireRateScale(GetRateScale());
            }
        }
    }
    OnWeaponLevelsChanged.Broadcast(Power, Rapid);
}

float APlayerFormation::GetFrontHalfWidth() const
{
    const int32 Count = FMath::Min(GetColumnCount(), Soldiers.Num());
    return FMath::Max(0, Count - 1) * 0.5f * (bOnRoute ? RouteSpacing : SoldierSpacing) + SoldierHalfWidth;
}

float APlayerFormation::ClampToRoad(float X) const
{
    const float Edge = FMath::Max(0.0f, RoadHalfWidth - GetFrontHalfWidth());
    return FMath::Clamp(FMath::Clamp(X, MinX, MaxX), -Edge, Edge);
}

void APlayerFormation::UpdateFormation()
{
    const int32 Width = GetColumnCount();
    const float Spacing = bOnRoute ? RouteSpacing : SoldierSpacing;
    const float RowSpacing = bOnRoute ? RouteRowSpacing : EndlessRowSpacing;
    for (int32 i = 0; i < Soldiers.Num(); ++i)
    {
        if (IsValid(Soldiers[i]))
        {
            const int32 Row = i / Width;
            const int32 InRow = FMath::Min(Width, Soldiers.Num() - Row * Width);
            const float X = (i % Width - (InRow - 1) * 0.5f) * Spacing;
            Soldiers[i]->SetActorRelativeLocation(FVector(X, -Row * RowSpacing, 0.0f));
        }
    }
}

float APlayerFormation::EstimateGateHitsPerSecond(float HalfWidth, float Distance) const
{
    float Total = 0.f;
    for (ASoldier* Soldier : Soldiers)
    {
        const auto* Weapon = IsValid(Soldier) ? Soldier->FindComponentByClass<UWeaponComponent>() : nullptr;
        if (Weapon && Weapon->IsFiring())
        {
            Total += Weapon->EstimateGateHitsPerSecond(WeaponType, HalfWidth, Distance);
        }
    }
    return Total;
}

namespace
{
    double DragDeltaWorldX(double PixelDelta, double ProjectedWidth, float DragWidth)
    {
        // 投影决定左右方向。旧关卡可保存负宽度，宽度只影响灵敏度。
        return FMath::Abs(ProjectedWidth) > 1.0
            ? PixelDelta * 100.0 / ProjectedWidth * (FMath::Abs(DragWidth) / 1400.0)
            : 0.0;
    }
}

void APlayerFormation::UpdatePointerInput()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
    {
        return;
    }

    // 相机朝世界 +Y，屏幕向右对应世界 -X。按实际投影宽度换算拖拽距离，
    // 在横屏窗口和手机竖屏下都让手指跟着编队走。
    const float Left = (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) ? 1.f : 0.f;
    const float Right = (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) ? 1.f : 0.f;
    TargetX = ClampToRoad(TargetX + (Left - Right) * KeyboardSpeed * GetWorld()->GetDeltaSeconds());

    float X = 0.0f, Y = 0.0f;
    bool bPressed = false;
    PC->GetInputTouchState(ETouchIndex::Touch1, X, Y, bPressed);
    if (!bPressed)
    {
        bPressed = PC->IsInputKeyDown(EKeys::LeftMouseButton) && PC->GetMousePosition(X, Y);
    }
    if (bPressed && bDragging)
    {
        FVector2D A, B;
        const FVector P = GetActorLocation();
        if (PC->ProjectWorldLocationToScreen(P, A) &&
            PC->ProjectWorldLocationToScreen(P + FVector(100.0f, 0.0f, 0.0f), B))
        {
            TargetX = ClampToRoad(TargetX + DragDeltaWorldX(X - LastPointerX, B.X - A.X, DragWorldWidth));
        }
    }
    bDragging = bPressed;
    LastPointerX = X;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGunnerDragDirectionTest, "Gunner.Input.DragDirection",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGunnerDragDirectionTest::RunTest(const FString& Parameters)
{
    for (float Width : {-1400.f, 1400.f})
    {
        for (double Projection : {-50.0, 50.0})
        {
            for (double Pixels : {-20.0, 0.0, 20.0})
            {
                const double WorldX = DragDeltaWorldX(Pixels, Projection, Width);
                TestEqual(TEXT("Projected formation follows pointer"), WorldX * Projection / 100.0, Pixels);
            }
        }
    }
    TestEqual(TEXT("Half sensitivity"), DragDeltaWorldX(20., -50., -700.f), -20.);
    TestEqual(TEXT("Edge-on projection"), DragDeltaWorldX(20., 0., -1400.f), 0.);
    return true;
}
#endif

void APlayerFormation::ReceiveDamage(float Amount)
{
    if (IsDefeated() || Amount <= 0.0f)
    {
        return;
    }

    if (bInvincible)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[Gunner] Invincible: ignore %.0f damage"), Amount);
        return;
    }

    LastDamageTime = GetWorld()->GetTimeSeconds();
    if (const AGunnerGameMode* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
    {
        GM->PlayImpact(.22f);
    }
    if (bOnRoute && CasualtiesPerHit > 0 && Soldiers.Num() > 1)
    {
        SetSquadSize(Soldiers.Num() - CasualtiesPerHit);
    }
    ApplyHealthDelta(-Amount);

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] %s took %.0f damage -> Health %.0f"),
        *GetName(), Amount, GetHealth());
}

void APlayerFormation::Heal(float Amount)
{
    if (IsDefeated() || Amount <= 0.0f)
    {
        return;
    }

    ApplyHealthDelta(Amount);
}

void APlayerFormation::ApplyHealthDelta(float Delta)
{
    if (FMath::IsNearlyZero(Delta) || !AbilitySystemComponent || !AttributeSet)
    {
        return;
    }

    FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
    FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(
        UGunnerHealthDeltaGameplayEffect::StaticClass(), 1.0f, Context);

    if (!SpecHandle.IsValid() || !SpecHandle.Data.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[Gunner] %s failed to create HealthDelta spec"), *GetName());
        return;
    }

    SpecHandle.Data->SetSetByCallerMagnitude(
        UGunnerHealthDeltaGameplayEffect::HealthDeltaDataName, Delta);
    AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void APlayerFormation::HandleHealthChanged(const FOnAttributeChangeData& Change)
{
    if (Change.OldValue == Change.NewValue)
    {
        return;
    }
    OnHealthChanged.Broadcast(Change.OldValue, Change.NewValue);
    // 蓝图、GAS 和碰撞伤害都走相同的失败结算。
    if (Change.NewValue <= 0.f && IsDefeated())
    {
        if (AGunnerGameMode* GameMode = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
        {
            GameMode->NotifyPlayerDefeated();
        }
    }
}

bool APlayerFormation::IsDefeated() const
{
    return GetHealth() <= 0.0f;
}

float APlayerFormation::GetHealth() const
{
    return AttributeSet ? AttributeSet->GetHealth() : 0.0f;
}

float APlayerFormation::GetMaxHealth() const
{
    return AttributeSet ? AttributeSet->GetMaxHealth() : FMath::Max(1.0f, MaxHealth);
}
