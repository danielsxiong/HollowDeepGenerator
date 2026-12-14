#include "MansionGame.h"

#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UnrealClient.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, HollowDeepGenerator, "HollowDeepGenerator");

namespace
{
	FVector WorldPoint(Mansion::Point P)
	{
		return FVector(P.Y * 100, P.X * 100, 0);
	}

	enum ELayer { Room, Hall, Boundary, Landing, Coping, Tile, Rug, Border, Lamp, LayerCount };
	const FLinearColor Palette[LayerCount] = {
		{0.105f,0.045f,0.025f}, {0.18f,0.105f,0.066f}, {0.44f,0.34f,0.24f},
		{0.18f,0.38f,0.29f}, {0.085f,0.04f,0.023f}, {0.32f,0.128f,0.063f},
		{0.34f,0.048f,0.048f}, {0.78f,0.48f,0.22f}, {1.f,0.68f,0.24f}
	};
}

AMansionStage::AMansionStage()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	auto* Light = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetRelativeRotation(FRotator(-52, -35, 0));
	Light->SetIntensity(0.32f);
	Light->SetLightColor(FLinearColor(0.68f,0.77f,1.f));
	for (int32 I = 0; I < LayerCount; ++I)
	{
		auto* Layer = CreateDefaultSubobject<UInstancedStaticMeshComponent>(
			*FString::Printf(TEXT("Layer%d"), I));
		Layer->SetupAttachment(RootComponent);
		Layer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (I <= Landing) { Layer->SetCollisionProfileName(TEXT("BlockAllDynamic")); }
		BlockLayers.Add(Layer);
	}
}

bool AMansionStage::Build(int Seed, int Floor)
{
	UStaticMesh* Cube = Block.LoadSynchronous();
	UMaterialInterface* Material = Tint.LoadSynchronous();
	if (!Cube || !Material || !Ball.LoadSynchronous() || !Tube.LoadSynchronous() || !Mansion::Generate(Seed, Floor, Layout))
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot build seed %d, floor %d. Check the stage settings."), Seed, Floor);
		return false;
	}
	for (int32 I = 0; I < LayerCount; ++I)
	{
		BlockLayers[I]->ClearInstances();
		BlockLayers[I]->SetStaticMesh(Cube);
		auto* Instance = UMaterialInstanceDynamic::Create(Material, this);
		Instance->SetVectorParameterValue(TEXT("Color"), Palette[I]);
		BlockLayers[I]->SetMaterial(0, Instance);
	}
	for (UPointLightComponent* Light : Lights) { Light->DestroyComponent(); }
	Lights.Reset();
	auto Illuminate = [&](FVector Center, FLinearColor Color, float Intensity, float Radius)
	{
		auto* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocation(Center);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetLightColor(Color);
		Light->SetIntensity(Intensity);
		Light->SetAttenuationRadius(Radius);
		Light->SetSpecularScale(0.12f);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		Lights.Add(Light);
	};
	auto Place = [&](ELayer Layer, FVector Center, FVector Size)
	{
		BlockLayers[Layer]->AddInstance(FTransform(FRotator::ZeroRotator, Center, Size / 100));
	};
	for (int32 I = 0; I < Layout.Regions.Num(); ++I)
	{
		const auto& Area = Layout.Regions[I];
		const FVector A = WorldPoint(Area.Min);
		const FVector B = WorldPoint(Area.Max);
		const FVector Middle = (A+B)*0.5;
		const FVector Size = B-A;
		if (I == Layout.StairRegion)
		{
			const FVector Direction = WorldPoint(Layout.StairDirection)/100;
			const FVector Across(-Direction.Y, Direction.X, 0);
			const FVector Top = Middle - Direction*180;
			for (int32 Step = 0; Step < 6; ++Step)
			{
				double Depth = 48;
				if (Step == 5) { Depth = 120; }
				const double Height = 150 - (Step+1)*17;
				Place(Landing, Top + Direction*(48*Step + Depth/2) + FVector(0,0,Height/2-150),
					Direction.GetAbs()*Depth + Across.GetAbs()*290 + FVector(0,0,Height));
			}
			for (double Sign : {-1.,1.})
			{
				Illuminate(Top - Direction*52 + Across*(163*Sign) + FVector(0,0,102),
					FLinearColor(0.2f,1,0.74f), 750, 460);
			}
			Illuminate(Middle + FVector(0,0,90), FLinearColor(0.14f,0.8f,0.62f), 750, 540);
			continue;
		}
		if (Area.RoomIndex < 0)
		{
			Place(Hall, Middle-FVector(0,0,12), Size+FVector(0,0,24));
			if (FMath::Min(Size.X,Size.Y) >= 365 && Size.GetMax() >= 440)
			{
				Illuminate(Middle+FVector(0,0,245), FLinearColor(0.42f,0.58f,1), 310, 720);
			}
			continue;
		}
		Place(Room, Middle-FVector(0,0,12), Size+FVector(0,0,24));
		Illuminate(Middle+FVector(0,0,485), FLinearColor(0.69f,0.76f,1), 1250, 1550);
		for (double Sign : {-1.,1.})
		{
			const FVector Point = Middle + FVector(Size.X*0.3,Size.Y*0.32*Sign,0);
			Place(Coping, Point+FVector(0,0,40), FVector(16,16,80));
			Place(Lamp, Point+FVector(0,0,88), FVector(20,20,16));
			Illuminate(Point+FVector(0,0,103), FLinearColor(1,0.5f,0.19f), 320, 590);
		}
		Place(Rug, Middle+FVector(0,0,1), Size*0.46 + FVector(0,0,0.6));
		Place(Border, Middle+FVector(0,0,1.4), Size*0.42 + FVector(0,0,0.4));
		Place(Rug, Middle+FVector(0,0,1.8), Size*0.40 + FVector(0,0,0.4));
		{
			const int32 Rows = FMath::Max(1, FMath::RoundToInt((B.X-A.X)/250));
			const int32 Cols = FMath::Max(1, FMath::RoundToInt((B.Y-A.Y)/250));
			const FVector Cell((B.X-A.X)/Rows, (B.Y-A.Y)/Cols, 0);
			for (int32 X = 0; X < Rows; ++X)
			{
				for (int32 Y = 0; Y < Cols; ++Y)
				{
					const FVector Center = A + FVector(Cell.X*(X+0.5), Cell.Y*(Y+0.5), 0);
					BlockLayers[Tile]->AddInstance(FTransform(FRotator::ZeroRotator, Center,
						FVector(Cell.X-3,Cell.Y-3,1)/100));
				}
			}
		}
	}
	for (const auto& Wall : Layout.Walls)
	{
		const FVector A = WorldPoint(Wall.Start);
		const FVector B = WorldPoint(Wall.End);
		// Cut down the wall between the player and the fixed camera.
		double Height = 222;
		if (Wall.Start.X < Wall.End.X && !Wall.Shared) { Height = 72; }
		const FVector Size = (B-A).GetAbs();
		Place(Boundary, (A+B)*0.5 + FVector(0,0,Height/2-55), Size+FVector(22,22,Height+110));
		Place(Coping, (A+B)*0.5 + FVector(0,0,Height+4), Size+FVector(26,26,8));
	}
	Pursuit = MakeUnique<Mansion::Chase>();
	Pursuit->Reset(Layout);
	while (Enemies.Num() < Pursuit->Hunters.Num())
	{
		Enemies.Add(MakeCapsule(this, FLinearColor(0.95f,0.075f,0.035f)));
	}
	for (int32 I = 0; I < Enemies.Num(); ++I)
	{
		Enemies[I]->SetVisibility(I < Pursuit->Hunters.Num(), true);
	}
	UpdateChase(WorldPoint(Layout.Entrance), 0);
	UE_LOG(LogTemp, Display, TEXT("Mansion seed %d floor %d: %d rooms, %d loops, %d walls"),
		Seed, Floor + 1, Layout.RoomCount, Layout.LoopCount, Layout.Walls.Num());
	return true;
}

USceneComponent* AMansionStage::MakeCapsule(AActor* OwnerActor, FLinearColor Color)
{
	auto* Body = NewObject<USceneComponent>(OwnerActor);
	Body->SetupAttachment(OwnerActor->GetRootComponent());
	Body->RegisterComponent();
	auto Part = [&](UStaticMesh* Mesh, FVector Offset, FVector Scale, FLinearColor Paint)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(OwnerActor);
		Piece->SetupAttachment(Body);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetRelativeLocation(Offset);
		Piece->SetRelativeScale3D(Scale);
		Piece->SetStaticMesh(Mesh);
		auto* Finish = UMaterialInstanceDynamic::Create(Tint.Get(), Piece);
		Finish->SetVectorParameterValue(TEXT("Color"), Paint);
		Piece->SetMaterial(0, Finish);
		Piece->RegisterComponent();
	};
	Part(Tube.Get(), FVector::ZeroVector, FVector(0.8,0.8,1.02), Color);
	for (double Sign : {-1.,1.})
	{
		Part(Ball.Get(), FVector(0,0,Sign*51), FVector(0.8), Color);
	}
	Part(Block.Get(), FVector(37,0,40), FVector(0.16,0.55,0.19), FLinearColor(0.01f,0.023f,0.038f));
	Part(Block.Get(), FVector(46,0,40), FVector(0.025,0.32,0.065), FLinearColor::White);
	Part(Tube.Get(), FVector(0,0,-23), FVector(0.82,0.82,0.09), FLinearColor(0.022f,0.04f,0.052f));
	return Body;
}

void AMansionStage::UpdateChase(const FVector& Player, float DeltaSeconds)
{
	Pursuit->Tick(Layout, {Player.Y/100, Player.X/100}, DeltaSeconds);
	for (int32 I = 0; I < Pursuit->Hunters.Num(); ++I)
	{
		const auto& H = Pursuit->Hunters[I];
		Enemies[I]->SetWorldLocationAndRotation(WorldPoint(H.Position) + FVector(0,0,92),
			WorldPoint(H.Direction).Rotation());
	}
}

AMansionWalker::AMansionWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(42,96);
	// Top-down camera boom
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeRotation(FRotator(-60.0f, 0.0f, 0.0f));
	CameraBoom->TargetArmLength = 1200.0f;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritYaw = false;
	CameraBoom->bInheritRoll = false;

	// Top-down camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Character movement defaults for top-down feel
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = true;
	MoveComp->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	MoveComp->MaxWalkSpeed = 600.0f;
	MoveComp->BrakingDecelerationWalking = 2000.0f;

	// Don't rotate the character with the controller (top-down uses movement direction)
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
}

void AMansionWalker::BeginPlay()
{
	Super::BeginPlay();
	Stage = GetWorld()->SpawnActor<AMansionStage>();
	if (!FParse::Value(FCommandLine::Get(), TEXT("Seed="), Seed)) { Seed = FMath::Rand(); }
	FParse::Value(FCommandLine::Get(), TEXT("Floor="), Floor);
	Load(Seed, FMath::Clamp(Floor - 1, 0, 6));
	if (bReady) { Stage->MakeCapsule(this, FLinearColor(0.025f,0.95f,0.62f)); }
	if (FParse::Param(FCommandLine::Get(), TEXT("CapturePlan")))
	{
		FTimerHandle Capture;
		GetWorldTimerManager().SetTimer(Capture, []()
		{
			FScreenshotRequest::RequestScreenshot(false);
		}, 3.f, false);
	}
}

void AMansionWalker::Load(int NewSeed, int NewFloor)
{
	Seed = NewSeed;
	Floor = NewFloor;
	bReady = Stage && Stage->Build(Seed, Floor);
	if (!bReady) { return; }
	const auto& Plan = Stage->GetPlan();
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(WorldPoint(Plan.Entrance) + FVector(0,0,100), FRotator::ZeroRotator);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void AMansionWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (PC->WasInputKeyJustPressed(EKeys::N)) { Load(FMath::Rand(), 0); return; }
	if (PC->WasInputKeyJustPressed(EKeys::R)) { Load(Seed, Floor); return; }
	if (!bReady) { return; }
	const auto& Plan = Stage->GetPlan();
	const auto& Steps = Plan.Regions[Plan.StairRegion];
	const FVector P = GetActorLocation() / 100;
	const bool bAtSteps = P.Y >= Steps.Min.X && P.Y <= Steps.Max.X && P.X >= Steps.Min.Y && P.X <= Steps.Max.Y;
	if (bAtSteps && PC->WasInputKeyJustPressed(EKeys::E))
	{
		if (Floor == 6) { Load(FMath::Rand(), 0); }
		else { Load(Seed, Floor + 1); }
		return;
	}

	FVector Move(PC->IsInputKeyDown(EKeys::W) - PC->IsInputKeyDown(EKeys::S),
		PC->IsInputKeyDown(EKeys::D) - PC->IsInputKeyDown(EKeys::A), 0);
	AddMovementInput(Move.GetSafeNormal());
	Stage->UpdateChase(GetActorLocation(), DeltaSeconds);
}

AMansionGameMode::AMansionGameMode()
{
	DefaultPawnClass = AMansionWalker::StaticClass();
	HUDClass = nullptr;
}
