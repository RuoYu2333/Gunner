#include "GunnerGameMode.h"

#include "GunnerHUD.h"
#include "GunnerSpawner.h"
#include "GunnerRoute.h"
#include "GunnerZombie.h"
#include "PlayerFormation.h"

#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundWave.h"
#include "UObject/ConstructorHelpers.h"

AGunnerGameMode::AGunnerGameMode()
{
    HUDClass = AGunnerHUD::StaticClass();
    DefaultPawnClass = nullptr; // 地图已有 BP_PlayerFormation，避免默认球体挡在路上。
    SpawnerClass = AGunnerSpawner::StaticClass();
    RouteClass = AGunnerRoute::StaticClass();
    static ConstructorHelpers::FObjectFinder<USoundWave> PulseAsset(TEXT("/Game/Audio/SFX/S_Pulse.S_Pulse"));
    static ConstructorHelpers::FObjectFinder<USoundWave> CollectAsset(TEXT("/Game/Audio/SFX/S_Collect.S_Collect"));
    static ConstructorHelpers::FObjectFinder<USoundWave> ImpactAsset(TEXT("/Game/Audio/SFX/S_Break.S_Break"));
    Pulse = PulseAsset.Object;
    Collect = CollectAsset.Object;
    Impact = ImpactAsset.Object;
}

void AGunnerGameMode::PlayVolley()
{
    // 同一次齐射仅播放一声，扩编后响度不随人数相乘。
    const float Time = GetWorld()->GetTimeSeconds();
    if (Pulse && VolleyVolume > 0.f && Time >= NextVolley)
    {
        NextVolley = Time + FMath::Max(0.f, VolleyCooldown);
        UGameplayStatics::PlaySound2D(this, Pulse, VolleyVolume, FMath::Max(0.1f, FMath::FRandRange(float(VolleyPitch.X), float(VolleyPitch.Y))));
    }
}

void AGunnerGameMode::PlayPickup() const
{
    if (Collect && PickupVolume > 0.f)
    {
        UGameplayStatics::PlaySound2D(this, Collect, PickupVolume);
    }
}

void AGunnerGameMode::PlayImpact(float Volume) const
{
    if (Impact && ImpactVolumeScale > 0.f)
    {
        UGameplayStatics::PlaySound2D(this, Impact, Volume * ImpactVolumeScale);
    }
}

void AGunnerGameMode::BeginPlay()
{
    SetupCursorAndInput();

    // 只在运行时布置桥面，地图和相机资产仍可在编辑器独立调整。
    Route = GetWorld()->SpawnActor<AGunnerRoute>(RouteClass ? RouteClass.Get() : AGunnerRoute::StaticClass());
    ACameraActor* Camera = Cast<ACameraActor>(UGameplayStatics::GetActorOfClass(this, ACameraActor::StaticClass()));
    if (Camera)
    {
        if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        {
            PC->SetViewTarget(Camera);
        }
    }
    if (Route)
    {
        Route->PrepareBridge(Camera);
    }

    // 关卡里已经摆了 Spawner（比如手动放置的蓝图子类）就复用，否则自动创建一个
    for (TActorIterator<AGunnerSpawner> It(GetWorld()); It; ++It)
    {
        Spawner = *It;
        break;
    }

    if (!Spawner.IsValid())
    {
        UClass* ClassToSpawn = SpawnerClass.Get()
            ? SpawnerClass.Get()
            : AGunnerSpawner::StaticClass();

        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        Spawner = GetWorld()->SpawnActor<AGunnerSpawner>(
            ClassToSpawn, FVector::ZeroVector, FRotator::ZeroRotator, SpawnParams);
    }

    // 此处触发蓝图的 Event BeginPlay，允许在自动开局前访问路线、设置时间表和绑定事件。
    Super::BeginPlay();

    // 默认停在开始界面，由 HUD 的「开始」按钮调用 StartGame；
    // 刷怪器在非 Playing 阶段不会自动出怪
    if (ShouldAutoStart())
    {
        const bool bFromMenu = UGameplayStatics::HasOption(OptionsString, TEXT("AutoStart"));
        BeginMatch(bFromMenu ? UGameplayStatics::HasOption(OptionsString, TEXT("Endless")) :
            FParse::Param(FCommandLine::Get(), TEXT("GunnerEndless")) ||
            FParse::Param(FCommandLine::Get(), TEXT("GunnerWaveShot")));
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] GameMode %s spawner=%s class=%s phase=%d"),
        *GetName(),
        Spawner.IsValid() ? *Spawner->GetName() : TEXT("null"),
        Spawner.IsValid() ? *Spawner->GetClass()->GetName() : TEXT("null"),
        static_cast<int32>(Phase));
}

void AGunnerGameMode::StartGame()
{
    BeginMatch(false);
}

void AGunnerGameMode::StartEndless()
{
    BeginMatch(true);
}

void AGunnerGameMode::BeginMatch(bool bInEndless)
{
    if (Phase != EGunnerGamePhase::MainMenu)
    {
        return;
    }

    Phase = EGunnerGamePhase::Playing;
    bPlayerDefeated = false;
    Score = 0;
    Kills = 0;
    bEndless = bInEndless || !Route;

    if (!bEndless)
    {
        Route->StartRoute(Spawner.Get());
    }
    else
    {
        if (Route)
        {
            Route->StartEndlessSupplies(Spawner.Get());
        }
        if (Spawner.IsValid() && Spawner->bAutoStart)
        {
            Spawner->RestartSpawning();
        }
    }

    OnPhaseChanged.Broadcast(Phase);
    UE_LOG(LogTemp, Warning, TEXT("[Gunner] GamePhase -> Playing"));
}

void AGunnerGameMode::PauseGame()
{
    if (Phase != EGunnerGamePhase::Playing)
    {
        return;
    }

    Phase = EGunnerGamePhase::Paused;
    if (APlayerFormation* Player = Cast<APlayerFormation>(
        UGameplayStatics::GetActorOfClass(this, APlayerFormation::StaticClass())))
    {
        Player->CancelDrag();
    }
    UGameplayStatics::SetGamePaused(this, true);

    OnPhaseChanged.Broadcast(Phase);
    UE_LOG(LogTemp, Warning, TEXT("[Gunner] GamePhase -> Paused (paused=%d)"),
        UGameplayStatics::IsGamePaused(this) ? 1 : 0);
}

void AGunnerGameMode::ResumeGame()
{
    if (Phase != EGunnerGamePhase::Paused)
    {
        return;
    }

    Phase = EGunnerGamePhase::Playing;
    UGameplayStatics::SetGamePaused(this, false);

    OnPhaseChanged.Broadcast(Phase);
    UE_LOG(LogTemp, Warning, TEXT("[Gunner] GamePhase -> Playing (resumed)"));
}

void AGunnerGameMode::RestartGame()
{
    const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
    if (LevelName.IsEmpty())
    {
        return;
    }

    // 暂停状态下重开也要先解除暂停，避免旧世界的暂停标记影响切关流程
    if (UGameplayStatics::IsGamePaused(this))
    {
        UGameplayStatics::SetGamePaused(this, false);
    }

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] RestartGame -> reload %s"), *LevelName);

    // 带 AutoStart=1 重载：新关卡的 GameMode 在 BeginPlay 里直接进入 Playing，不再停在开始界面
    UGameplayStatics::OpenLevel(this, FName(*LevelName), true,
        bEndless ? TEXT("AutoStart=1?Endless") : TEXT("AutoStart=1"));
}

void AGunnerGameMode::ReturnToMainMenu()
{
    const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
    if (LevelName.IsEmpty())
    {
        return;
    }

    // 暂停状态下返回也要先解除暂停，否则新关卡的计时可能受影响
    if (UGameplayStatics::IsGamePaused(this))
    {
        UGameplayStatics::SetGamePaused(this, false);
    }

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] ReturnToMainMenu -> reload %s"), *LevelName);

    // AutoStart=0 显式关闭自动开始：即使命令行带了 -GunnerAutoStart，
    // 从暂停/结算界面返回主菜单时也必须停在开始界面
    UGameplayStatics::OpenLevel(this, FName(*LevelName), true, TEXT("AutoStart=0"));
}

void AGunnerGameMode::QuitGame()
{
    UE_LOG(LogTemp, Warning, TEXT("[Gunner] QuitGame requested"));

    if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
    {
        UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
        return;
    }

    FPlatformMisc::RequestExit(false);
}

void AGunnerGameMode::NotifyPlayerDefeated()
{
    if (bPlayerDefeated || Phase == EGunnerGamePhase::Victory)
    {
        return;
    }

    bPlayerDefeated = true;
    Phase = EGunnerGamePhase::GameOver;

    // 结算后不再出怪；场上僵尸在各自 Tick 里因目标 IsDefeated 而停住
    if (Spawner.IsValid())
    {
        Spawner->StopSpawning();
    }

    OnPhaseChanged.Broadcast(Phase);
    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Player defeated -> GameOver score=%d"), Score);
}

void AGunnerGameMode::FinishRoute()
{
    if (Phase == EGunnerGamePhase::Playing && !bEndless)
    {
        Phase = EGunnerGamePhase::Victory;
        OnPhaseChanged.Broadcast(Phase);
        PlayImpact(.5f);
        PlayPickup();
        UE_LOG(LogTemp, Display, TEXT("[Gunner] Victory kills=%d score=%d"), Kills, Score);
    }
}

void AGunnerGameMode::NotifyZombieKilled(AGunnerZombie* Zombie)
{
    if (Phase != EGunnerGamePhase::Playing)
    {
        return;
    }

    // 积分按僵尸原型配置结算（Basic 10 / Enhanced 30 / Runner 25 / Titan 50）；未配置时退回 ScorePerKill
    const int32 Points = Zombie ? Zombie->GetScoreValue() : ScorePerKill;
    Score += FMath::Max(0, Points);
    ++Kills;
    if (Route && Zombie)
    {
        Route->EnemyKilled(Zombie);
    }
    OnScoreChanged.Broadcast(Score, Kills);

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Zombie %s[%s] killed score=+%d total=%d"),
        Zombie ? *Zombie->GetName() : TEXT("null"),
        Zombie ? *Zombie->GetTypeId().ToString() : TEXT("null"),
        Points, Score);
}

void AGunnerGameMode::SetupCursorAndInput()
{
    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (!PC)
    {
        return;
    }

    // 显示鼠标光标，允许鼠标在视口内自由移动并点击 Canvas 按钮
    // 暂停期间 PlayerController 的最简 Tick 仍会调用 TickPlayerInput，HUD 又在暂停时继续 Tick，
    // 所以暂停界面的鼠标/键盘轮询不依赖 bShouldPerformFullTickWhenPaused
    PC->bShowMouseCursor = true;

    FInputModeGameAndUI InputMode;
    InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    InputMode.SetHideCursorDuringCapture(false);
    PC->SetInputMode(InputMode);
}

bool AGunnerGameMode::ShouldAutoStart() const
{
    // 关卡参数优先：RestartGame 传 AutoStart=1 直接开战，ReturnToMainMenu 传 AutoStart=0 强制回开始界面
    int32 AutoStartValue = 0;
    if (FParse::Value(*OptionsString, TEXT("AutoStart="), AutoStartValue))
    {
        return AutoStartValue != 0;
    }

    // 命令行独立运行调试用：-GunnerAutoStart（只影响不带 AutoStart 参数的加载）
    return FParse::Param(FCommandLine::Get(), TEXT("GunnerAutoStart"));
}
