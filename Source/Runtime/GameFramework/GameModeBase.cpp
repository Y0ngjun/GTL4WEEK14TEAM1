#include "EnginePCH.h"
#include "GameFramework/GameModeBase.h"

#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/MyPlayerController.h"

AGameModeBase::AGameModeBase()
{
	SetActorEnableCollision(false);

	DefaultPawnClass = ADefaultPawn::StaticClass();
	PlayerControllerClass = AMyPlayerController::StaticClass();
}

APlayerController* AGameModeBase::SpawnPlayerController()
{
	UWorld* World = GetWorld();
	if (!World)
		return nullptr;

	APlayerController* NewController = Cast<APlayerController>(World->SpawnActor(PlayerControllerClass));
	if (!NewController)
		KRS_LOG(Error, "{}: failed to spawn PlayerController", GetName());
	return NewController;
}

APawn* AGameModeBase::SpawnDefaultPawnAtTransform(const FTransform& SpawnTransform)
{
	UWorld* World = GetWorld();
	if (!World)
		return nullptr;

	APawn* NewPawn = Cast<APawn>(World->SpawnActor(DefaultPawnClass, NAME_None, &SpawnTransform));
	if (!NewPawn)
		KRS_LOG(Error, "{}: failed to spawn default Pawn", GetName());
	return NewPawn;
}