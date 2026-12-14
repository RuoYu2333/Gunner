#include "GunnerGameMode.h"

#include "GunnerHUD.h"

AGunnerGameMode::AGunnerGameMode()
{
    HUDClass = AGunnerHUD::StaticClass();
}

void AGunnerGameMode::NotifyPlayerDefeated()
{
    if (bPlayerDefeated)
    {
        return;
    }

    bPlayerDefeated = true;

    UE_LOG(LogTemp, Warning, TEXT("Gunner: player defeated, waiting for restart"));
}
