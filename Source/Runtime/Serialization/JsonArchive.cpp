#include "EnginePCH.h"
#include "Core/Misc/Paths.h"
#include "JsonArchive.h"

#include "Engine/World.h"
#include "Engine/Level.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor/StaticMeshActor.h"
#include "TypeSerializer.h"
#include "Asset/AssetManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Navigation/NavigationSystem.h"
#include <limits>

#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/StructuredArchive.h"
#include "Serialization/StructuredArchiveSlots.h"
#include "Serialization/Formatter/JsonArchiveOutputFormatter.h"
#include "Serialization/Formatter/JsonArchiveInputFormatter.h"

namespace
{
	constexpr int32 SceneVersion = 5; // 월드 단위 cm
	constexpr int32 NavigationDataVersion = 1;

	FString EncodeNavigationTile(const TArray<uint8>& Data)
	{
		constexpr char Digits[] = "0123456789abcdef";
		FString Hex(static_cast<size_t>(Data.Num()) * 2, '0');
		for (int32 Index = 0; Index < Data.Num(); ++Index)
		{
			const uint8 Byte = Data[Index];
			const size_t Offset = static_cast<size_t>(Index) * 2;
			Hex[Offset] = Digits[Byte >> 4];
			Hex[Offset + 1] = Digits[Byte & 0xf];
		}
		return Hex;
	}

	bool DecodeNavigationTile(const FString& Hex, TArray<uint8>& OutData)
	{
		const size_t Count = Hex.size() / 2;
		if (Count == 0 || Hex.size() % 2 != 0 || Count > std::numeric_limits<int32>::max())
			return false;

		const auto DigitValue = [](char Char) -> int
		{
			if (Char >= '0' && Char <= '9')
				return Char - '0';
			if (Char >= 'a' && Char <= 'f')
				return Char - 'a' + 10;
			return -1;
		};
		OutData.SetNum(static_cast<int32>(Count));
		for (size_t Index = 0; Index < Count; ++Index)
		{
			const int High = DigitValue(Hex[Index * 2]);
			const int Low = DigitValue(Hex[Index * 2 + 1]);
			if (High < 0 || Low < 0)
				return false;
			OutData[static_cast<int32>(Index)] = static_cast<uint8>((High << 4) | Low);
		}
		return true;
	}
}

bool FJsonArchive::SaveWorldToBytes(UWorld* World, TArray<uint8>& OutBytes)
{
	if (!World)
		return false;

	FMemoryWriter Writer(OutBytes);
	Writer.SetIsPersistent(true); // 파일에는 Transient를 쓰지 않는다
	{
		// 선언 순서 = 소멸 역순: Ar(Close) → Formatter(dump → Writer)
		FJsonArchiveOutputFormatter Formatter(Writer);
		FStructuredArchive Ar(Formatter);

		FStructuredArchive::FRecord Root = Ar.Open().EnterRecord();
		int32 Version = SceneVersion;
		Root << SA_VALUE("Version", Version);
		World->Serialize(Root.EnterRecord("World"));

		const UNavigationSystemV1* Navigation = World->GetNavigationSystem();
		if (Navigation && Navigation->IsNavigationBuilt())
		{
			auto Entry = Root.EnterRecord("NavigationData");
			int32 DataVersion = NavigationDataVersion;
			FString Tile = EncodeNavigationTile(Navigation->GetBuiltTileData());
			Entry << SA_VALUE("Version", DataVersion) << SA_VALUE("Tile", Tile);
		}

		Ar.Close();
	}

	return !Writer.IsError();
}

bool FJsonArchive::LoadWorldFromBytes(UWorld* World, const TArray<uint8>& Bytes)
{
	if (!World)
		return false;

	FMemoryReader Reader(Bytes, true);
	FJsonArchiveInputFormatter Formatter(Reader);
	if (Reader.IsError())
	{
		KRS_LOG(Error, "Load: invalid scene data");
		return false;
	}

	FStructuredArchive Ar(Formatter);
	FStructuredArchive::FRecord Root = Ar.Open().EnterRecord();

	int32 Version = 0;
	Root << SA_VALUE("Version", Version);
	if (Version != SceneVersion)
	{
		KRS_LOG(Error, "Load: scene version {} is not supported (expected {})", Version, SceneVersion);
		return false;
	}

	World->ClearWorld();
	World->Serialize(Root.EnterRecord("World"));
	if (auto Slot = Root.TryEnterField("NavigationData", false))
	{
		auto Entry = Slot.GetValue().EnterRecord();
		int32 DataVersion = 0;
		FString Tile;
		Entry << SA_VALUE("Version", DataVersion) << SA_VALUE("Tile", Tile);

		UNavigationSystemV1* Navigation = World->GetNavigationSystem();
		TArray<uint8> Data;
		if (DataVersion != NavigationDataVersion || !Navigation ||
			!DecodeNavigationTile(Tile, Data) || !Navigation->RestoreBuiltTileData(std::move(Data)))
		{
			KRS_LOG(Warning, "[NavMesh] Scene navigation data could not be loaded. Rebuild navigation and save the scene.");
		}
	}
	Ar.Close();

	World->GetScene().BuildBVH();
	return !Reader.IsError();
}

bool FJsonArchive::SaveWorld(UWorld* World, const FString& Path)
{
	if (!World)
		return false;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		if (It->GetWorld() == World && It->GetStaticMesh() && !It->GetStaticMesh()->SaveBodySetup())
		{
			KRS_LOG(Error, "[Physics] Failed to save mesh collision asset.");
			return false;
		}
	TArray<uint8> Bytes;
	if (!SaveWorldToBytes(World, Bytes))
		return false;

	std::ofstream File(FPaths::FromUtf8(FPaths::ResolveContentPath(Path)), std::ios::binary);
	if (!File.is_open())
		return false;
	File.write(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
	return !File.fail();
}

bool FJsonArchive::LoadWorld(UWorld* World, const FString& Path)
{
	const auto ResolvedPath = FPaths::FromUtf8(FPaths::ResolveContentPath(Path));
	if (!std::filesystem::exists(ResolvedPath))
	{
		KRS_LOG(Warning, "{} is Not Exist!", Path);
		return false;
	}

	std::ifstream File(ResolvedPath, std::ios::binary);
	if (!File.is_open())
		return false;

	TArray<uint8> Bytes;
	std::error_code Error;
	const auto FileSize = std::filesystem::file_size(ResolvedPath, Error);
	if (Error || FileSize > std::numeric_limits<int32>::max())
		return false;
	Bytes.SetNum(static_cast<int32>(FileSize));
	File.read(reinterpret_cast<char*>(Bytes.GetData()), Bytes.Num());
	if (File.fail())
		return false;

	return LoadWorldFromBytes(World, Bytes);
}

// namespace
//{
//	// "FOV": [60.0] 처럼 배열 하나로 저장된 값과 숫자 하나 모두 받는다.
//	float ReadScalar(const json& Value, float Default)
//	{
//		if (Value.is_number())
//			return Value.get<float>();
//		if (Value.is_array() && !Value.empty() && Value[0].is_number())
//			return Value[0].get<float>();
//		return Default;
//	}
//
//	// 기본 씬 형식의 "PerspectiveCamera"를 메인 카메라에 적용한다.
//	// Rotation은 [Roll, Pitch, Yaw] 라디안이고, 엔진 FRotator는 도 단위다 (Pitch 양수 = 아래를 봄, 씬과 같은 방향).
//	void LoadPerspectiveCamera(UWorld* World, const json& CameraJson)
//	{
//		ACameraActor* CameraActor = World->GetMainCamera();
//		UCameraComponent* Camera = CameraActor ? CameraActor->GetCameraComponent() : nullptr;
//		if (!Camera || !CameraJson.is_object())
//			return;
//
//		if (CameraJson.contains("Location"))
//			Camera->SetRelativeLocation(CameraJson["Location"].get<FVector>());
//
//		if (CameraJson.contains("Rotation") && CameraJson["Rotation"].is_array() && CameraJson["Rotation"].size() >= 3)
//		{
//			const json& R = CameraJson["Rotation"];
//			Camera->SetRelativeRotation(FRotator(
//				FMath::RadiansToDegrees(R[1].get<float>()),    // Pitch
//				FMath::RadiansToDegrees(R[2].get<float>()),    // Yaw
//				FMath::RadiansToDegrees(R[0].get<float>())));  // Roll
//		}
//
//		if (CameraJson.contains("FOV"))
//			Camera->SetFieldOfView(ReadScalar(CameraJson["FOV"], Camera->GetFieldOfView()));
//		if (CameraJson.contains("NearClip"))
//			Camera->SetNearZ(ReadScalar(CameraJson["NearClip"], Camera->GetNearZ()));
//		if (CameraJson.contains("FarClip"))
//			Camera->SetFarZ(ReadScalar(CameraJson["FarClip"], Camera->GetFarZ()));
//	}
// }
//
// bool FJsonArchive::SaveWorld(UWorld* World, const FString& Path)
//{
//	if (!World)
//		return false;
//
//	ULevel* Level = World->GetPersistentLevel();
//
//	if (!Level)
//		return false;
//
//	json Json;
//
//	Json["Version"] = 2;
//	Json["Actors"] = json::array();
//
//	for (AActor* Actor : Level->GetActors())
//	{
//		if (!Actor || Actor->HasAnyFlags(EObjectFlags::RF_Transient))
//			continue;
//
//		json ActorJson;
//		ActorJson["Class"] = Actor->GetClass()->Name;
//		Actor->Serialize(ActorJson["Properties"], false);
//
//		for (UActorComponent* Component : Actor->GetComponents())
//		{
//			if (!Component) continue;
//			json ComponentJson;
//			ComponentJson["Name"] = Component->GetName();
//			ComponentJson["Class"] = Component->GetClass()->Name;
//			Component->Serialize(ComponentJson["Properties"], false);
//
//			ActorJson["Components"].push_back(ComponentJson);
//		}
//
//		Json["Actors"].push_back(ActorJson);
//	}
//
//	std::ofstream File(Path);
//
//	if (!File.is_open())
//		return false;
//
//	File << Json.dump(4);
//
//	File.close();
//
//	return !File.fail();
// }
//
// bool FJsonArchive::LoadWorld(UWorld* World, const FString& Path)
//{
//	if (!World)
//		return false;
//
//	if (!std::filesystem::exists(Path))
//	{
//		KRS_LOG(Warning, "{} is Not Exist!", Path);
//		return false;
//	}
//
//	std::ifstream File(Path);
//
//	if (!File.is_open())
//		return false;
//
//	json Json;
//
//	try
//	{
//		File >> Json;
//	}
//	catch (const json::parse_error&)
//	{
//		return false;
//	}
//
//	// 임시 DefaultScene.Scene 로딩용
//	if (Json.contains("Primitives"))
//	{
//		World->ClearWorld();
//		for (const auto& [KeyString, PrimJson] : Json["Primitives"].items())
//		{
//			FTransform Transform;
//			Transform.Location = PrimJson["Location"].get<FVector>();
//			Transform.Rotation = PrimJson["Rotation"].get<FRotator>();
//			Transform.Scale = PrimJson["Scale"].get<FVector>();
//
//			AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(NAME_None, &Transform);
//			UStaticMesh* Mesh = UAssetManager::GetAssetByPath<UStaticMesh>(PrimJson["ObjStaticMeshAsset"].get<FString>());
//			Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
//		}
//		World->GetScene().BuildBVH();
//
//		if (Json.contains("PerspectiveCamera"))
//			LoadPerspectiveCamera(World, Json["PerspectiveCamera"]);
//
//		return true;
//	}
//
//	if (!Json.contains("Version") || Json["Version"] != 2)
//		return false;
//
//	// 1. 모든 액터의 기본 정보를 먼저 검사
//	for (const json& ActorJson : Json["Actors"])
//	{
//		if (!ActorJson.is_object())
//			return false;
//
//		if (!ActorJson.contains("Class") ||
//			!ActorJson["Class"].is_string())
//			return false;
//
//		UClass* Class =
//			FindClass(ActorJson["Class"].get<FString>());
//
//		if (!Class || !Class->IsChildOf(AActor::StaticClass()))
//			return false;
//	}
//
//	if (!Json.contains("Actors") || !Json["Actors"].is_array())
//		return false;
//
//	World->ClearWorld();
//
//	// 3. 실제 생성
//	for (json& ActorJson : Json["Actors"])
//	{
//		if (!ActorJson.is_object())
//			return false;
//		if (!ActorJson.contains("Class") || !ActorJson["Class"].is_string())
//			return false;
//
//		UClass* Class = FindClass(ActorJson["Class"].get<FString>());
//		if (!Class || !Class->IsChildOf(AActor::StaticClass()))
//			return false;
//
//		AActor* Actor = World->SpawnActor(Class);
//		if (!Actor)
//		{
//			KRS_LOG(Warning, "Load: failed to spawn {}", ActorJson["Class"].get<FString>());
//			continue;
//		}
//		Actor->Serialize(ActorJson["Properties"], true);
//
//		for (json& ComponentJson : ActorJson["Components"])       // json → json&
//		{
//			const FName Name(ComponentJson["Name"].get<FString>());
//
//			// 이름으로 컴포넌트 찾기
//			UActorComponent* Component = nullptr;
//			for (UActorComponent* C : Actor->GetComponents())
//			{
//				if (C && C->GetFName() == Name)
//				{
//					Component = C;
//					break;
//				}
//			}
//
//			if (!Component)
//			{
//				KRS_LOG(Warning, "Load: {} has no component {}", Class->Name, Name.ToString());
//				continue;
//			}
//
//			if (Component->GetClass()->Name != ComponentJson["Class"].get<FString>())
//			{
//				KRS_LOG(Warning, "Load: component {} class mismatch", Name.ToString());
//				continue;
//			}
//
//			Component->Serialize(ComponentJson["Properties"], true);
//		}
//	}

// if (!Json.contains("NextUUID"))
//	return false;

//// 파일 검증이 끝난 뒤 Clear
// uint64 SavedNextUUID = Json["NextUUID"].get<uint64>();

// World->ClearScene();

// FEngineStatics::NextUUID = SavedNextUUID;

// if (!Json.contains("Primitives"))
//{
//	return true;
// }

// for (auto& [UUIDString, PrimitiveJson] : Json["Primitives"].items())
//{
//	uint64 UUID = std::stoull(UUIDString);

//	FTransform Transform;

//	if (PrimitiveJson.contains("Location"))
//	{
//		Transform.Location.X = PrimitiveJson["Location"][0].get<float>();
//		Transform.Location.Y = PrimitiveJson["Location"][1].get<float>();
//		Transform.Location.Z = PrimitiveJson["Location"][2].get<float>();
//	}

//	if (PrimitiveJson.contains("Rotation"))
//	{
//		Transform.Rotation.Roll = PrimitiveJson["Rotation"][0].get<float>();
//		Transform.Rotation.Pitch = PrimitiveJson["Rotation"][1].get<float>();
//		Transform.Rotation.Yaw = PrimitiveJson["Rotation"][2].get<float>();
//	}

//	if (PrimitiveJson.contains("Scale"))
//	{
//		Transform.Scale.X = PrimitiveJson["Scale"][0].get<float>();
//		Transform.Scale.Y = PrimitiveJson["Scale"][1].get<float>();
//		Transform.Scale.Z = PrimitiveJson["Scale"][2].get<float>();
//	}

//	if (!PrimitiveJson.contains("Type"))
//		continue;

//	FString TypeString = PrimitiveJson["Type"].get<FString>();

//	if (TypeString == "Other")
//		continue;

//	EPrimitiveType Type = FStringToPrimitiveType(TypeString);

//	AStaticMeshActor* Actor =
//		World->SpawnActor<AStaticMeshActor>("Test", &Transform);

//	if (!Actor)
//		continue;

//	Actor->SetPrimitiveType(Type);
//	Actor->SetUUID(UUID);
//}

//// SpawnActor하면서 증가했을 UUID를 저장 당시 값으로 복원
// FEngineStatics::NextUUID = SavedNextUUID;

//	World->GetScene().BuildBVH();
//
//	return true;
//}
