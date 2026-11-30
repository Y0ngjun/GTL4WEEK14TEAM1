#pragma once

#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "UObject/SubclassOf.h"
#include "WorldSettings.generated.h"

// 레벨마다 하나씩 두고 씬에 저장하는 설정 액터
UCLASS()
class AWorldSettings : public AActor
{
	GENERATED_BODY()

public:
	AWorldSettings();

	// 이 레벨에서 쓸 GameMode. None이면 기존 방식으로 플레이어를 정한다.
	UPROPERTY(EditAnywhere)
	TSubclassOf<AGameModeBase> DefaultGameMode;
};