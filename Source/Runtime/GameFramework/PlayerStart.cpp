#include "EnginePCH.h"
#include "GameFramework/PlayerStart.h"

#include "Asset/AssetManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"

APlayerStart::APlayerStart()
{
	SetActorEnableCollision(false);

	// 배치할 때 크기를 보여 주는 캡슐. 크기는 언리얼 PlayerStart와 같다.
	CapsuleComponent = CreateDefaultSubobject<UCapsuleComponent>("CapsuleComponent");
	SetRootComponent(CapsuleComponent);
	CapsuleComponent->CapsuleRadius = 40.0f;
	CapsuleComponent->CapsuleHalfHeight = 92.0f;
	CapsuleComponent->SetCollisionProfileName(FName("NoCollision"));
	CapsuleComponent->bGenerateOverlapEvents = false;

	// +Z를 향하는 Arrow 메시를 눕혀 앞(+X)을 가리키게 한다. 에디터에서는 클릭해서 선택할 때도 쓴다.
	ArrowComponent = CreateDefaultSubobject<UStaticMeshComponent>("ArrowComponent");
	ArrowComponent->SetEditorIcon(true);
	ArrowComponent->SetHiddenInGame(true);
	ArrowComponent->SetHiddenInDetails(true);
	ArrowComponent->SetupAttachment(CapsuleComponent);
	ArrowComponent->SetStaticMesh(UAssetManager::GetAssetByPath<UStaticMesh>("Arrow"));
	ArrowComponent->SetMaterial(0, UAssetManager::GetAssetByPath<UMaterial>("EditorArrowMaterial"));
	ArrowComponent->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	ArrowComponent->SetRelativeScale3D(FVector(60.0f, 60.0f, 60.0f));
	ArrowComponent->SetCollisionProfileName(FName("NoCollision"));
	ArrowComponent->bGenerateOverlapEvents = false;
	ArrowComponent->SetCastShadow(false);
	ArrowComponent->SetReceiveShadow(false);
	ArrowComponent->bReceivesDecals = false;
}