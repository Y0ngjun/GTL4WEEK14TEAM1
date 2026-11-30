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

#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/StructuredArchive.h"
#include "Serialization/StructuredArchiveSlots.h"
#include "Serialization/Formatter/JsonArchiveOutputFormatter.h"
#include "Serialization/Formatter/JsonArchiveInputFormatter.h"

namespace
{
	// 씬 파일 형식 버전. 버전 5의 길이와 위치는 cm 단위다.
	constexpr int32 SceneVersion = 5;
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
	Ar.Close();

	// WorldSettings가 없는 예전 씬을 위해, 저장된 액터를 모두 읽은 뒤 확인한다.
	// TODO: 어느 시점에서 지울 것
	World->EnsureWorldSettings();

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
	const std::filesystem::path FilePath = FPaths::FromUtf8(FPaths::ResolveContentPath(Path));

	std::error_code Ec;
	if (!std::filesystem::is_regular_file(FilePath, Ec))
	{
		KRS_LOG(Warning, "Load: scene file not found: {}", FPaths::ToUtf8(FilePath));
		return false;
	}

	const auto FileSize = std::filesystem::file_size(FilePath, Ec);
	if (Ec)
	{
		KRS_LOG(Error, "Load: cannot get scene file size: {} ({})", FPaths::ToUtf8(FilePath), Ec.message());
		return false;
	}

	std::ifstream File(FilePath, std::ios::binary);
	if (!File.is_open())
	{
		KRS_LOG(Error, "Load: cannot open scene file: {}", FPaths::ToUtf8(FilePath));
		return false;
	}

	TArray<uint8> Bytes;
	Bytes.SetNum(static_cast<int32>(FileSize));
	File.read(reinterpret_cast<char*>(Bytes.GetData()), Bytes.Num());
	if (File.fail())
	{
		KRS_LOG(Error, "Load: cannot read scene file: {}", FPaths::ToUtf8(FilePath));
		return false;
	}

	return LoadWorldFromBytes(World, Bytes);
}