#include "GunnerHUD.h"

#include "PlayerFormation.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Kismet/GameplayStatics.h"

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

void AGunnerHUD::DrawHUD()
{
    Super::DrawHUD();

    if (!Canvas)
    {
        return;
    }

    APlayerFormation* Formation = ResolvePlayerFormation();
    if (!Formation)
    {
        return;
    }

    UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;

    const float MaxHealth = FMath::Max(1.0f, Formation->GetMaxHealth());
    const float HealthRatio = FMath::Clamp(Formation->GetHealth() / MaxHealth, 0.0f, 1.0f);

    const float BarWidth = 320.0f;
    const float BarHeight = 18.0f;
    const float BarX = Canvas->SizeX * 0.5f - BarWidth * 0.5f;
    const float BarY = 40.0f;

    // 背景槽
    DrawRect(FLinearColor(0.05f, 0.05f, 0.05f, 0.75f),
        BarX - 2.0f, BarY - 2.0f, BarWidth + 4.0f, BarHeight + 4.0f);

    // 当前血量
    DrawRect(FLinearColor(0.85f, 0.15f, 0.12f, 0.95f),
        BarX, BarY, BarWidth * HealthRatio, BarHeight);

    if (Font)
    {
        const FString HealthText = FString::Printf(
            TEXT("HP  %.0f / %.0f"),
            Formation->GetHealth(),
            MaxHealth);

        DrawText(HealthText, FLinearColor::White,
            BarX, BarY + BarHeight + 8.0f, Font, 1.1f);
    }

    if (!Formation->IsDefeated())
    {
        return;
    }

    // 失败遮罩
    const float CenterX = Canvas->SizeX * 0.5f;
    const float CenterY = Canvas->SizeY * 0.5f;

    DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f),
        0.0f, CenterY - 90.0f, static_cast<float>(Canvas->SizeX), 180.0f);

    if (!Font)
    {
        return;
    }

    const FString DefeatText(TEXT("DEFEATED"));
    const FString RestartText(TEXT("PRESS R TO RESTART"));

    float TextWidth = 0.0f;
    float TextHeight = 0.0f;

    GetTextSize(DefeatText, TextWidth, TextHeight, Font, 3.0f);
    DrawText(DefeatText, FLinearColor(0.95f, 0.25f, 0.2f, 1.0f),
        CenterX - TextWidth * 0.5f, CenterY - 55.0f, Font, 3.0f);

    GetTextSize(RestartText, TextWidth, TextHeight, Font, 1.4f);
    DrawText(RestartText, FLinearColor::White,
        CenterX - TextWidth * 0.5f, CenterY + 20.0f, Font, 1.4f);
}
