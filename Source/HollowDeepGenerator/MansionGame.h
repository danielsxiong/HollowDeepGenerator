#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Character.h"
#include "Chase.h"
#include "MansionGame.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

UCLASS(Config=Engine)
class HOLLOWDEEPGENERATOR_API AMansionStage : public AActor
{
	GENERATED_BODY()

public:
	AMansionStage();
	bool Build(int Seed, int Floor);
	const Mansion::Plan& GetPlan() const { return Layout; }
	void UpdateChase(const FVector& Player, float DeltaSeconds);
	const Mansion::Chase& GetChase() const { return *Pursuit; }
	USceneComponent* MakeCapsule(AActor* Owner, FLinearColor Color);

private:
	UPROPERTY(Config)
	TSoftObjectPtr<UStaticMesh> Block;
	UPROPERTY(Config)
	TSoftObjectPtr<UStaticMesh> Ball;
	UPROPERTY(Config)
	TSoftObjectPtr<UStaticMesh> Tube;
	UPROPERTY(Config)
	TSoftObjectPtr<UMaterialInterface> Tint;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> BlockLayers;

	UPROPERTY()
	TArray<TObjectPtr<class UPointLightComponent>> Lights;

	Mansion::Plan Layout;
	TUniquePtr<Mansion::Chase> Pursuit;
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Enemies;
};

UCLASS()
class HOLLOWDEEPGENERATOR_API AMansionWalker : public ACharacter
{
	GENERATED_BODY()

public:
	AMansionWalker();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	int Seed = 0;
	int Floor = 0;
	bool bReady = false;

private:
	UPROPERTY()
	TObjectPtr<AMansionStage> Stage;
	UPROPERTY()
	TObjectPtr<class USpringArmComponent> CameraBoom;
	UPROPERTY()
	TObjectPtr<class UCameraComponent> FollowCamera;

	void Load(int NewSeed, int NewFloor);
};

UCLASS()
class HOLLOWDEEPGENERATOR_API AMansionGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AMansionGameMode();
};
