#include "EnginePCH.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Camera/CameraShakeBase.h"
#include <cstring>
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Navigation/NavigationSystem.h"

APlayerController::APlayerController()
    : ControlRotation(FRotator::Identitiy)
{
	PrimaryActorTick.bCanEverTick = true;
	PathFollowingComponent = CreateDefaultSubobject<UPathFollowingComponent>("PathFollowingComponent");
}

void APlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ProcessPlayerInput(DeltaTime);
}

void APlayerController::ProcessPlayerInput(float DeltaTime)
{
	if (!PossessedPawn)
		return;
	float Forward = static_cast<float>(bKeyDown[static_cast<int32>(EKeyCode::W)]) -
	                static_cast<float>(bKeyDown[static_cast<int32>(EKeyCode::S)]);
	float Right = static_cast<float>(bKeyDown[static_cast<int32>(EKeyCode::D)]) -
	              static_cast<float>(bKeyDown[static_cast<int32>(EKeyCode::A)]);

	PossessedPawn->AddControllerYawInput(MouseAxisX * LookSensitivity);
	PossessedPawn->AddControllerPitchInput(MouseAxisY * LookSensitivity);

	// ControlRotation 업데이트
	ControlRotation.Yaw += MouseAxisX * LookSensitivity;
	ControlRotation.Pitch = FMath::Clamp(
	    ControlRotation.Pitch + MouseAxisY * LookSensitivity,
	    -89.9f, 89.9f);

	MouseAxisX = MouseAxisY = 0.0f;
	// 이동 입력 무시는 WASD 키 입력만 막는다 (UE SetIgnoreMoveInput). 경로 따라가기는 입력이 아니라 계속 움직인다.
	// (예: 가렌 데모는 W/D를 스킬 키로 쓰려고 이동 입력을 막지만 우클릭 길찾기 이동은 해야 한다)
	if (IsMoveInputIgnored())
	{
		Forward = 0.0f;
		Right = 0.0f;
	}

	if (IsFollowingPath())
	{
		if (Forward != 0.0f || Right != 0.0f)
		{
			StopFollowingPath();
		}
		else
		{
			const FVector Direction = PathFollowingComponent->Update(PossessedPawn->GetActorLocation(), DeltaTime);
			if (IsFollowingPath())
				PossessedPawn->AddMovementInput(Direction);
			else if (GetPathFollowStatus() == ENavigationPathFollowStatus::Blocked)
				KRS_LOG(Warning, "[NavMesh] 이동 중 막힘: 자동 이동을 중지했습니다.");
			else if (GetPathFollowStatus() == ENavigationPathFollowStatus::ReachedPartialEnd)
				KRS_LOG(Info, "[NavMesh] 부분 경로의 끝에 도착했습니다.");
			return;
		}
	}

	const FQuat Rotation = PossessedPawn->GetMovementInputRotation().Quaternion();
	// UE와 같이 축 값(-1~1)만 넘긴다. DeltaTime은 입력을 소비해 실제로 움직이는 쪽(MovementComponent / Pawn Tick)이 곱한다.
	if (Forward != 0.0f)
		PossessedPawn->AddMovementInput(Rotation.GetForwardVector(), Forward);
	if (Right != 0.0f)
		PossessedPawn->AddMovementInput(Rotation.GetRightVector(), Right);
	if (!IsMoveInputIgnored() && Cast<ADefaultPawn>(PossessedPawn))
	{
		const float Up = static_cast<float>(bKeyDown[static_cast<int32>(EKeyCode::E)]) -
		                 static_cast<float>(bKeyDown[static_cast<int32>(EKeyCode::Q)]);
		if (Up != 0.0f)
			PossessedPawn->AddMovementInput(FVector(0, 0, 1), Up);
	}
}

void APlayerController::SetIgnoreMoveInput(bool bNewMoveInput)
{
	IgnoreMoveInput = bNewMoveInput ? IgnoreMoveInput + 1 : (std::max)(IgnoreMoveInput - 1, 0);
}

void APlayerController::Possess(APawn* InPawn)
{
	if (PossessedPawn == InPawn)
		return;
	UnPossess();
	PossessedPawn = InPawn;
	if (PossessedPawn)
	{
		PossessedPawn->PossessedBy(this);
		ControlRotation = PossessedPawn->GetActorRotation();
	}
	if (PlayerCameraManager)
		PlayerCameraManager->SetViewTarget(PossessedPawn);
}

void APlayerController::UnPossess()
{
	StopFollowingPath();
	if (PossessedPawn)
		PossessedPawn->UnPossessed();
	PossessedPawn = nullptr;
}

bool APlayerController::RequestFollowPath(const TArray<FVector>& WorldPath, float AcceptanceRadius, bool bPartial)
{
	const ACharacter* Character = Cast<ACharacter>(PossessedPawn);
	return Character && Character->CharacterMovementComponent &&
		PathFollowingComponent->SetPath(WorldPath, AcceptanceRadius, bPartial);
}

void APlayerController::StopFollowingPath()
{
	PathFollowingComponent->Reset();
}

FNavigationPathResult APlayerController::MoveToLocation(const FVector& Goal, float AcceptanceRadius,
	const FNavQueryExtent* GoalExtent)
{
	FNavigationPathResult Result;
	const auto* Character = Cast<ACharacter>(PossessedPawn);
	if (!Character || !Character->CapsuleComponent)
	{
		Result.Status = ENavigationQueryResult::Error;
		Result.FailedAt = "no possessed character";
		return Result;
	}
	if (auto* Navigation = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FVector Start = Character->GetActorLocation();
		const float HalfHeight = Character->CapsuleComponent->GetScaledCapsuleHalfHeight();
		Start.Z -= HalfHeight;
		// 캡슐 크기에 맞는 에이전트의 내비메시로 질의한다.
		FNavAgentProperties QueryAgent;
		QueryAgent.Radius = Character->CapsuleComponent->GetScaledCapsuleRadius();
		QueryAgent.Height = HalfHeight * 2.0f;
		Result = Navigation->FindPathToLocationSynchronously(Start, Goal, QueryAgent, GoalExtent);
		const bool bPartial = Result.Status == ENavigationQueryResult::PartialPath;
		if (Result.Status == ENavigationQueryResult::Success || bPartial)
		{
			if (RequestFollowPath(Result.PathPoints, AcceptanceRadius, bPartial))
				return Result;
			Result.Status = ENavigationQueryResult::Error;
			Result.FailedAt = "RequestFollowPath";
		}
	}
	StopFollowingPath();
	return Result;
}

void APlayerController::InputKey(int32 Key, bool bDown, const FVector2* /*ViewportPosition*/)
{
	if (Key < 0 || Key >= 256)
		return;
	const bool bJustPressed = bDown && !bKeyDown[Key];
	bKeyDown[Key] = bDown;
	if (!bJustPressed || !PlayerCameraManager)
		return;

	if (Key == static_cast<int32>(EKeyCode::F6))
	{
		UClass* ShakeClass = UCameraShakeBase::StaticClass();
		auto* Settings = static_cast<UCameraShakeBase*>(
		    ShakeClass->GetDefaultObject());

		if (!Settings)
			return;

		// 새 Shake를 생성할 때 복사할 테스트용 기본 설정.
		Settings->Duration = 1.0f;
		Settings->BlendInTime = 0.05f;
		Settings->BlendOutTime = 0.3f;

		Settings->RotationPitch.Amplitude = 2.0f;
		Settings->RotationPitch.Frequency = 10.0f;

		Settings->RotationYaw.Amplitude = 1.0f;
		Settings->RotationYaw.Frequency = 13.0f;

		// 이전 테스트를 끊고 새로 실행한다.
		PlayerCameraManager->StopAllCameraShakes(true);
		PlayerCameraManager->StartCameraShake(ShakeClass, 1.0f);
	}
	else if (Key == static_cast<int32>(EKeyCode::F7))
	{
		PlayerCameraManager->StopAllCameraShakes(true);
	}
}

void APlayerController::InputAxis(EGameInputAxis Axis, float Delta)
{
	if (IgnoreLookInput > 0)
		return;
	if (Axis == EGameInputAxis::MouseX)
		MouseAxisX += Delta;
	else if (Axis == EGameInputAxis::MouseY)
		MouseAxisY += Delta;
}

void APlayerController::ClearInputState()
{
	std::memset(bKeyDown, 0, sizeof(bKeyDown));
	MouseAxisX = MouseAxisY = 0.0f;
	ResetFrameInput();
}
void APlayerController::SpawnPlayerCameraManager()
{
	// 중복생성방지
	if (PlayerCameraManager || !GetWorld())
		return;

	PlayerCameraManager = GetWorld()->SpawnActor<APlayerCameraManager>();
	PlayerCameraManager->InitializeFor(this);
}
void APlayerController::UpdateCameraManager(float DeltaTime)
{
	if (PlayerCameraManager)
	{
		PlayerCameraManager->UpdateCamera(DeltaTime);
	}
}

void APlayerController::SetIgnoreLookInput(bool bIgnore)
{
	// 기존 이동 입력 차단과 같은 방식으로 요청 횟수 관리
	IgnoreLookInput = bIgnore ? IgnoreLookInput + 1 : (std::max)(IgnoreLookInput - 1, 0);
	if (bIgnore)
	{
		// 차단 전에 들어온 이동량이 다음 틱에서 카메라를 돌리지 않도록 초기화
		MouseAxisX = MouseAxisY = 0.0f;
	}
}
