#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GunnerGameMode.generated.h"

class AGunnerSpawner;
class AGunnerZombie;

UENUM(BlueprintType)
enum class EGunnerGamePhase : uint8
{
    MainMenu,
    Playing,
    Paused,
    GameOver,
};

UCLASS()
class GUNNER_API AGunnerGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AGunnerGameMode();

    virtual void BeginPlay() override;

    // 开始界面点「开始」：进入战斗并让刷怪器从第一波开始
    UFUNCTION(BlueprintCallable, Category = "Game")
    void StartGame();

    // 战斗中点「暂停」或按暂停键（PC: F / Android: 返回）：冻结关卡时间（僵尸、子弹、刷怪计时全部停住）
    UFUNCTION(BlueprintCallable, Category = "Game")
    void PauseGame();

    // 暂停界面点「继续」或再按一次暂停键（PC: F / Android: 返回）：恢复关卡运行
    UFUNCTION(BlueprintCallable, Category = "Game")
    void ResumeGame();

    // 结束界面点「重新开始」：带 AutoStart 重新加载当前关卡，直接进入战斗
    UFUNCTION(BlueprintCallable, Category = "Game")
    void RestartGame();

    // 暂停界面 / 结束界面点「退出」：重载当前关卡并停在开始界面（不退出程序）
    UFUNCTION(BlueprintCallable, Category = "Game")
    void ReturnToMainMenu();

    // 开始界面的「退出」：真正退出程序
    UFUNCTION(BlueprintCallable, Category = "Game")
    void QuitGame();

    // 由编队血量归零时调用，只生效一次
    void NotifyPlayerDefeated();

    // 僵尸被子弹击杀时调用，仅 Playing 阶段计分
    void NotifyZombieKilled(AGunnerZombie* Zombie);

    UFUNCTION(BlueprintPure, Category = "Game")
    EGunnerGamePhase GetGamePhase() const { return Phase; }

    UFUNCTION(BlueprintPure, Category = "Game")
    bool IsPlayerDefeated() const { return bPlayerDefeated; }

    UFUNCTION(BlueprintPure, Category = "Game")
    int32 GetScore() const { return Score; }

    // 兼容旧路径（僵尸未走原型系统时的兜底）的每击杀得分；原型僵尸按各自 ScoreValue 计分
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Rules", meta = (ClampMin = "0"))
    int32 ScorePerKill = 10;

    // 当前刷怪器：关卡里预放置的优先，否则按 SpawnerClass 自动生成
    UFUNCTION(BlueprintPure, Category = "Spawn")
    AGunnerSpawner* GetSpawner() const { return Spawner.Get(); }

    // 关卡里没有预放置 Spawner 时自动生成的类，可换成 Spawner 蓝图子类
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Spawn")
    TSubclassOf<AGunnerSpawner> SpawnerClass;

private:
    bool bPlayerDefeated = false;
    EGunnerGamePhase Phase = EGunnerGamePhase::MainMenu;
    int32 Score = 0;

    TWeakObjectPtr<AGunnerSpawner> Spawner;

    // 显示鼠标光标并切到 Game+UI 输入模式，保证 Canvas 按钮可点击
    void SetupCursorAndInput();

    // 带 ?AutoStart=1 重载关卡或命令行 -GunnerAutoStart 时跳过开始界面
    bool ShouldAutoStart() const;
};
