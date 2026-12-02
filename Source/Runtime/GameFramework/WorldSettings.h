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

	// 이 레벨에서 쓸 GameMode 오버라이드. None이면 프로젝트 기본 GameMode를 사용한다.
	UPROPERTY(EditAnywhere)
	TSubclassOf<AGameModeBase> DefaultGameMode;
};
