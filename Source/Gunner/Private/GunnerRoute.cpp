#include "GunnerRoute.h"

#include "GunnerGameMode.h"
#include "GunnerSpawner.h"
#include "GunnerZombie.h"
#include "PlayerFormation.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void AGunnerRoute::BuildDefaultTimeline()
{
    using Reward = ERouteReward;
    auto Choice = [](float Time, FRouteChoice Left, FRouteChoice Right)
    {
        FRouteCue Cue;
        Cue.Time = Time;
        Cue.Left = Left;
        Cue.Right = Right;
        return Cue;
    };
    auto Pack = [](float Time, int32 Columns, int32 Depth, float X, float HP)
    {
        FRouteCue Cue;
        Cue.Time = Time;
        Cue.Kind = ERouteCueKind::EnemyPack;
        Cue.Columns = Columns;
        Cue.Depth = Depth;
        Cue.Offset = X;
        Cue.Health = HP;
        return Cue;
    };

    SupplyCycle = {
        {{Reward::Add, -1, 2, 3}, {Reward::Add, -3, 4, 2}},
        {{Reward::Power, 5}, {Reward::Rapid, 5}},
        {{Reward::Add, -3, 4, 3}, {Reward::Add, -1, 2, 3}},
        {{Reward::Medkit, 7}, {Reward::Power, 8}},
        {{Reward::Add, -1, 2, 3}, {Reward::Add, -3, 4, 3}},
        {{Reward::Rapid, 9}, {Reward::Medkit, 6}},
    };

    Timeline =
    {
        Choice(0.f, {Reward::Add, -2, 7, 1}, {Reward::Add, 3, 6, 2}),
        Choice(2.f, {Reward::Rapid, 7}, {Reward::Power, 7}),
        Pack(3.6f, 4, 2, 0.f, 0.38f),
        Pack(7.3f, 3, 2, 240.f, 0.48f),
        Choice(9.f, {Reward::Multiply, 2, 2}, {Reward::Add, -4, 8, 3}),
        Pack(11.4f, 4, 3, -145.f, 0.55f),
        Pack(14.f, 4, 2, 140.f, 0.62f),
        Choice(15.8f, {Reward::Medkit, 10}, {Reward::Rapid, 19}),
        Pack(18.f, 6, 3, 0.f, 0.70f),
        Pack(21.f, 3, 3, -215.f, 0.85f),
        Choice(22.8f, {Reward::Add, -6, 9, 4}, {Reward::Multiply, 2, 2}),
        Pack(25.f, 5, 3, 0.f, 1.05f),
        Pack(27.6f, 3, 3, 260.f, 0.95f),
        Choice(29.5f, {Reward::Power, 26}, {Reward::Medkit, 12}),
        Pack(31.f, 5, 4, 0.f, 1.48f),
        Pack(34.8f, 4, 2, -170.f, 1.36f),
        Choice(36.f, {Reward::Add, 3, 6, 7}, {Reward::Add, -8, 12, 12}),
        Pack(38.6f, 6, 4, 0.f, 1.75f),
        Pack(42.f, 3, 4, 220.f, 1.28f),
        Choice(43.8f, {Reward::Rapid, 32}, {Reward::Power, 32}),
        Pack(46.f, 6, 4, 0.f, 1.95f),
        Choice(49.f, {Reward::Medkit, 15}, {Reward::Power, 38}),
        Pack(51.f, 5, 3, 0.f, 1.55f),
    };
}

void FRouteChoice::Sanitize()
{
    const int32 Minimum = Reward == ERouteReward::Add ? -999 : 1;
    Value = FMath::Clamp(Value, Minimum, 999);
    Limit = FMath::Clamp(Limit, Value, 999);
    ShotsPerStep = IsGate() ? FMath::Clamp(ShotsPerStep, 1, 1000) : 1;
}

int32 FGunnerEndlessGateDifficulty::StageAt(float Seconds) const
{
    const float Stages = FMath::Max(0.f, Seconds) / FMath::Max(1.f, SecondsPerStage);
    return FMath::FloorToInt(FMath::Min(Stages, float(FMath::Clamp(MaxStage, 0, 100))));
}

FRouteChoice FGunnerEndlessGateDifficulty::Apply(FRouteChoice Choice, int32 Stage, float HitsPerSecond, bool bFirst) const
{
    Choice.Sanitize();
    if (!Choice.IsGate() || Choice.IsReady())
    {
        return Choice;
    }
    if (bFirst && Choice.Reward == ERouteReward::Add)
    {
        Choice.Value = FMath::Min(Choice.Limit, Choice.Value + FMath::Clamp(OpeningBonus, 0, 99));
    }
    // 降低初值，同时让大编队也需要持续集中射击。保留模板的奖励上限和最低命中要求。
    const int32 Steps = FMath::Clamp(Stage, 0, FMath::Clamp(MaxStage, 0, 100));
    Choice.Value -= Steps * FMath::Clamp(PenaltyPerStage, 0, 99);
    const float Required = Steps * FMath::Max(0.f, FocusTimePerStage) * HitsPerSecond;
    Choice.ShotsPerStep = FMath::Max(Choice.ShotsPerStep, FMath::RoundToInt(FMath::Clamp(Required, 0.f, 1000.f)));
    Choice.Sanitize();
    return Choice;
}

bool FRouteSide::Hit()
{
    if (IsReady())
    {
        return false;
    }
    if (++Hits >= ShotsPerStep)
    {
        Hits = 0;
        Value += IsGate() ? 1 : -1;
    }
    return true;
}

int32 FRouteChoice::UncappedResult(int32 Size) const
{
    return Reward == ERouteReward::Multiply ? Size * Value : Size + Value;
}

int32 FRouteChoice::Result(int32 Size, int32 MaxSize) const
{
    return FMath::Clamp(UncappedResult(Size), 1, FMath::Max(1, MaxSize));
}

const TCHAR* FRouteChoice::Label() const
{
    switch (Reward)
    {
    case ERouteReward::Rapid: return TEXT("射速");
    case ERouteReward::Power: return TEXT("威力");
    case ERouteReward::Medkit: return TEXT("治疗");
    case ERouteReward::Weapon: return TEXT("换枪");
    default: return TEXT("增援");
    }
}

bool AGunnerRoute::SetTimeline(const TArray<FRouteCue>& NewTimeline)
{
    const AGunnerGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AGunnerGameMode>() : nullptr;
    if (Squad.IsValid() || (GM && GM->GetGamePhase() != EGunnerGamePhase::MainMenu))
    {
        return false;
    }
    Timeline = NewTimeline;
    return true;
}

void AGunnerRoute::StartRoute(AGunnerSpawner* InSpawner)
{
    ActiveTimeline = Timeline;
    for (FRouteCue& Cue : ActiveTimeline)
    {
        Cue.Time = FMath::Max(0.f, Cue.Time);
        Cue.Left.Sanitize();
        Cue.Right.Sanitize();
        Cue.Columns = FMath::Clamp(Cue.Columns, 1, 16);
        Cue.Depth = FMath::Clamp(Cue.Depth, 1, 16);
        Cue.Health = FMath::Max(0.01f, Cue.Health);
    }
    ActiveTimeline.StableSort([](const FRouteCue& A, const FRouteCue& B) { return A.Time < B.Time; });
    ScrollSpeed = FMath::Max(1.f, ScrollSpeed);
    PickupDistance = FMath::Max(0.f, PickupDistance);
    SpawnDistance = FMath::Max(PickupDistance + 1.f, SpawnDistance);
    FirstRowDistance = FMath::Clamp(FirstRowDistance, PickupDistance + 1.f, SpawnDistance);
    Spawner = InSpawner;
    if (InSpawner)
    {
        InSpawner->StopSpawning();
    }
    Squad = Cast<APlayerFormation>(UGameplayStatics::GetActorOfClass(this, APlayerFormation::StaticClass()));
    if (Squad.IsValid())
    {
        Squad->BeginRoute();
        Origin = Squad->GetActorLocation();
        UE_LOG(LogTemp, Display, TEXT("[Gunner] Route %s events=%d scroll=%.1f boss=%.1f squad=%d/%d"),
            *GetClass()->GetName(), ActiveTimeline.Num(), ScrollSpeed, BossTime,
            Squad->GetSquadSize(), Squad->GetSquadLimit());
    }
}

bool AGunnerRoute::GetNextChoice(FRouteChoice& Left, FRouteChoice& Right, float& Distance) const
{
    if (Rows.IsEmpty())
    {
        Left = Right = FRouteChoice();
        Distance = 0.f;
        return false;
    }
    Left = Rows[0].Left;
    Right = Rows[0].Right;
    Distance = Rows[0].Y - Origin.Y - PickupDistance;
    return true;
}

AGunnerZombie* AGunnerRoute::GetBoss() const
{
    return Boss.Get();
}

void AGunnerRoute::Announce(FString Text, bool bAlert)
{
    bWarning = bAlert;
    Message = MoveTemp(Text);
    MessageUntil = Elapsed + FMath::Max(0.f, MessageDuration);
}

void AGunnerRoute::SpawnEvent(int32 Index)
{
    const FRouteCue& Cue = ActiveTimeline[Index];
    OnCueStarted.Broadcast(Index, Cue);
    if (Cue.Kind == ERouteCueKind::Choice)
    {
        AddChoiceRow(Cue.Left, Cue.Right, Index == 0);
        return;
    }

    for (int32 Line = 0; Line < Cue.Depth; ++Line)
    {
        for (int32 Col = 0; Col < Cue.Columns; ++Col)
        {
            const float X = Cue.Offset + (Col - (Cue.Columns - 1) * 0.5f) * EnemySpacing.X + (Line % 2 ? EnemyStagger.X : -EnemyStagger.X);
            const float Y = SpawnDistance + Line * EnemySpacing.Y + (Col % 2) * EnemyStagger.Y;
            FName Type = TEXT("Basic");
            if (!Cue.EnemyType.IsNone())
            {
                Type = Cue.EnemyType;
            }
            else if (Cue.Time > TitanTime && Line == Cue.Depth - 1 && Col == Cue.Columns / 2)
            {
                Type = TEXT("Titan");
            }
            else if (Cue.Time > RunnerTime && Line == 0 && Col % 3 == 0)
            {
                Type = TEXT("Runner");
            }
            else if (Cue.Time > EnhancedTime && Line > 0 && (Line + Col) % 4 == 0)
            {
                Type = TEXT("Enhanced");
            }
            Spawner->SpawnRouteEnemy(Type, Origin + FVector(X, Y, 0.f), Cue.Health, false);
        }
    }
}

void AGunnerRoute::AddEndlessRow(const FGunnerSupplyPair& Pair, bool bFirst)
{
    if (!Pair.Left.IsGate() && !Pair.Right.IsGate())
    {
        AddChoiceRow(Pair.Left, Pair.Right, bFirst);
        return;
    }

    const int32 Stage = GetEndlessGateStage();
    const float Distance = (bFirst ? FirstRowDistance : SpawnDistance) - PickupDistance;
    const float HitsPerSecond = Squad->EstimateGateHitsPerSecond(Layout.Lane - Layout.Divider, Distance);
    const FRouteChoice Left = GateDifficulty.Apply(Pair.Left, Stage, HitsPerSecond, bFirst);
    const FRouteChoice Right = GateDifficulty.Apply(Pair.Right, Stage, HitsPerSecond, bFirst);
    AddChoiceRow(Left, Right, bFirst);
    UE_LOG(LogTemp, Display, TEXT("[Gunner] Endless gate t=%.1f stage=%d left=%+d/%d right=%+d/%d rate=%.1f"),
        Elapsed, Stage, Left.Value, Left.ShotsPerStep, Right.Value, Right.ShotsPerStep, HitsPerSecond);
}

void AGunnerRoute::AddChoiceRow(FRouteChoice Left, FRouteChoice Right, bool bFirst)
{
    Left.Sanitize();
    Right.Sanitize();
    FRouteRow& Row = Rows.AddDefaulted_GetRef();
    Row.Y = Row.PreviousY = Origin.Y + (bFirst ? FirstRowDistance : SpawnDistance);
    Row.Layout = Layout;
    Row.Left = FRouteSide(Left);
    Row.Right = FRouteSide(Right);
    BuildProps(Row);
}

bool AGunnerRoute::Strike(FRouteRow& Row, bool bLeft, int32 Hits)
{
    FRouteSide& Side = bLeft ? Row.Left : Row.Right;
    if (!Side.Hit())
    {
        return false;
    }
    for (int32 i = 1; i < Hits && !Side.IsReady(); ++i)
    {
        Side.Hit();
    }
    Side.FlashUntil = Elapsed + HitFlashDuration;
    if (Side.IsReady() && !Side.IsGate())
    {
        if (const auto* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
        {
            GM->PlayImpact();
        }
        if (USceneComponent* Prop = Row.Props[bLeft ? 0 : 1].Get())
        {
            Prop->SetVisibility(false, true);
        }
    }
    return true;
}

bool AGunnerRoute::TryHit(const FVector& Start, const FVector& End)
{
    // 使用弹丸与物资的相对运动求交点，散弹在分界线也可分别击中两侧。
    for (FRouteRow& Row : Rows)
    {
        if (Start.Y > Row.PreviousY + 16.f || End.Y < Row.Y - 16.f)
        {
            continue;
        }
        const double RelativeTravel = End.Y - Start.Y + Row.PreviousY - Row.Y;
        const double T = RelativeTravel > 0.0 ? FMath::Clamp((Row.PreviousY - Start.Y) / RelativeTravel, 0., 1.) : 1.;
        const float X = FMath::Lerp(Start.X, End.X, T);
        if (Row.Covers(X) && Strike(Row, X > 0.f, 1))
        {
            return true;
        }
    }
    return false;
}

void AGunnerRoute::HitWithBeam(const FVector& Start, const FGunnerBeam& Beam, EGunnerWeapon Type)
{
    for (auto& Row : Rows)
    {
        const float Distance = Row.Y - Start.Y;
        if (Distance < -16.f || Distance > Beam.Range)
        {
            continue;
        }
        const float Width = Beam.WidthAt(Distance, Type == EGunnerWeapon::Flamethrower);
        for (int32 i = 0; i < 2; ++i)
        {
            const float X = i == 0 ? Start.X : -Start.X;
            const auto& Side = i == 0 ? Row.Left : Row.Right;
            const bool bCovered = Side.IsGate() ? X + Width > Row.Layout.Divider &&
                X - Width <= 2.f * Row.Layout.Lane - Row.Layout.Divider + 22.f :
                FMath::Abs(X - Row.Layout.Lane) <= Row.Layout.BarrelRadius + Width;
            if (bCovered)
            {
                Strike(Row, i == 0, Type == EGunnerWeapon::Cannon ? 3 : 1);
            }
        }
    }
}

void AGunnerRoute::ResolveRow(FRouteRow& Row)
{
    APlayerFormation* Player = Squad.Get();
    const float X = Player->GetActorLocation().X;
    const FRouteChoice& Side = Row.At(X);
    const bool bInReach = Row.Covers(X, Player->GetFrontHalfWidth() * Row.Layout.PickupWidthScale);
    if (Side.IsGate() && !bInReach)
    {
        Announce(TEXT("移到门内才能增员"), true);
    }
    else if (Side.IsGate())
    {
        const int32 OldSize = Player->GetSquadSize();
        Player->SetSquadSize(Side.Result(OldSize, Player->GetSquadLimit()));
        const int32 Delta = Player->GetSquadSize() - OldSize;
        const int32 Surplus = Side.UncappedResult(OldSize) - Player->GetSquadLimit();
        if (Surplus > 0 && MaxBoostSeconds > 0.f && BoostMultiplier > 1.f)
        {
            // 满员之后选门仍有意义，额外队员按人数折算为增伤时间。
            BoostUntil = Elapsed + FMath::Min(MaxBoostSeconds, BoostBaseSeconds + Surplus * BoostSecondsPerSoldier);
            Announce(TEXT("编队满员   火力爆发"));
        }
        else
        {
            Announce(FString::Printf(TEXT("队员  %+d"), Delta), Delta < 0);
        }
    }
    else if (bInReach)
    {
        if (!Side.IsReady())
        {
            const float Before = Player->GetHealth();
            Player->ReceiveDamage(BarrelDamage);
            Announce(FString::Printf(TEXT("撞上物资桶   -%.0f HP"), Before - Player->GetHealth()), true);
        }
        else if (Side.Reward == ERouteReward::Weapon)
        {
            GrantWeapon();
        }
        else if (Side.Reward == ERouteReward::Medkit)
        {
            const float Before = Player->GetHealth();
            Player->Heal(MedkitHeal);
            Announce(FString::Printf(TEXT("治疗   +%.0f HP"), Player->GetHealth() - Before));
        }
        else
        {
            Player->UpgradeWeapon(Side.Reward == ERouteReward::Rapid);
            Announce(FString::Printf(TEXT("%s提升   +1"), Side.Label()));
        }
    }
    else
    {
        Announce(TEXT("错过补给"), true);
    }
    OnChoiceResolved.Broadcast(X > 0.f, Side, bInReach && (Side.IsGate() || Side.IsReady()));
    if (!bWarning)
    {
        if (const AGunnerGameMode* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>())
        {
            GM->PlayPickup();
        }
    }
    UE_LOG(LogTemp, Display, TEXT("[Gunner] Crossing t=%.1f x=%.0f size=%d hp=%.0f rapid=%d power=%d %s"),
        Elapsed, X, Player->GetSquadSize(), Player->GetHealth(), Player->GetRapid(), Player->GetPower(), *Message);
}

void AGunnerRoute::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateCamera();
    AGunnerGameMode* GM = GetWorld()->GetAuthGameMode<AGunnerGameMode>();
    if (!GM || GM->GetGamePhase() != EGunnerGamePhase::Playing)
    {
        return;
    }
    ScrollBridge(DeltaSeconds * ScrollSpeed);
    if (!Squad.IsValid() || !Spawner.IsValid())
    {
        return;
    }
    Elapsed += DeltaSeconds;
    if (GM->IsEndless())
    {
        if (!SupplyCycle.IsEmpty() && Elapsed >= NextSupply)
        {
            const FGunnerSupplyPair& Pair = SupplyCycle[SupplyIndex % SupplyCycle.Num()];
            AddEndlessRow(Pair, SupplyIndex == 0);
            NextSupply += FMath::Max(1.f, SupplyInterval);
            ++SupplyIndex;
        }
    }
    else
    {
        while (ActiveTimeline.IsValidIndex(NextEvent) && Elapsed >= ActiveTimeline[NextEvent].Time)
        {
            SpawnEvent(NextEvent++);
        }
    }
    for (FRouteRow& Row : Rows)
    {
        Row.PreviousY = Row.Y;
        Row.Y -= ScrollSpeed * DeltaSeconds;
        for (const auto& Prop : Row.Props)
        {
            if (Prop.IsValid())
            {
                Prop->AddWorldOffset(FVector(0.f, Row.Y - Row.PreviousY, 0.f));
            }
        }
    }
    while (!Rows.IsEmpty() && Rows[0].Y <= Origin.Y + PickupDistance && !Squad->IsDefeated())
    {
        ResolveRow(Rows[0]);
        ClearProps(Rows[0]);
        Rows.RemoveAt(0);
    }

    UpdateDrops(DeltaSeconds);
    if (GM->IsEndless())
    {
        return;
    }
    if (Elapsed >= BossTime && !Boss.IsValid() && !Squad->IsDefeated())
    {
        Boss = Spawner->SpawnRouteEnemy(BossType, Origin + FVector(0, BossDistance, 0), BossHealthScale, true);
        if (Boss.IsValid())
        {
            Announce(TEXT("拦截巨型感染者"), true);
            OnBossSpawned.Broadcast(Boss.Get());
        }
    }
    if (Boss.IsValid() && !Boss->IsAliveZombie())
    {
        GM->FinishRoute();
    }
}
