#include "EnginePCH.h"
#include "Gameplay/Vehicle/Rover.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WheeledVehicleMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Asset/AssetManager.h"
#include <cmath>

namespace
{
	constexpr const char* BodyMeshPath = "FBX/Rover_Body/Rover_Body_Static.fbx.bin";
	constexpr const char* WheelMeshPathL = "FBX/Rover_Wheel_L/Rover_Wheel_L_Static.fbx.bin";
	constexpr const char* WheelMeshPathR = "FBX/Rover_Wheel_R/Rover_Wheel_R_Static.fbx.bin";
	const char* const FenderMeshPaths[] = {
	    "FBX/Rover_Fender_FL/Rover_Fender_FL_Static.fbx.bin",
	    "FBX/Rover_Fender_FR/Rover_Fender_FR_Static.fbx.bin",
	    "FBX/Rover_Fender_RL/Rover_Fender_RL_Static.fbx.bin",
	    "FBX/Rover_Fender_RR/Rover_Fender_RR_Static.fbx.bin",
	};
	const char* const FenderMountNames[] = {"FenderMount_FL", "FenderMount_FR", "FenderMount_RL", "FenderMount_RR"};
	const char* const FenderNames[] = {"Fender_FL", "Fender_FR", "Fender_RL", "Fender_RR"};

	// Content/Moon/Rover/source/rover_export_info.json 의 값 (Blender에서 1 유닛 = 1.75 m로 맞춘 실측 크기).
	constexpr float WheelbaseHalf = 114.9f; // 앞뒤 바퀴 중심 간격의 절반 (cm)
	constexpr float TrackHalf = 89.6f;      // 좌우 바퀴 중심 간격의 절반 (cm)
	constexpr float WheelRadius = 38.8f;
	// 바퀴 메시는 타이어 중심 기준으로 허브와 안쪽 차축까지 대칭으로 담은 폭(86.8cm)으로 정규화했다.
	// 화면 폭이 맞도록 같은 값을 쓴다. PhysX 바퀴 폭은 표시용이라 주행에는 영향이 거의 없다.
	constexpr float WheelWidth = 86.8f;

	// 섀시 충돌 상자는 루트라 항상 액터 원점에 놓인다. 상자 바닥을 차축 높이에 맞추려고
	// 바퀴와 차체 메시를 상자 중심보다 이만큼 아래에 둔다. 지상고 = 바퀴 반지름(약 39cm) - 서스펜션 눌림.
	constexpr float ChassisHalfHeight = 20.0f;
	constexpr float AxleZ = -ChassisHalfHeight;

	UStaticMesh* LoadMeshOr(const char* Path, const char* Fallback)
	{
		if (UStaticMesh* Mesh = UAssetManager::GetAssetByPath<UStaticMesh>(Path))
			return Mesh;
		return Fallback ? UAssetManager::GetAssetByPath<UStaticMesh>(Fallback) : nullptr;
	}
}

ARover::ARover()
{
	// 섀시 충돌 상자: 차체 바닥판 크기 (길이 300, 폭 160, 높이 40). 바닥 = 차축 높이.
	Chassis->BoxExtent = FVector(150.0f, 80.0f, ChassisHalfHeight);

	// 차체 메시의 원점은 바퀴 4개의 가운데(차축 높이)다.
	if (UStaticMesh* Body = LoadMeshOr(BodyMeshPath, nullptr))
		Mesh->SetStaticMesh(Body);
	Mesh->SetRelativeLocation(FVector(0.0f, 0.0f, AxleZ));

	// 바퀴: 앞왼쪽, 앞오른쪽, 뒤왼쪽, 뒤오른쪽. 엔진 좌표에서 왼쪽은 -Y다.
	// 펜더는 바퀴 루트(구르는 회전 포함)가 아니라 섀시에 붙인 FenderMount 아래에 두고, UpdateWheelVisuals에서 자세를 맞춘다.
	for (int32 Index = 0; Index < NumWheels; ++Index)
	{
		const bool bFront = Index < 2;
		const bool bLeft = (Index % 2) == 0;
		WheelMeshes[Index]->SetStaticMesh(LoadMeshOr(bLeft ? WheelMeshPathL : WheelMeshPathR, "Cylinder"));

		FenderMounts[Index] = CreateDefaultSubobject<USceneComponent>(FenderMountNames[Index]);
		FenderMounts[Index]->SetupAttachment(Chassis);
		FenderMounts[Index]->SetRelativeLocation(FVector(bFront ? WheelbaseHalf : -WheelbaseHalf, bLeft ? -TrackHalf : TrackHalf, AxleZ));

		Fenders[Index] = CreateDefaultSubobject<UStaticMeshComponent>(FenderNames[Index]);
		Fenders[Index]->SetupAttachment(FenderMounts[Index]);
		Fenders[Index]->SetCollisionProfileName(FName("NoCollision"));
		if (UStaticMesh* FenderMesh = LoadMeshOr(FenderMeshPaths[Index], nullptr))
			Fenders[Index]->SetStaticMesh(FenderMesh);
	}

	// 차량 설정. Apollo LRV는 빈 차 210kg, 우주비행사 2명과 짐을 실으면 약 700kg.
	VehicleMovement->Mass = 700.0f;
	// 질량 중심을 차축보다 조금 아래로 내려 울퉁불퉁한 곳에서 잘 넘어지지 않게 한다.
	VehicleMovement->COMOffset = FVector(0.0f, 0.0f, AxleZ - 10.0f);
	// LRV는 바퀴마다 모터가 있는 4륜 구동이다. 기본값(후륜 구동)은 뒷바퀴가 뜨면 구동력이 사라져 험지에서 멈춘다.
	// 좌우/앞뒤 차동 제한(Bias)을 낮게 잡아 떠서 헛도는 바퀴로 토크가 몰리지 않게 한다.
	VehicleMovement->DifferentialSetup.DifferentialType = EVehicleDifferential4W::LimitedSlip_4W;
	VehicleMovement->DifferentialSetup.CentreBias = 1.1f;
	VehicleMovement->DifferentialSetup.FrontBias = 1.1f;
	VehicleMovement->DifferentialSetup.RearBias = 1.1f;

	TArray<FWheelSetup>& Setups = VehicleMovement->WheelSetups;
	for (int32 Index = 0; Index < NumWheels && Index < Setups.Num(); ++Index)
	{
		const bool bFront = Index < 2;
		const bool bLeft = (Index % 2) == 0;
		Setups[Index].AdditionalOffset = FVector(bFront ? WheelbaseHalf : -WheelbaseHalf, bLeft ? -TrackHalf : TrackHalf, AxleZ);
		FVehicleWheelData& Wheel = Setups[Index].Wheel;
		Wheel.ShapeRadius = WheelRadius;
		Wheel.ShapeWidth = WheelWidth;
		// 험지에서 바퀴가 땅을 놓치지 않게 서스펜션 이동 범위를 넓히고(기본 ±10cm), 조금 부드럽게 한다.
		// 펜더가 바퀴를 따라 움직이므로 많이 눌려도 타이어가 펜더를 뚫지 않는다.
		Wheel.SuspensionMaxRaise = 15.0f;
		Wheel.SuspensionMaxDrop = 20.0f;
		Wheel.SuspensionNaturalFrequency = 5.0f;
		Wheel.SuspensionDampingRatio = 0.9f;
	}

	// 차가 승용차보다 작으니 카메라를 조금 당긴다.
	SpringArm->TargetArmLength = 550.0f;
	SpringArm->TargetOffset = FVector(0.0f, 0.0f, 80.0f);

	ApplyWheelRestPose();
}

void ARover::UpdateWheelVisuals()
{
	Super::UpdateWheelVisuals();

	if (!VehicleMovement)
		return;
	const TArray<FVehicleWheelState>& States = VehicleMovement->GetWheelStates();
	if (States.Num() < NumWheels)
		return;
	for (int32 Index = 0; Index < NumWheels; ++Index)
	{
		if (!FenderMounts[Index])
			continue;
		const FTransform& Pose = States[Index].LocalPose;
		// 바퀴 축(Y)은 구르는 회전에 영향을 받지 않으므로, 축 방향에서 조향 Yaw만 뽑는다.
		// 축이 (0,1,0)이면 Yaw 0. 앞 방향 = 축을 Z 기준 -90° 돌린 (Axle.Y, -Axle.X).
		const FVector Axle = Pose.Rotation.RotateVector(FVector(0.0f, 1.0f, 0.0f));
		const float SteerYaw = std::atan2(-Axle.X, Axle.Y) * (180.0f / 3.14159265f);
		FenderMounts[Index]->SetRelativeLocation(Pose.Location);
		FenderMounts[Index]->SetRelativeRotation(FRotator(0.0f, SteerYaw, 0.0f));
	}
}
