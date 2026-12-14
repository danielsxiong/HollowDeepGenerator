#include "MansionGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMansionPlayTest, "Mansion.Play.Collision",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FMansionPlayTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const auto& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
	}
	if (!TestNotNull(TEXT("Game world"), World)) { return false; }
	APlayerController* PC = World->GetFirstPlayerController();
	if (!TestNotNull(TEXT("Local controller"), PC)) { return false; }
	TestTrue(TEXT("No gameplay HUD"), PC->GetHUD() == nullptr);
	auto* Walker = Cast<AMansionWalker>(PC->GetPawn());
	if (!TestNotNull(TEXT("Possessed walker"), Walker) || !Walker->bReady) { return false; }
	TActorIterator<AMansionStage> Stage(World);
	if (!Stage) { AddError(TEXT("Missing stage")); return false; }
	const auto& Plan = Stage->GetPlan();
	if (Walker->Seed == 13 && Walker->Floor == 0)
	{
		TestEqual(TEXT("Rooms"), Plan.RoomCount, 15);
		TestEqual(TEXT("Loops"), Plan.LoopCount, 3);
		TestEqual(TEXT("Wall count"), Plan.Walls.Num(), 272);
	}

	// Sweep the same body that receives movement input across both a
	// partition and its doorway. The test restores the original location.
	const FVector Start = Walker->GetActorLocation();
	TestTrue(TEXT("Standing on generated floor"), Walker->GetCharacterMovement()->IsMovingOnGround());
	const auto& Chase = Stage->GetChase();
	TestEqual(TEXT("One pursuer per room"), Chase.Hunters.Num(), Plan.RoomCount);
	if (Chase.Hunters.Num() > 0)
	{
		const auto& First = Chase.Hunters[0];
		TestTrue(TEXT("Pursuer spotted player"), First.Alert);
		const FVector2D Player(Start.Y / 100, Start.X / 100);
		const FVector2D Pursuer(First.Position.X, First.Position.Y);
		TestTrue(TEXT("Pursuer reached player"), FVector2D::Distance(Player,Pursuer) < 1.2);
	}
	auto Sweep = [&](Mansion::Point A, Mansion::Point B, FVector Offset)
	{
		const FVector Middle((A.Y+B.Y)*50, (A.X+B.X)*50, Start.Z);
		Walker->SetActorLocation(Middle-Offset);
		FHitResult Hit;
		Walker->SetActorLocation(Middle+Offset, true, &Hit);
		return Hit.bBlockingHit != 0;
	};
	int32 Doors = 0;
	for (int32 I = 0; I+1 < Plan.Walls.Num(); I += 2)
	{
		const auto& First = Plan.Walls[I];
		const auto& Second = Plan.Walls[I+1];
		if (!First.Shared || !Second.Shared) { break; }
		FVector Offset(100,0,0);
		if (First.Start.X == First.End.X) { Offset = FVector(0,100,0); }
		TestTrue(TEXT("Partition blocks player"), Sweep(First.Start, First.End, Offset));
		TestFalse(TEXT("Doorway passes player"), Sweep(First.End, Second.Start, Offset));
		++Doors;
	}
	TestTrue(TEXT("Checked shared doors"), Doors > 0);
	const auto& Steps = Plan.Regions[Plan.StairRegion];
	const double X = (Steps.Min.Y + Steps.Max.Y)*50;
	const double Y = (Steps.Min.X + Steps.Max.X)*50;
	FHitResult Landing;
	Walker->SetActorLocation(FVector(X,Y,150));
	Walker->SetActorLocation(FVector(X,Y,-140), true, &Landing);
	TestTrue(TEXT("Stairs support the capsule below room level"),
		Landing.bBlockingHit && Landing.ImpactPoint.Z < -10 && Landing.ImpactPoint.Z > -110);
	Walker->SetActorLocation(Start);
	return true;
}
#endif
