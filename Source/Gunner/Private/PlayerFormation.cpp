#include "PlayerFormation.h"
#include "Soldier.h"
#include "GunnerZombie.h"
#include "GunnerGameMode.h"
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
#include "Camera/CameraActor.h"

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
}

void APlayerFormation::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    if (AbilitySystemComponent)
    {
        // 单机项目直接把 Owner/Avatar 都设为编队自身；联机时应把 ASC 迁到 PlayerState
        AbilitySystemComponent->InitAbilityActorInfo(this, this);
        if (AttributeSet)
        {
            AbilitySystemComponent->AddAttributeSetSubobject(AttributeSet.Get());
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

    bInvincible = FParse::Param(FCommandLine::Get(), TEXT("GunnerInvincible"));

    UE_LOG(LogTemp, Warning,
        TEXT("[Gunner] Formation %s BeginPlay Health=%.0f Location=%s invincible=%d"),
        *GetName(), GetHealth(), *GetActorLocation().ToCompactString(), bInvincible ? 1 : 0);

    TargetX = GetActorLocation().X;

    for (int32 i = 0; i < InitialSoldierCount; ++i)
    {
        AddSoldier();
    }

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

    // 血量闭环验证模式：侧后方机位，同时拍到编队与来敌，跑完自动退出
    if (FParse::Param(FCommandLine::Get(), TEXT("GunnerHudPreview")))
    {
        FTimerHandle PreviewCamera;
        GetWorldTimerManager().SetTimer(PreviewCamera, [this, Origin]()
        {
            APlayerController* Controller = GetWorld()->GetFirstPlayerController();
            if (!Controller)
            {
                return;
            }

            const FVector CameraPosition =
                Origin + FVector(0.0f, -650.0f, 520.0f);
            const FVector CameraFocus =
                Origin + FVector(0.0f, 700.0f, 60.0f);

            ACameraActor* PreviewActor = GetWorld()->SpawnActor<ACameraActor>(
                CameraPosition,
                (CameraFocus - CameraPosition).Rotation());
            if (PreviewActor)
            {
                Controller->SetViewTarget(PreviewActor);
            }
        }, 1.0f, false);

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

    if (bInvincible)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[Gunner] Invincible: ignore %.0f damage"), Amount);
        return;
    }

    ApplyHealthDelta(-Amount);

    UE_LOG(LogTemp, Warning, TEXT("[Gunner] %s took %.0f damage -> Health %.0f"),
        *GetName(), Amount, GetHealth());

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
