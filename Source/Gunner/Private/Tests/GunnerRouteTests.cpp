#include "GunnerHUD.h"

#if !UE_BUILD_SHIPPING
#include "GunnerGameMode.h"
#include "GunnerRoute.h"
#include "GunnerSpawner.h"
#include "PlayerFormation.h"
#include "Soldier.h"
#include "WeaponComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#include "Components/DirectionalLightComponent.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGunnerChoiceTest, "Gunner.Route.Choices",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGunnerChoiceTest::RunTest(const FString& Parameters)
{
    FRouteRow Row;
    Row.Left = FRouteSide({ERouteReward::Add, -2, 3, 2});
    Row.Right = FRouteSide({ERouteReward::Multiply, 2, 2});
    TestFalse(TEXT("Divider is neutral"), Row.Covers(0.f));
    TestTrue(TEXT("Left lane active"), Row.Covers(Row.Layout.Lane));
    TestEqual(TEXT("Keep final player"), Row.Left.Result(2, 20), 1);
    TestEqual(TEXT("Negative gate"), Row.Left.Result(8, 20), 6);
    TestTrue(TEXT("Absorb first bullet"), Row.At(Row.Layout.Lane).Hit());
    TestEqual(TEXT("Half charged"), Row.Left.Value, -2);
    for (int32 i = 1; i < 10; ++i)
    {
        Row.Left.Hit();
    }
    TestEqual(TEXT("Negative becomes positive"), Row.Left.Result(5, 20), 8);
    TestFalse(TEXT("Charged gate passes fire"), Row.Left.Hit());
    TestEqual(TEXT("Other lane independent"), Row.At(-Row.Layout.Lane).Result(7, 20), 14);
    TestEqual(TEXT("Squad limit"), Row.Right.Result(17, 20), 20);
    TestEqual(TEXT("Overflow preserved for boost"), Row.Right.UncappedResult(17), 34);

    Row.Left = FRouteSide({ERouteReward::Medkit, 2});
    Row.Right = FRouteSide({ERouteReward::Power, 2});
    TestFalse(TEXT("Can dodge a drum"), Row.Covers(0.f, 95.f));
    TestTrue(TEXT("Drum in reach"), Row.Covers(-Row.Layout.Lane));
    Row.Right.Hit();
    TestFalse(TEXT("One shot remaining"), Row.Right.IsReady());
    Row.Right.Hit();
    TestTrue(TEXT("Ready to collect"), Row.Right.IsReady());
    TestFalse(TEXT("Do not double break"), Row.Right.Hit());
    TestEqual(TEXT("Other drum untouched"), Row.Left.Value, 2);
    Row.Right = FRouteSide({ERouteReward::Multiply, 3, 3});
    TestEqual(TEXT("Designer-defined limit"), Row.Right.Result(6, 8), 8);
    TestFalse(TEXT("Left drum has a gap"), Row.Covers(48.f));
    TestTrue(TEXT("Mixed right side uses gate rules"), Row.Covers(-48.f));
    Row.Layout.Divider = 50.f;
    TestFalse(TEXT("Custom gate divider"), Row.Covers(-48.f));
    FRouteChoice BadBarrel{ERouteReward::Medkit, -6, -1, 0};
    BadBarrel.Sanitize();
    TestEqual(TEXT("Minimum barrel health"), BadBarrel.Value, 1);
    TestEqual(TEXT("One hit per barrel step"), BadBarrel.ShotsPerStep, 1);
    FRouteSide WeaponCrate({ERouteReward::Weapon, 1});
    TestTrue(TEXT("Weapon crate is breakable"), WeaponCrate.Hit());
    TestTrue(TEXT("Weapon crate can be picked up"), WeaponCrate.IsReady());
    TestFalse(TEXT("Weapon crate isn't a gate"), WeaponCrate.IsGate());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGunnerEndlessTest, "Gunner.Endless.GatesAndOpening",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGunnerEndlessTest::RunTest(const FString& Parameters)
{
    const auto* Road = GetDefault<AGunnerRoute>();
    const auto& Cycle = Road->SupplyCycle;
    if (!TestTrue(TEXT("Gates and supplies are both present"), Cycle.Num() >= 2))
    {
        return false;
    }
    const auto& Difficulty = Road->GateDifficulty;
    TestEqual(TEXT("No penalty before 30 seconds"), Difficulty.StageAt(29.99f), 0);
    TestEqual(TEXT("First penalty after 30 seconds"), Difficulty.StageAt(30.f), 1);
    TestEqual(TEXT("No unbounded difficulty"), Difficulty.StageAt(36000.f), Difficulty.MaxStage);
    TestEqual(TEXT("Safe opening gate"), Difficulty.Apply(Cycle[0].Left, 0, 4.f, true).Value, 1);
    TestEqual(TEXT("Opening bonus is not repeated"), Difficulty.Apply(Cycle[0].Left, 0, 4.f).Value, -1);
    TestEqual(TEXT("More rewarding opening gate"), Difficulty.Apply(Cycle[0].Right, 0, 4.f, true).Value, -1);
    TestEqual(TEXT("Other gate can give four"), Cycle[0].Right.Limit, 4);
    for (int32 i = 0; i < Cycle.Num(); ++i)
    {
        for (const auto& Template : {Cycle[i].Left, Cycle[i].Right})
        {
            TestEqual(TEXT("Alternating gates and barrels"), Template.IsGate(), i % 2 == 0);
            TestTrue(TEXT("No recurring guaranteed weapon"), Template.Reward != ERouteReward::Weapon);
            if (!Template.IsGate())
            {
                TestEqual(TEXT("Barrels never get harder"), Difficulty.Apply(Template, 8, 120.f).Value, Template.Value);
                continue;
            }
            int32 Previous = 0;
            for (int32 Stage = 0; Stage <= Difficulty.MaxStage; ++Stage)
            {
                FRouteSide Gate(Difficulty.Apply(Template, Stage, 120.f));
                const int32 Required = Gate.HitsToGain();
                TestEqual(TEXT("Progress starts empty"), Gate.GainProgress(), 0.f);
                TestTrue(TEXT("A gain requires more hits at every stage"), Required > Previous);
                TestTrue(TEXT("Still possible with focused fire"), Required <= 120 * 6);
                for (int32 Hit = 1; Hit < Required; ++Hit)
                {
                    Gate.Hit();
                }
                TestEqual(TEXT("One hit short is neutral"), Gate.Result(5, 20), 5);
                TestEqual(TEXT("Remaining hits shown correctly"), Gate.HitsToGain(), 1);
                Gate.Hit();
                TestEqual(TEXT("First positive result"), Gate.Result(5, 20), 6);
                TestEqual(TEXT("Positive gate progress"), Gate.GainProgress(), 1.f);
                TestEqual(TEXT("A positive gate needs no further hits"), Gate.HitsToGain(), 0);
                Previous = Required;
            }
        }
    }
    FGunnerOpeningWaves Opening;
    for (const int32 Started : {0, 1, 2, 4})
    {
        FGunnerWaveConfig Wave;
        Opening.Apply(Wave, Started);
        TestEqual(TEXT("Only the opening enemies are weaker"), Wave.HealthMultiplier, Started < 2 ? .55f : 1.f);
        TestEqual(TEXT("Normal cadence returns"), Wave.SpawnInterval, Started < 2 ? 2.25f : 1.5f);
        TestEqual(TEXT("Contact damage recovers"), Wave.ContactDamageMultiplier, Started < 2 ? .5f : 1.f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGunnerWaveGrowthTest, "Gunner.Endless.WaveGrowth",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGunnerWaveGrowthTest::RunTest(const FString& Parameters)
{
    const AGunnerSpawner* Spawner = GetDefault<AGunnerSpawner>();
    TestEqual(TEXT("No final wave"), Spawner->GetWaveCount(), 0);
    FGunnerWaveConfig Previous;
    TestFalse(TEXT("Wave numbers begin at one"), Spawner->GetWaveConfig(0, Previous));
    if (!TestTrue(TEXT("First wave exists"), Spawner->GetWaveConfig(1, Previous)))
    {
        return false;
    }
    TestEqual(TEXT("Opening preparation"), Previous.StartDelay, 5.f);
    TestEqual(TEXT("First wave is gentle"), Previous.HealthMultiplier, .55f);
    for (int32 Number = 2; Number <= 1000; ++Number)
    {
        FGunnerWaveConfig Current;
        if (!Spawner->GetWaveConfig(Number, Current) || Current.ZombieCount <= Previous.ZombieCount ||
            Current.GroupSize < Previous.GroupSize || Current.HealthMultiplier <= Previous.HealthMultiplier ||
            Current.MoveSpeedMultiplier < Previous.MoveSpeedMultiplier ||
            Current.ContactDamageMultiplier < Previous.ContactDamageMultiplier || Current.SpawnInterval > Previous.SpawnInterval ||
            Current.SpawnInterval < Spawner->Growth.MinSpawnInterval || Current.StartDelay < Spawner->Growth.MinWaveDelay)
        {
            AddError(FString::Printf(TEXT("Unexpected wave regression at %d"), Number));
            return false;
        }
        if (Number == 5)
        {
            TestEqual(TEXT("Fifth wave grows beyond the fourth"), Current.ZombieCount, 9);
            TestEqual(TEXT("Four types remain in the pool"), Current.TypeWeights.Num(), 4);
            TestTrue(TEXT("More durable than the fourth wave"), Current.HealthMultiplier > 2.f);
            TestTrue(TEXT("Less time between waves"), Current.StartDelay < Previous.StartDelay);
        }
        Previous = MoveTemp(Current);
    }
    TestEqual(TEXT("Speed cap"), Previous.MoveSpeedMultiplier, Spawner->Growth.MaxSpeedMultiplier);
    TestEqual(TEXT("Group size cap"), Previous.GroupSize, Spawner->Growth.MaxGroupSize);
    TestEqual(TEXT("Last partial group"), Previous.NextGroupSize(3, 0, 24), 3);
    TestEqual(TEXT("Only two free slots"), Previous.NextGroupSize(15, 22, 24), 2);
    TestEqual(TEXT("Full bridge waits"), Previous.NextGroupSize(15, 24, 24), 0);
    TestEqual(TEXT("Unlimited capacity"), Previous.NextGroupSize(15, 24, 0), 6);
    TestEqual(TEXT("Damage cap"), Previous.ContactDamageMultiplier, Spawner->Growth.MaxDamageMultiplier);
    FGunnerWaveConfig Future;
    TestTrue(TEXT("A far wave is generated directly"), Spawner->GetWaveConfig(MAX_int32, Future));
    TestTrue(TEXT("No overflow"), FMath::IsFinite(Future.HealthMultiplier) && Future.ZombieCount > 0);
    TestTrue(TEXT("Can still query an earlier wave"), Spawner->GetWaveConfig(10, Future));
    TestEqual(TEXT("Stable count on repeat"), Future.ZombieCount, 24);
    TestEqual(TEXT("Tenth wave spawns pairs"), Future.GroupSize, 2);
    TestEqual(TEXT("Templates stay unchanged"), Spawner->Waves.Num(), 4);
    TestEqual(TEXT("Last template remains intact"), Spawner->Waves.Last().ZombieCount, 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGunnerWeaponTest, "Gunner.Weapon.Progression",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGunnerWeaponTest::RunTest(const FString& Parameters)
{
    EGunnerWeapon Tier = EGunnerWeapon::Rifle;
    for (const auto Target : {EGunnerWeapon::Shotgun, EGunnerWeapon::Flamethrower,
        EGunnerWeapon::Laser, EGunnerWeapon::Cannon, EGunnerWeapon::Cannon})
    {
        Tier = GunnerWeapon::Next(Tier);
        TestTrue(TEXT("Upgrades in order and stops at level five"), Tier == Target);
    }
    TestEqual(TEXT("Last tier"), GunnerWeapon::Level(Tier), 5);
    TestEqual(TEXT("Single pellet"), GunnerWeapon::SpreadAngle(0, 1, 15.f), 0.f);
    TestEqual(TEXT("Left pellet"), GunnerWeapon::SpreadAngle(0, 5, 15.f), -15.f);
    TestEqual(TEXT("Center pellet"), GunnerWeapon::SpreadAngle(2, 5, 15.f), 0.f);
    TestEqual(TEXT("Right pellet"), GunnerWeapon::SpreadAngle(4, 5, 15.f), 15.f);
    FGunnerBeam Beam;
    TestEqual(TEXT("Cone at half range"), Beam.WidthAt(Beam.Range / 2, true), Beam.Radius * .5f);
    TestEqual(TEXT("Laser is parallel"), Beam.WidthAt(Beam.Range / 2, false), Beam.Radius);
    FWeaponDrop Drop;
    Drop.Start = FVector(350, 1300, 0);
    Drop.Age = Drop.Duration + 1.f;
    TestEqual(TEXT("Pickup stops at player"), Drop.Position(-700.f).Y, -700.);
    return true;
}
#endif

// 用真实波次和掉落验证跨波，记录被突破的波数，不要求这条固定走位能一直存活。
void AGunnerHUD::RunGrowthTest()
{
    static int32 PreviousNumber = 0;
    static int32 PreviousCount = 0;
    static float PreviousHP = 0.f;
    static int32 LastCapture = 0;
    static bool bDone = false;
    auto* GM = ResolveGameMode();
    if (bDone || !GM || !GM->GetRoute() || !GM->GetSpawner())
    {
        return;
    }
    const auto* Spawner = GM->GetSpawner();
    const int32 Number = Spawner->GetCurrentWaveIndex() + 1;
    const float T = GM->GetRoute()->GetElapsed();
    const auto& Wave = Spawner->ActiveWave;
    const int32 Alive = Spawner->GetAliveZombieCount();
    const int32 Left = Spawner->GetEnemiesLeft();
    bool bValid = Spawner->GetWaveCount() == 0 && Left <= Wave.ZombieCount &&
        (Spawner->MaxAliveZombies <= 0 || Alive <= Spawner->MaxAliveZombies);
    if (Number != PreviousNumber)
    {
        bValid &= Number == PreviousNumber + 1 && Wave.ZombieCount > PreviousCount && Wave.HealthMultiplier > PreviousHP;
        PreviousNumber = Number;
        PreviousCount = Wave.ZombieCount;
        PreviousHP = Wave.HealthMultiplier;
    }
    if (!bValid || GM->IsPlayerDefeated() || T >= 300.f)
    {
        bDone = true;
        const bool bPass = bValid && Number >= 8 && (GM->IsPlayerDefeated() || Spawner->IsSpawning());
        UE_LOG(LogTemp, Display, TEXT("[Gunner] Growth test %s t=%.1f wave=%d kills=%d defeated=%d"),
            bPass ? TEXT("passed") : TEXT("failed"), T, Number, GM->GetKills(), GM->IsPlayerDefeated());
        FScreenshotRequest::RequestScreenshot(TEXT("Supply_WaveResult"), false, false);
        FTimerHandle End;
        GetWorldTimerManager().SetTimer(End, []() { FPlatformMisc::RequestExit(false); }, .6f, false);
    }
    else if (Number > 0 && Number % 5 == 0 && Number != LastCapture && Left <= Wave.ZombieCount * 2 / 3)
    {
        LastCapture = Number;
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Supply_Wave%02d"), Number), false, false);
    }
}

// -GunnerFlowTest runs only in a standalone process. Static state survives OpenLevel.
void AGunnerHUD::RunFlowTest()
{
    static int32 Step = 0;
    static double Next = FPlatformTime::Seconds() + .6;
    static float Frozen = 0.f;
    static FKey Held;
    AGunnerGameMode* GM = ResolveGameMode();
    APlayerController* PC = GetOwningPlayerController();
    APlayerFormation* Player = ResolvePlayerFormation();
    if (!GM || !PC || !Player || !GM->GetRoute())
    {
        return;
    }

    auto Input = [PC](const FKey& Key, EInputEvent Event)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0),
            Key, Event, FPlatformTime::Cycles64()));
    };
    const double Now = FPlatformTime::Seconds();
    if (Now < Next)
    {
        return;
    }
    if (Held.IsValid())
    {
        Input(Held, IE_Released);
        Held = FKey();
    }
    Next = Now + .36;
    const EGunnerGamePhase Phase = GM->GetGamePhase();
    const bool bPlaying = Phase == EGunnerGamePhase::Playing;
    const float T = GM->GetRoute()->GetElapsed();
    bool bPass = true;
    switch (Step)
    {
    case 0:
    {
        // 同时检查地图的灯与运行时创建的组件，避免仅凭截图漏掉优先级冲突。
        int32 Highest = -1;
        int32 Count = 0;
        int32 Total = 0;
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            TInlineComponentArray<UDirectionalLightComponent*> Lights(*It);
            for (const auto* Light : Lights)
            {
                if (It->IsHidden() || !Light->IsVisible() || !Light->IsRegistered())
                {
                    continue;
                }
                ++Total;
                if (Light->ForwardShadingPriority > Highest)
                {
                    Highest = Light->ForwardShadingPriority;
                    Count = 0;
                }
                if (Light->ForwardShadingPriority == Highest)
                {
                    ++Count;
                }
            }
        }
        UE_LOG(LogTemp, Display, TEXT("[Gunner] Directional lights=%d highest=%d winners=%d"), Total, Highest, Count);
        bPass = Phase == EGunnerGamePhase::MainMenu && Count == 1;
        Held = EKeys::Enter;
        break;
    }
    case 1:
        bPass = bPlaying && !GM->IsEndless() && Player->GetSquadSize() == Player->GetRouteInitialCount();
        Held = EKeys::A;
        break;
    case 2:
        bPass = Player->GetActorLocation().X > 25.f;
        Held = EKeys::F;
        break;
    case 3:
        bPass = Phase == EGunnerGamePhase::Paused;
        Frozen = T;
        FScreenshotRequest::RequestScreenshot(TEXT("Flow_Pause"), false, false);
        break;
    case 4:
        bPass = Frozen == T;
        Held = EKeys::F;
        break;
    case 5:
    {
        bPass = bPlaying && T > Frozen;
        // 在即将重载的世界验证运行时蓝图接口，避免改动关卡或蓝图资产。
        FRouteChoice Left, Right;
        float Distance = 0.f;
        AGunnerRoute* Road = GM->GetRoute();
        bPass &= Road->GetNextChoice(Left, Right, Distance) && Distance > 0.f;
        bPass &= !Road->SetTimeline({});
        if (auto* Spawner = GM->GetSpawner())
        {
            auto* Runner = Spawner->SpawnRouteEnemy(TEXT("Runner"), FVector(0, 1800, 0), 1.f, false);
            auto* Boss = Spawner->SpawnRouteEnemy(TEXT("Titan"), FVector(0, 1900, 0), 1.f, true);
            bPass &= Runner && Boss && Road->GetWeaponDropPercent(Runner) == 2.f && Road->GetWeaponDropPercent(Boss) == 0.f;
            if (Runner) Runner->Destroy();
            if (Boss) Boss->Destroy();
        }
        TActorIterator<ASoldier> Soldier(GetWorld());
        auto* Weapon = Soldier ? Soldier->FindComponentByClass<UWeaponComponent>() : nullptr;
        if (Weapon)
        {
            Player->SetWeaponLevels(1, 1);
            Weapon->SetFireInterval(0.5f);
            bPass &= Weapon->IsFiring() && FMath::IsNearlyEqual(Weapon->GetEffectiveFireInterval(), 0.5f / Player->GetRateScale());
            Weapon->SetAutoFire(false);
            Player->SetWeaponLevels(0, 0);
            bPass &= !Weapon->IsFiring();
            Weapon->SetAutoFire(true);
            bPass &= Weapon->IsFiring();
        }
        else
        {
            bPass = false;
        }
        Player->SetSquadSize(Player->GetSquadLimit() + 1);
        bPass &= Player->GetSquadSize() == Player->GetSquadLimit();
        GM->PauseGame();
        break;
    }
    case 6:
        Held = EKeys::R;
        break;
    case 7:
        bPass = bPlaying && !GM->IsEndless() && Player->GetSquadSize() == Player->GetRouteInitialCount() && GM->GetScore() == 0;
        GM->ReturnToMainMenu();
        break;
    case 8:
        bPass = Phase == EGunnerGamePhase::MainMenu;
        GM->StartEndless();
        Next += 1.5;
        break;
    case 9:
        bPass = bPlaying && GM->IsEndless() && GM->GetSpawner() && GM->GetSpawner()->IsSpawning() && T > 0.f && !GM->GetRoute()->GetRows().IsEmpty();
        bPass = bPass && GM->GetSpawner()->GetWaveCount() == 0 && GM->GetSpawner()->GetCurrentWaveIndex() == 0 &&
            GM->GetSpawner()->GetEnemiesLeft() == 3;
        bPass &= Player->GetSquadSize() == 1 && GM->GetRoute()->GetEndlessGateStage() == 0;
        FScreenshotRequest::RequestScreenshot(TEXT("Flow_Endless"), false, false);
        break;
    case 10:
    {
        AGunnerRoute* Road = GM->GetRoute();
        AGunnerSpawner* Spawner = GM->GetSpawner();
        FGunnerWaveConfig Preview;
        bPass &= Spawner->GetWaveConfig(20, Preview) && Preview.ZombieCount == 54;
        Spawner->bInfiniteWaves = false;
        bPass &= Spawner->GetWaveCount() == 4 && !Spawner->GetWaveConfig(5, Preview);
        for (const auto& Type : Spawner->ZombieTypes)
        {
            auto* Enemy = Spawner->SpawnRouteEnemy(Type.TypeId, FVector(0, 1800, 0), 1.f, false);
            bPass &= Enemy && Road->GetWeaponDropPercent(Enemy) == Type.WeaponDropPercent;
            if (!Enemy)
            {
                continue;
            }
            Road->EndlessDropMultiplier = 0.f;
            Road->EnemyKilled(Enemy);
            bPass &= Road->GetDrops().IsEmpty();
            Enemy->Destroy();
            Road->EndlessDropMultiplier = 1.f;
        }
        auto* Titan = Spawner->SpawnRouteEnemy(TEXT("Titan"), FVector(0, 1800, 0), 1.f, false);
        if (Titan)
        {
            bPass &= Road->GetWeaponDropPercent(Titan) == 12.f;
            Road->EndlessDropMultiplier = 100.f;
            bPass &= Road->GetWeaponDropPercent(Titan) == 100.f;
            Road->EnemyKilled(Titan);
            bPass &= Road->GetDrops().Num() == 1;
            Player->SetWeaponType(EGunnerWeapon::Cannon);
            bPass &= Road->GetWeaponDropPercent(Titan) == 0.f;
            Road->EnemyKilled(Titan);
            bPass &= Road->GetDrops().Num() == 1;
        }
        else
        {
            bPass = false;
        }
        GM->RestartGame();
        break;
    }
    case 11:
        bPass = bPlaying && GM->IsEndless() && T < 1.f && Player->GetWeaponType() == Player->InitialWeapon;
        bPass &= Player->GetSquadSize() == 1 && GM->GetRoute()->GetDrops().IsEmpty() &&
            GM->GetRoute()->GetEndlessGateStage() == 0 && GM->GetRoute()->EndlessDropMultiplier == 1.f;
        bPass = bPass && GM->GetSpawner() && GM->GetSpawner()->GetCurrentWaveIndex() == 0 &&
            GM->GetSpawner()->GetWaveCount() == 0 && GM->GetSpawner()->GetEnemiesLeft() == 3;
        break;
    default:
        UE_LOG(LogTemp, Display, TEXT("[Gunner] Flow test passed"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (!bPass)
    {
        UE_LOG(LogTemp, Error, TEXT("[Gunner] Flow test failed step=%d phase=%d t=%.2f"), Step, int32(Phase), T);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (Held.IsValid())
    {
        Input(Held, IE_Pressed);
    }
    ++Step;
}
#endif
