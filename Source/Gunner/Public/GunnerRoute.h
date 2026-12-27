#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunnerWeapon.h"
#include "GunnerRoute.generated.h"

class ACameraActor;
class AGunnerSpawner;
class AGunnerZombie;
class APlayerFormation;
class UMaterialInterface;
class UStaticMesh;

UENUM(BlueprintType)
enum class ERouteReward : uint8
{
    Add UMETA(DisplayName = "加减人数"),
    Multiply UMETA(DisplayName = "人数倍增"),
    Power UMETA(DisplayName = "威力桶"),
    Rapid UMETA(DisplayName = "射速桶"),
    Medkit UMETA(DisplayName = "治疗桶"),
    Weapon UMETA(DisplayName = "武器升级桶")
};

/** 数字门的数值是人数变化或倍数。物资桶的数值是击破需要的命中数。 */
USTRUCT(BlueprintType)
struct GUNNER_API FRouteChoice
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "类型"))
    ERouteReward Reward = ERouteReward::Add;

    // 加减门可填负数，倍增门至少为 1，物资桶填正整数。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "初始数值", ClampMin = "-999", ClampMax = "999"))
    int32 Value = 0;

    // 小于或等于初始数值时，这扇门不会再吸收子弹。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "门数值上限", ClampMin = "-999", ClampMax = "999", EditCondition = "Reward == ERouteReward::Add || Reward == ERouteReward::Multiply", EditConditionHides))
    int32 Limit = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "数值每加一需要命中", ClampMin = "1", ClampMax = "1000", EditCondition = "Reward == ERouteReward::Add || Reward == ERouteReward::Multiply", EditConditionHides))
    int32 ShotsPerStep = 1;

    void Sanitize();
    bool IsGate() const { return Reward == ERouteReward::Add || Reward == ERouteReward::Multiply; }
    bool IsReady() const { return IsGate() ? Value >= Limit : Value <= 0; }
    int32 UncappedResult(int32 Size) const;
    int32 Result(int32 Size, int32 MaxSize) const;
    const TCHAR* Label() const;
};

UENUM(BlueprintType)
enum class ERouteCueKind : uint8
{
    Choice UMETA(DisplayName = "左右选择"),
    EnemyPack UMETA(DisplayName = "敌群")
};

/** 时间是出现时刻，单位为秒。左右可以混排数字门和物资桶。 */
USTRUCT(BlueprintType)
struct GUNNER_API FRouteCue
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "出现时间（秒）", ClampMin = "0"))
    float Time = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "事件类型"))
    ERouteCueKind Kind = ERouteCueKind::Choice;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "左侧", EditCondition = "Kind == ERouteCueKind::Choice", EditConditionHides))
    FRouteChoice Left;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "右侧", EditCondition = "Kind == ERouteCueKind::Choice", EditConditionHides))
    FRouteChoice Right;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "列数", ClampMin = "1", ClampMax = "16", EditCondition = "Kind == ERouteCueKind::EnemyPack", EditConditionHides))
    int32 Columns = 4;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "排数", ClampMin = "1", ClampMax = "16", EditCondition = "Kind == ERouteCueKind::EnemyPack", EditConditionHides))
    int32 Depth = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "横向偏移（左为正）", EditCondition = "Kind == ERouteCueKind::EnemyPack", EditConditionHides))
    float Offset = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "血量倍率", ClampMin = "0.01", EditCondition = "Kind == ERouteCueKind::EnemyPack", EditConditionHides))
    float Health = 1.f;

    // 填写刷怪器的 TypeId，例如 Runner。留空使用按时间混编的默认规则。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "指定敌人类型", EditCondition = "Kind == ERouteCueKind::EnemyPack", EditConditionHides))
    FName EnemyType = NAME_None;
};

/** 两侧交互物使用同一套渲染、射击、拾取和 HUD 判定参数。 */
USTRUCT(BlueprintType)
struct GUNNER_API FRouteLayout
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "左右中心距桥中线", ClampMin = "120", ClampMax = "300"))
    float Lane = 285.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "门中央空隙半宽", ClampMin = "0", ClampMax = "100"))
    float Divider = 25.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "物资桶判定半径", ClampMin = "10", ClampMax = "200"))
    float BarrelRadius = 110.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "拾取时编队宽度系数", ClampMin = "0", ClampMax = "1"))
    float PickupWidthScale = 0.45f;

    float GatePostOffset() const { return Lane - Divider + 11.f; }
};

// 以下仅保存正在移动的交互物状态，开枪和领取奖励不会修改蓝图时间表。
struct FRouteSide : FRouteChoice
{
    explicit FRouteSide(const FRouteChoice& Choice = {}) : FRouteChoice(Choice), InitialValue(Choice.Value) {}
    int32 InitialValue;
    int32 Hits = 0;
    float FlashUntil = 0.f;
    bool Hit();
    int32 HitsToGain() const
    {
        const int32 Target = Reward == ERouteReward::Multiply ? 2 : 1;
        return IsGate() && Limit >= Target ? FMath::Max(0, (Target - Value) * ShotsPerStep - Hits) : 0;
    }
    float GainProgress() const
    {
        const int32 Applied = (Value - InitialValue) * ShotsPerStep + Hits;
        return float(Applied) / FMath::Max(1, Applied + HitsToGain());
    }
};

struct FRouteRow
{
    float Y = 0.f;
    float PreviousY = 0.f;
    FRouteSide Left;
    FRouteSide Right;
    FRouteLayout Layout;
    TWeakObjectPtr<USceneComponent> Props[2];
    FRouteSide& At(float X) { return X > 0.f ? Left : Right; }
    bool Covers(float X, float ExtraWidth = 0.f) const
    {
        const FRouteSide& Side = X > 0.f ? Left : Right;
        const float AbsX = FMath::Abs(X);
        return Side.IsGate() ? AbsX > Layout.Divider && AbsX <= 2 * Layout.Lane - Layout.Divider + 22.f :
            FMath::Abs(AbsX - Layout.Lane) <= Layout.BarrelRadius + ExtraWidth;
    }
};

/** 无尽模式的左右选择。数字门、物资桶可以放在同一排。 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerSupplyPair
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "左侧"))
    FRouteChoice Left = { ERouteReward::Power, 6 };

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route", meta = (DisplayName = "右侧"))
    FRouteChoice Right = { ERouteReward::Rapid, 6 };
};

/** 门出现时确定难度。只影响无尽模式的新门，不会改变已经在路上的数值。 */
USTRUCT(BlueprintType)
struct GUNNER_API FGunnerEndlessGateDifficulty
{
    GENERATED_BODY()

    // 只在首排出现时给可射击的加减门增加初值，循环回来后不重复赠送。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (DisplayName = "首排加减门额外人数", ClampMin = "0", ClampMax = "99"))
    int32 OpeningBonus = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (DisplayName = "每次加难间隔（秒）", ClampMin = "1"))
    float SecondsPerStage = 30.f;

    // 设为 0 保留所有模板的初始难度。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (DisplayName = "最大加难次数", ClampMin = "0", ClampMax = "100"))
    int32 MaxStage = 8;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (DisplayName = "每次降低门初值", ClampMin = "0", ClampMax = "99"))
    int32 PenaltyPerStage = 1;

    // 用出门时的全队火力折算每格所需的命中次数。设为 0 时只使用模板命中数。
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Difficulty", meta = (DisplayName = "每次增加每格集火秒数", ClampMin = "0", ClampMax = "1"))
    float FocusTimePerStage = .05f;

    int32 StageAt(float Seconds) const;
    FRouteChoice Apply(FRouteChoice Choice, int32 Stage, float HitsPerSecond, bool bFirst = false) const;
};

struct FWeaponDrop
{
    FVector Start;
    float Age = 0.f;
    float Duration = 1.f;

    FVector Position(float EndY) const
    {
        const float T = FMath::Clamp(Age / Duration, 0.f, 1.f);
        return FVector(Start.X, FMath::Lerp(float(Start.Y), EndY, T), Start.Z + 60.f + 65.f * FMath::Sin(T * PI));
    }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGunnerDropEvent, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGunnerCueEvent, int32, Index, const FRouteCue&, Cue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FGunnerCrossingEvent, bool, bLeft, const FRouteChoice&, Choice, bool, bCollected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGunnerBossEvent, AGunnerZombie*, Boss);

/** 两种模式共享桥面、可射击道具及掉落。无尽模式由刷怪器独立驱动波次。 */
UCLASS(Blueprintable)
class GUNNER_API AGunnerRoute : public AActor
{
    GENERATED_BODY()
public:
    AGunnerRoute();
    virtual void Tick(float DeltaSeconds) override;
    void PrepareBridge(ACameraActor* Camera);
    void StartRoute(AGunnerSpawner* InSpawner);
    bool TryHit(const FVector& Start, const FVector& End);
    void HitWithBeam(const FVector& Start, const FGunnerBeam& Beam, EGunnerWeapon Type);
    void StartEndlessSupplies(AGunnerSpawner* InSpawner);
    void EnemyKilled(AGunnerZombie* Enemy);
    const TArray<FWeaponDrop>& GetDrops() const { return Drops; }
    float GetPickupY() const { return Origin.Y + PickupDistance; }
    bool CanCatch(float X) const;

    // 按数组循环投放，清空可关闭补给。可设置门或物资桶。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|无尽补给", meta = (DisplayName = "无尽补给循环"))
    TArray<FGunnerSupplyPair> SupplyCycle;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|无尽补给", meta = (DisplayName = "首次投放时间（秒）", ClampMin = "0"))
    float FirstSupplyTime = 0.7f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|无尽补给", meta = (DisplayName = "投放间隔（秒）", ClampMin = "1"))
    float SupplyInterval = 8.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|无尽补给", meta = (DisplayName = "数字门难度"))
    FGunnerEndlessGateDifficulty GateDifficulty;

    UFUNCTION(BlueprintPure, Category = "Route")
    int32 GetEndlessGateStage() const { return GateDifficulty.StageAt(Elapsed); }

    // 乘以刷怪器中每种敌人的基础掉率，设为 0 关闭该模式的击杀掉落。
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|武器掉落", meta = (DisplayName = "无尽掉率倍率", ClampMin = "0"))
    float EndlessDropMultiplier = 1.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|武器掉落", meta = (DisplayName = "突围掉率倍率", ClampMin = "0"))
    float RouteDropMultiplier = .5f;

    UFUNCTION(BlueprintPure, Category = "Route")
    float GetWeaponDropPercent(const AGunnerZombie* Enemy) const;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|武器掉落", meta = (DisplayName = "武器掉落移动速度", ClampMin = "1"))
    float DropSpeed = 430.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|武器掉落", meta = (DisplayName = "最短接取时间（秒）", ClampMin = "0.2"))
    float MinCatchTime = 1.65f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|武器掉落", meta = (DisplayName = "武器拾取半径", ClampMin = "1"))
    float DropRadius = 105.f;

    UPROPERTY(BlueprintAssignable, Category = "Route|Events")
    FGunnerDropEvent OnWeaponDropped;

    UFUNCTION(BlueprintCallable, Category = "Route")
    void DropWeapon(FVector WorldLocation);

    UFUNCTION(BlueprintPure, Category = "Route")
    bool GetNearestWeaponDrop(FVector& Location, float& SecondsRemaining) const;


    // 开局按时间稳定排序。同一时刻按数组顺序执行，新增条目无需手动排序。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|路线", meta = (DisplayName = "关卡时间表", TitleProperty = "{Time} s   {Kind}"))
    TArray<FRouteCue> Timeline;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|路线", meta = (DisplayName = "桥面与道具速度（厘米/秒）", ClampMin = "1"))
    float ScrollSpeed = 420.f;

    // 仅在第一条事件为左右选择时使用，最大为常规出现距离。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|路线", meta = (DisplayName = "首行出现距离", ClampMin = "1"))
    float FirstRowDistance = 1630.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|路线", meta = (DisplayName = "常规出现距离", ClampMin = "1"))
    float SpawnDistance = 2630.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|路线", meta = (DisplayName = "提前结算距离", ClampMin = "0"))
    float PickupDistance = 75.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|路线", meta = (DisplayName = "交互区域"))
    FRouteLayout Layout;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|敌群", meta = (DisplayName = "敌群间距（X 列 / Y 排）", ClampMin = "1"))
    FVector2D EnemySpacing = FVector2D(176.f, 200.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|敌群", meta = (DisplayName = "交错偏移（X / Y）"))
    FVector2D EnemyStagger = FVector2D(24.f, 52.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|敌群", meta = (DisplayName = "混编加入疾行者时间", ClampMin = "0"))
    float RunnerTime = 10.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|敌群", meta = (DisplayName = "混编加入强化型时间", ClampMin = "0"))
    float EnhancedTime = 16.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|敌群", meta = (DisplayName = "混编加入巨型时间", ClampMin = "0"))
    float TitanTime = 25.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领", meta = (DisplayName = "首领登场时间（秒）", ClampMin = "0"))
    float BossTime = 57.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领", meta = (DisplayName = "首领原型 ID"))
    FName BossType = TEXT("Titan");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领", meta = (DisplayName = "首领出现距离", ClampMin = "1"))
    float BossDistance = 2750.f;

    // 乘以刷怪器中所选原型的血量。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|首领", meta = (DisplayName = "首领血量倍率", ClampMin = "0.01"))
    float BossHealthScale = 29.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "治疗量", ClampMin = "0"))
    float MedkitHeal = 40.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "撞桶伤害", ClampMin = "0"))
    float BarrelDamage = 15.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "爆发伤害倍率", ClampMin = "1"))
    float BoostMultiplier = 1.6f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "爆发基础时长", ClampMin = "0"))
    float BoostBaseSeconds = 1.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "每名溢出队员增加秒数", ClampMin = "0"))
    float BoostSecondsPerSoldier = 0.6f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "爆发时长上限", ClampMin = "0"))
    float MaxBoostSeconds = 8.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "结算提示时长", ClampMin = "0"))
    float MessageDuration = 1.35f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Gunner|交互", meta = (DisplayName = "命中闪烁时长", ClampMin = "0"))
    float HitFlashDuration = 0.09f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|镜头", meta = (DisplayName = "使用桥面镜头"))
    bool bOverrideCamera = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|镜头", meta = (DisplayName = "镜头位置", EditCondition = "bOverrideCamera", EditConditionHides))
    FVector CameraLocation = FVector(0.f, -2040.f, 2600.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|镜头", meta = (DisplayName = "镜头旋转", EditCondition = "bOverrideCamera", EditConditionHides))
    FRotator CameraRotation = FRotator(-52.f, 90.f, 0.f);

    // 大于 1 放大画面。视野会根据窗口宽高比自动调整。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|镜头", meta = (DisplayName = "镜头缩放", ClampMin = "0.25", ClampMax = "4", EditCondition = "bOverrideCamera", EditConditionHides))
    float CameraZoom = 1.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "调整地图主光方向和亮度"))
    bool bAdjustKeyLight = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "主光旋转", EditCondition = "bAdjustKeyLight", EditConditionHides))
    FRotator KeyRotation = FRotator(-57.f, 24.f, 0.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "地图主光强度倍率", ClampMin = "0", EditCondition = "bAdjustKeyLight", EditConditionHides))
    float KeyIntensityScale = 0.72f;

    // 保留地图中更高的优先级，补光固定为 0。
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "主光最低前向着色优先级", ClampMin = "1"))
    int32 KeyPriority = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "启用桥面补光"))
    bool bEnableFillLight = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "补光旋转", EditCondition = "bEnableFillLight", EditConditionHides))
    FRotator FillRotation = FRotator(-38.f, 120.f, 0.f);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "补光强度", ClampMin = "0", EditCondition = "bEnableFillLight", EditConditionHides))
    float FillIntensity = 1.65f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gunner|灯光", meta = (DisplayName = "补光颜色", EditCondition = "bEnableFillLight", EditConditionHides))
    FLinearColor FillColor = FLinearColor(0.70f, 0.86f, 1.f);

    UPROPERTY(BlueprintAssignable, Category = "Route|Events")
    FGunnerCueEvent OnCueStarted;

    UPROPERTY(BlueprintAssignable, Category = "Route|Events")
    FGunnerCrossingEvent OnChoiceResolved;

    UPROPERTY(BlueprintAssignable, Category = "Route|Events")
    FGunnerBossEvent OnBossSpawned;

    // 可在主菜单动态替换整张时间表，开始战斗后返回 false。
    UFUNCTION(BlueprintCallable, Category = "Route")
    bool SetTimeline(const TArray<FRouteCue>& NewTimeline);

    // 自定义 HUD 可读取最近一行的实时数值。Distance 是距离领取位置的厘米数。
    UFUNCTION(BlueprintPure, Category = "Route")
    bool GetNextChoice(FRouteChoice& Left, FRouteChoice& Right, float& Distance) const;

    UFUNCTION(BlueprintPure, Category = "Route")
    float GetProgress() const { return BossTime > 0.f ? FMath::Clamp(Elapsed / BossTime, 0.f, 1.f) : 1.f; }

    const TArray<FRouteRow>& GetRows() const { return Rows; }

    UFUNCTION(BlueprintPure, Category = "Route")
    float GetElapsed() const { return Elapsed; }

    UFUNCTION(BlueprintPure, Category = "Route")
    AGunnerZombie* GetBoss() const;

    UFUNCTION(BlueprintPure, Category = "Route")
    FString GetMessage() const { return Message; }

    UFUNCTION(BlueprintPure, Category = "Route")
    float GetMessageTime() const { return MessageUntil - Elapsed; }

    UFUNCTION(BlueprintPure, Category = "Route")
    bool IsWarning() const { return bWarning; }

    UFUNCTION(BlueprintPure, Category = "Route")
    float GetBoostSeconds() const { return FMath::Max(0.f, BoostUntil - Elapsed); }
    float GetFloor() const { return Origin.Z; }

private:
    void BuildDefaultTimeline();
    void AddEndlessRow(const FGunnerSupplyPair& Pair, bool bFirst);
    void AddChoiceRow(FRouteChoice Left, FRouteChoice Right, bool bFirst);
    bool Strike(FRouteRow& Row, bool bLeft, int32 Hits);
    void UpdateDrops(float DeltaSeconds);
    void GrantWeapon();
    TArray<FWeaponDrop> Drops;
    int32 SupplyIndex = 0;
    float NextSupply = 0.f;
    void PrepareLighting();
    void SpawnEvent(int32 Index);
    TArray<FRouteCue> ActiveTimeline;
    void ResolveRow(FRouteRow& Row);
    void Announce(FString Text, bool bAlert = false);
    TWeakObjectPtr<APlayerFormation> Squad;
    TWeakObjectPtr<AGunnerSpawner> Spawner;
    TWeakObjectPtr<AGunnerZombie> Boss;
    FVector Origin = FVector::ZeroVector;
    TArray<FRouteRow> Rows;
    int32 NextEvent = 0;
    float Elapsed = 0.f;
    float MessageUntil = 0.f;
    float BoostUntil = 0.f;
    FString Message;
    bool bWarning = false;

    // 场景渲染在 GunnerBridge.cpp。共用网格、材质和循环移动的实例组。
    void UpdateCamera();
    void ScrollBridge(float Distance);
    void BuildProps(FRouteRow& Row);
    void ClearProps(FRouteRow& Row);
    UMaterialInterface* Paint(FColor Color);

    UPROPERTY()
    TObjectPtr<UStaticMesh> Cube;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Drum;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Plane;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Asphalt;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY()
    TMap<FColor, TObjectPtr<UMaterialInterface>> Paints;
    UPROPERTY()
    TObjectPtr<USceneComponent> Track;
    TWeakObjectPtr<ACameraActor> BridgeCamera;
    float LastAspect = 0.f;
    float Travel = 0.f;
};
