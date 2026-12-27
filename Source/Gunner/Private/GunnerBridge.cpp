#include "GunnerRoute.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float Span = 3600.f;
    const FColor Steel(49, 74, 93);
    const FColor Foam(181, 225, 227);
    const FColor Yellow(255, 171, 35);
    const FColor Dark(28, 40, 58);
    const FColor White(216, 230, 222);
    const FColor Orange(219, 72, 34);
    const FColor Teal(23, 153, 165);
}

AGunnerRoute::AGunnerRoute()
{
    PrimaryActorTick.bCanEverTick = true;
    BuildDefaultTimeline();
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Bridge")));
    Track = CreateDefaultSubobject<USceneComponent>(TEXT("Track"));
    Track->SetupAttachment(RootComponent);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> BoxAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> DrumAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneAsset(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> RoadAsset(TEXT("/Game/World/Roads/Materials/M_Road.M_Road"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PaintAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = BoxAsset.Object;
    Drum = DrumAsset.Object;
    Plane = PlaneAsset.Object;
    Asphalt = RoadAsset.Object;
    Surface = PaintAsset.Object;
}

UMaterialInterface* AGunnerRoute::Paint(FColor Color)
{
    if (TObjectPtr<UMaterialInterface>* Existing = Paints.Find(Color))
    {
        return Existing->Get();
    }
    UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Surface, this);
    Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Color));
    Paints.Add(Color, Material);
    return Material;
}

void AGunnerRoute::UpdateCamera()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !BridgeCamera.IsValid())
    {
        return;
    }

    int32 W = 0, H = 0;
    PC->GetViewportSize(W, H);
    const float Aspect = (W > 0 && H > 0) ? float(W) / H : 9.f / 16.f;
    if (FMath::IsNearlyEqual(Aspect, LastAspect))
    {
        return;
    }
    LastAspect = Aspect;
    UCameraComponent* Camera = BridgeCamera->GetCameraComponent();
    Camera->SetConstraintAspectRatio(false);
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->SetAspectRatioAxisConstraint(AspectRatio_MaintainXFOV);
    Camera->SetAspectRatio(Aspect);
    Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Max(0.254f, Aspect * 0.445f) / FMath::Max(0.25f, CameraZoom))));
}

void AGunnerRoute::PrepareLighting()
{
    // 前向着色、半透明、水和雾共用一盏主光。先遵循地图优先级，同级选较亮的一盏。
    TArray<UDirectionalLightComponent*> Lights;
    UDirectionalLightComponent* Key = nullptr;
    for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
    {
        auto* Light = Cast<UDirectionalLightComponent>(It->GetLightComponent());
        if (!Light || !Light->IsVisible() || It->IsHidden())
        {
            continue;
        }
        Lights.Add(Light);
        if (!Key || Light->ForwardShadingPriority > Key->ForwardShadingPriority ||
            (Light->ForwardShadingPriority == Key->ForwardShadingPriority && Light->Intensity > Key->Intensity))
        {
            Key = Light;
        }
    }
    if (Key)
    {
        const int32 Priority = FMath::Max3(1, KeyPriority, Key->ForwardShadingPriority);
        if (bAdjustKeyLight || Key->ForwardShadingPriority != Priority)
        {
            Key->SetMobility(EComponentMobility::Movable);
            Key->SetForwardShadingPriority(Priority);
            if (bAdjustKeyLight)
            {
                Key->SetWorldRotation(KeyRotation);
                Key->SetIntensity(Key->Intensity * FMath::Max(0.f, KeyIntensityScale));
            }
        }
        // 多盏地图灯并列时只降级并列者，保留其他灯的朝向和强度。
        for (UDirectionalLightComponent* Light : Lights)
        {
            if (Light != Key && Light->ForwardShadingPriority == Priority)
            {
                Light->SetMobility(EComponentMobility::Movable);
                Light->SetForwardShadingPriority(Priority - 1);
            }
        }
    }
    if (bEnableFillLight && FillIntensity > 0.f)
    {
        auto* Fill = NewObject<UDirectionalLightComponent>(this);
        Fill->SetupAttachment(RootComponent);
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetForwardShadingPriority(0);
        Fill->SetWorldRotation(FillRotation);
        Fill->SetIntensity(FillIntensity);
        Fill->SetLightColor(FillColor);
        Fill->SetCastShadows(false);
        Fill->RegisterComponent();
    }
    UE_LOG(LogTemp, Display, TEXT("[Gunner] Lighting key=%s priority=%d fill=%s"),
        Key ? *Key->GetOwner()->GetName() : TEXT("none"), Key ? Key->ForwardShadingPriority : -1,
        bEnableFillLight && FillIntensity > 0.f ? TEXT("0") : TEXT("off"));
}

void AGunnerRoute::PrepareBridge(ACameraActor* Camera)
{
    if (Camera && bOverrideCamera)
    {
        BridgeCamera = Camera;
        Camera->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        Camera->GetCameraComponent()->SetMobility(EComponentMobility::Movable);
        Camera->SetActorLocationAndRotation(CameraLocation, CameraRotation);
        UpdateCamera();
    }
    PrepareLighting();

    // 保留地图里摆放的路面供编辑，游戏里换成可无缝循环的同材质实例。
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (It->GetStaticMeshComponent()->GetMaterial(0) == Asphalt)
        {
            It->SetActorHiddenInGame(true);
        }
    }

    // 同材质的桥面零件共用一次实例绘制。移动 Track 即可滚动整条道路。
    TMap<UMaterialInterface*, UInstancedStaticMeshComponent*> Batches;
    auto Part = [&](UMaterialInterface* Material, FVector P, FVector Size, FRotator R = FRotator::ZeroRotator)
    {
        auto& Batch = Batches.FindOrAdd(Material);
        if (!Batch)
        {
            Batch = NewObject<UInstancedStaticMeshComponent>(this);
            Batch->SetupAttachment(Track);
            Batch->SetStaticMesh(Cube);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCanEverAffectNavigation(false);
            Batch->SetMaterial(0, Material);
            Batch->RegisterComponent();
        }
        Batch->AddInstance(FTransform(R, P, Size / 100.0));
    };
    auto Box = [&](FColor Color, FVector P, FVector Size, FRotator R = FRotator::ZeroRotator)
    {
        Part(Paint(Color), P, Size, R);
    };

    Box(FColor(23, 115, 151), FVector(0, 2000, -395), FVector(60000, 40000, 80));
    FRandomStream Random(941);
    for (int32 i = 0; i < 130; ++i)
    {
        const float X = Random.FRandRange(690.f, 4100.f) * (i % 2 == 0 ? 1.f : -1.f);
        const float Y = Random.FRandRange(-Span / 2, Span / 2);
        const float Width = Random.FRandRange(32.f, 172.f);
        const FColor C = i % 4 == 0 ? FColor(77, 168, 184) : FColor(34, 132, 168);
        for (int32 Tile = -1; Tile <= 2; ++Tile)
        {
            Box(C, FVector(X, Y + Span * Tile, -355), FVector(Width, 11.f, 4.f), FRotator(0, 8, 0));
        }
    }

    for (int32 Tile = -1; Tile <= 2; ++Tile)
    {
        const float Y = Tile * Span;
        // 现有 M_Road 没有启用 InstancedStaticMeshes 的材质变体。
        UStaticMeshComponent* Deck = NewObject<UStaticMeshComponent>(this);
        Deck->SetupAttachment(Track);
        Deck->SetStaticMesh(Plane);
        Deck->SetMaterial(0, Asphalt);
        Deck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Deck->SetRelativeLocation(FVector(0, Y, 0));
        Deck->SetRelativeScale3D(FVector(12, Span / 100.f, 1));
        Deck->RegisterComponent();
        Box(Steel, FVector(0, Y, -84), FVector(1280, Span, 160));

        for (int32 S : {-1, 1})
        {
            Box(White, FVector(615*S, Y, 19), FVector(52, Span, 47));
            Box(Steel, FVector(622*S, Y, 76), FVector(14, Span, 14));
            Box(Dark, FVector(622*S, Y, 118), FVector(24, Span, 15));
            Box(Yellow, FVector(573*S, Y, 1), FVector(8, Span, 2));
            for (int32 i = -6; i < 6; ++i)
            {
                const float P = Y + i*300;
                Box(Steel, FVector(622*S, P, 80), FVector(20, 19, 90));
                Box(Yellow, FVector(615*S, P, 44), FVector(54, 122, 7));
                Box(Dark, FVector(614*S, P, 43), FVector(55, 62, 10));
                if (i % 4 == 0)
                {
                    Box(Dark, FVector(666*S, P, 128), FVector(44, 50, 275));
                    Box(Yellow, FVector(666*S, P, 207), FVector(48, 55, 44));
                    Box(White, FVector(666*S, P, 266), FVector(51, 55, 15));
                    Box(Steel, FVector(0, P, -215), FVector(1660, 128, 168));
                    Box(White, FVector(780*S, P, -311), FVector(170, 190, 210));
                }
            }

            // 两侧的集装箱驳船和尾流给移动提供近景参照物。
            const float ShipX = 1620.f * S;
            const float ShipY = Y + S * 820.f;
            Box(Dark, FVector(ShipX, ShipY, -292), FVector(540, 1410, 155));
            Box(Steel, FVector(ShipX, ShipY, -204), FVector(505, 1340, 32));
            Box(White, FVector(ShipX, ShipY - 500, -92), FVector(425, 205, 198));
            Box(Dark, FVector(ShipX, ShipY - 500, 2), FVector(441, 221, 36));
            Box(White, FVector(ShipX, ShipY - 500, 38), FVector(460, 250, 40));
            Box(Orange, FVector(ShipX, ShipY - 500, 90), FVector(85, 85, 75));
            for (int32 Col = -1; Col <= 1; ++Col)
            {
                for (int32 Line = 0; Line < 3; ++Line)
                {
                    const float X = ShipX + Col * 151;
                    const float L = ShipY + Line * 337 - 178;
                    const float Height = Line == 1 || Col == S ? 260.f : 130.f;
                    const FColor C = (Line + Col + S + 3) % 3 == 0 ? Orange : (Col == Line ? Yellow : Teal);
                    Box(C, FVector(X, L, -185 + Height/2), FVector(140, 320, Height));
                    for (int32 Rib = -2; Rib <= 2; ++Rib)
                    {
                        Box(C, FVector(X + 24*Rib, L, -185 + Height), FVector(9, 312, 9));
                    }
                }
            }
            for (int32 Side : {-1, 1})
            {
                Box(Foam, FVector(ShipX + 305*Side, ShipY - 340, -354), FVector(18, 880, 5), FRotator(0, 4*Side, 0));
            }
        }
    }
}

void AGunnerRoute::ScrollBridge(float Distance)
{
    Travel = FMath::Fmod(Travel + Distance, Span);
    Track->SetRelativeLocation(FVector(0.f, -Travel, 0.f));
}

void AGunnerRoute::BuildProps(FRouteRow& Row)
{
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const float X = Side == 0 ? Row.Layout.Lane : -Row.Layout.Lane;
        const FRouteChoice& Choice = Row.At(X);
        USceneComponent* Mount = NewObject<USceneComponent>(this);
        Mount->SetupAttachment(RootComponent);
        Mount->SetRelativeLocation(FVector(X, Row.Y, Origin.Z));
        Mount->RegisterComponent();
        Row.Props[Side] = Mount;

        auto Add = [&](UStaticMesh* Mesh, FColor Color, FVector Offset, FVector Size)
        {
            UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
            Piece->SetupAttachment(Mount);
            Piece->SetStaticMesh(Mesh);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetRelativeLocation(Offset);
            Piece->SetRelativeScale3D(Size / 100.);
            Piece->SetMaterial(0, Paint(Color));
            Piece->RegisterComponent();
        };
        if (Choice.IsGate())
        {
            for (int32 S : {-1, 1})
            {
                Add(Cube, Dark, FVector(S * Row.Layout.GatePostOffset(), 0, 124), FVector(22, 36, 248));
                Add(Cube, White, FVector(S * Row.Layout.GatePostOffset(), 0, 238), FVector(26, 40, 18));
                Add(Cube, Yellow, FVector(S * Row.Layout.GatePostOffset(), 0, 25), FVector(36, 56, 50));
            }
        }
        else
        {
            Add(Drum, Orange, FVector(0, 0, 109), FVector(191, 191, 210));
            for (float Z : {14.f, 65.f, 158.f, 211.f})
            {
                Add(Drum, Dark, FVector(0, 0, Z), FVector(204, 204, 19));
            }
            Add(Drum, Yellow, FVector(0, 0, 223), FVector(164, 164, 9));
            Add(Drum, Steel, FVector(38, 26, 232), FVector(32, 32, 10));
        }
    }
}

void AGunnerRoute::ClearProps(FRouteRow& Row)
{
    for (const auto& Mount : Row.Props)
    {
        if (Mount.IsValid())
        {
            TArray<USceneComponent*> Parts;
            Mount->GetChildrenComponents(true, Parts);
            for (USceneComponent* Part : Parts)
            {
                Part->DestroyComponent();
            }
            Mount->DestroyComponent();
        }
    }
}
