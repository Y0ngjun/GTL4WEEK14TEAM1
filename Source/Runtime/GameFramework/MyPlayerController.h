#pragma once

#include "GameFramework/PlayerController.h"
#include "Math/Vector2.h"
#include "MyPlayerController.generated.h"

UCLASS()
class AMyPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	void Tick(float DeltaTime) override;
	void ProcessPlayerInput(float DeltaTime) override;
	void InputAxis(EGameInputAxis Axis, float Delta) override;
	class UCameraModifier_Photo* GetPhotoModifier(bool bCreate);
	bool IsPhotoModeActive();
	bool HandlePhotoKey(int32 Key);
	void InputKey(int32 Key, bool bDown, const FVector2* ViewportPosition = nullptr) override;
	void ResetFrameInput() override;
	void SetWorldClickEnabled(bool bEnabled);
	bool IsWorldClickEnabled() const { return bWorldClickEnabled; }
	TOptional<FVector2> ConsumeCursorClick();

private:
	// 씬이 명시적으로 요청한 경우에만 클릭을 월드 피킹에 배정
	bool bWorldClickEnabled = false;

	// 컨트롤러가 피킹으로 선택하고 Lua가 아직 읽지 않은 클릭 좌표
	TOptional<FVector2> PendingCursorClick;
};
