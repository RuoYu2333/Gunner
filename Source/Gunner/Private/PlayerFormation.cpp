#include "PlayerFormation.h"
#include "Soldier.h"
#include "GunnerZombie.h"
#include "GunnerGameMode.h"

#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "Camera/CameraActor.h"

APlayerFormation::APlayerFormation()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot =
        CreateDefaultSubobject<USceneComponent>(
            TEXT("SceneRoot")
        );

    RootComponent = SceneRoot;
}

void APlayerFormation::BeginPlay()
{
    Super::BeginPlay();

    Health = MaxHealth;

    TargetX = GetActorLocation().X;

    for (int32 i = 0; i < InitialSoldierCount; ++i)
    {
        AddSoldier();
    }

    if (GetWorld()->GetMapName().EndsWith(TEXT("L_GunnerWorld")))
    {
        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        const FVector Origin = GetActorLocation();
        for (int32 Lane = -1; Lane <= 1; ++Lane)
        {
            const FVector Position(Lane * 320.0f, Origin.Y + 1150.0f + FMath::Abs(Lane) * 160.0f,
                Origin.Z + AGunnerZombie::StandingHalfHeight);
            if (AGunnerZombie* Zombie = GetWorld()->SpawnActor<AGunnerZombie>(
                    AGunnerZombie::StaticClass(), Position, FRotator(0.0f, 180.0f, 0.0f), SpawnParams))
            {
                Zombie->SetFormation(this);
            }
        }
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
    }
}

void APlayerFormation::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (IsDefeated())
    {
        // 失败后不再响应拖拽，按 R 重开当前关卡
        if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        {
            if (PC->IsInputKeyDown(EKeys::R))
            {
                const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
                UGameplayStatics::OpenLevel(this, FName(*LevelName));
            }
        }
        return;
    }

    UpdatePointerInput();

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

    UpdateFormation();
}

void APlayerFormation::UpdateFormation()
{
    const int32 Count = Soldiers.Num();

    const float TotalWidth =
        (Count - 1) * SoldierSpacing;

    const float StartX = -TotalWidth * 0.5f;

    for (int32 i = 0; i < Count; ++i)
    {
        if (!IsValid(Soldiers[i]))
        {
            continue;
        }

        const FVector RelativeLocation(
            StartX + i * SoldierSpacing,
            0.0f,
            0.0f
        );

        Soldiers[i]->SetActorRelativeLocation(
            RelativeLocation
        );
    }
}

void APlayerFormation::UpdatePointerInput()
{
    APlayerController* PC =
        GetWorld()->GetFirstPlayerController();

    if (!PC)
    {
        return;
    }

    float PointerX = 0.0f;
    float PointerY = 0.0f;
    bool bPressed = false;

    // 移动端触摸输入
    PC->GetInputTouchState(
        ETouchIndex::Touch1,
        PointerX,
        PointerY,
        bPressed
    );

    // PC 鼠标输入
    if (!bPressed)
    {
        bPressed =
            PC->IsInputKeyDown(
                EKeys::LeftMouseButton
            );

        if (bPressed)
        {
            bPressed =
                PC->GetMousePosition(
                    PointerX,
                    PointerY
                );
        }
    }

    if (!bPressed)
    {
        bDragging = false;
        return;
    }

    if (!bDragging)
    {
        bDragging = true;
        LastPointerX = PointerX;
        return;
    }

    const float DeltaX =
        PointerX - LastPointerX;

    LastPointerX = PointerX;

    int32 ViewportWidth = 0;
    int32 ViewportHeight = 0;

    PC->GetViewportSize(
        ViewportWidth,
        ViewportHeight
    );

    if (ViewportWidth <= 0)
    {
        return;
    }

    const float NormalizedDeltaX =
        DeltaX / static_cast<float>(ViewportWidth);

    TargetX += NormalizedDeltaX * DragWorldWidth;

    TargetX = FMath::Clamp(
        TargetX,
        MinX,
        MaxX
    );
}

void APlayerFormation::ReceiveDamage(float Amount)
{
    if (IsDefeated() || Amount <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(0.0f, Health - Amount);

    if (!IsDefeated())
    {
        return;
    }

    if (AGunnerGameMode* GameMode =
            GetWorld()->GetAuthGameMode<AGunnerGameMode>())
    {
        GameMode->NotifyPlayerDefeated();
    }
}

bool APlayerFormation::IsDefeated() const
{
    return Health <= 0.0f;
}
