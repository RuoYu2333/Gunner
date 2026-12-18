#include "GunnerGameMode.h"

#include "GunnerHUD.h"
#include "GunnerSpawner.h"
#include "GunnerZombie.h"

#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"

AGunnerGameMode::AGunnerGameMode()
{
    HUDClass = AGunnerHUD::StaticClass();
    SpawnerClass = AGunnerSpawner::StaticClass();
}

void AGunnerGameMode::BeginPlay()
{
    Super::BeginPlay();

    SetupCursorAndInput();

    // 显式统一机位：开始界面、战斗、暂停都使用关卡里摆放的相机（CameraActor_1），
    // 避免不同启动方式（PIE / 独立运行 / 预览模式）下视角不一致
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
        {
            PC->SetViewTarget(*It);
            UE_LOG(LogTemp, Warning, TEXT("[Gunner] ViewTarget -> %s"), *It->GetName());
            break;
        }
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

    // 默认停在开始界面，由 HUD 的「开始」按钮调用 StartGame；
    // 刷怪器在非 Playing 阶段不会自动出怪
    if (ShouldAutoStart())
    {
        StartGame();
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
    if (Phase != EGunnerGamePhase::MainMenu)
    {
        return;
    }

    Phase = EGunnerGamePhase::Playing;
    bPlayerDefeated = false;
    Score = 0;

    // RestartSpawning 会顺带清空旧僵尸并把波次重置到第一波
    if (Spawner.IsValid())
    {
        Spawner->RestartSpawning();
    }

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] GamePhase -> Playing"));
}

void AGunnerGameMode::PauseGame()
{
    if (Phase != EGunnerGamePhase::Playing)
    {
        return;
    }

    Phase = EGunnerGamePhase::Paused;
    UGameplayStatics::SetGamePaused(this, true);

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
    UGameplayStatics::OpenLevel(this, FName(*LevelName), true, TEXT("AutoStart=1"));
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
    if (bPlayerDefeated)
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

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Player defeated -> GameOver score=%d"), Score);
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
