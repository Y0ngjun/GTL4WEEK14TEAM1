#include "EnginePCH.h"
#include "GameFramework/KurisuGameMode.h"

#include "GameFramework/Actor/KurisuCharacter.h"

AKurisuGameMode::AKurisuGameMode()
{
	DefaultPawnClass = AKurisuCharacter::StaticClass();
}