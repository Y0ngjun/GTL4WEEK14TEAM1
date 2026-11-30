#pragma once

#include "GameFramework/Actor.h"
#include "GameModeBase.generated.h"

// 게임 규칙과 기본 Pawn을 정한다. 플레이할 때마다 새로 만들고 씬에는 저장하지 않는다.
UCLASS()
class AGameModeBase : public AActor
{
	GENERATED_BODY()

public:
	AGameModeBase();
};