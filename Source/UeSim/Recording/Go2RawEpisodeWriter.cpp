#include "Recording/Go2RawEpisodeWriter.h"

#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Recording/Go2RgbVideoWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FGo2RawEpisodeWriter::FGo2RawEpisodeWriter() = default;
FGo2RawEpisodeWriter::~FGo2RawEpisodeWriter() { Finalize(); }

bool FGo2RawEpisodeWriter::Initialize(const FGo2EpisodeWriterConfig& InConfig)
{
	if (bInitialized)
	{
		return true;
	}

	Config = InConfig;
	IFileManager::Get().MakeDirectory(*Config.OutputDirectory, true);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(Config.OutputDirectory, TEXT("rgb")), true);
	IFileManager::Get().MakeDirectory(*FPaths::Combine(Config.OutputDirectory, TEXT("depth")), true);

	FramesArchive.Reset(IFileManager::Get().CreateFileWriter(*FPaths::Combine(Config.OutputDirectory, TEXT("frames.jsonl"))));
	EventsArchive.Reset(IFileManager::Get().CreateFileWriter(*FPaths::Combine(Config.OutputDirectory, TEXT("events.jsonl"))));
	if (!FramesArchive || !EventsArchive)
	{
		return false;
	}

	for (const FString& CameraName : Config.CameraNames)
	{
		const FString DepthDirectory = FPaths::Combine(Config.OutputDirectory, TEXT("depth"), CameraName);
		IFileManager::Get().MakeDirectory(*DepthDirectory, true);
		DepthDirectories.Add(CameraName, DepthDirectory);

		TUniquePtr<FGo2RgbVideoWriter> Writer = MakeUnique<FGo2RgbVideoWriter>();
		const FString VideoPath = FPaths::Combine(Config.OutputDirectory, TEXT("rgb"), FString::Printf(TEXT("%s.mp4"), *CameraName));
		if (Writer->Initialize(VideoPath, Config.CaptureWidth, Config.CaptureHeight, Config.FramesPerSecond))
		{
			RgbWriters.Add(CameraName, MoveTemp(Writer));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("Failed to initialize RGB writer for %s. RGB video will be skipped for this camera."), *CameraName);
		}
	}

	bInitialized = true;
	return true;
}

void FGo2RawEpisodeWriter::AppendFrame(const TSharedRef<FJsonObject>& FrameObject)
{
	if (bInitialized && FramesArchive)
	{
		WriteJsonLine(*FramesArchive, FrameObject);
	}
}

void FGo2RawEpisodeWriter::AppendEvent(const TSharedRef<FJsonObject>& EventObject)
{
	if (bInitialized && EventsArchive)
	{
		WriteJsonLine(*EventsArchive, EventObject);
	}
}

bool FGo2RawEpisodeWriter::AppendRgbFrame(const FString& CameraName, const TArray<FColor>& Pixels, int64 FrameIndex)
{
	if (!bInitialized)
	{
		return false;
	}
	if (TUniquePtr<FGo2RgbVideoWriter>* Writer = RgbWriters.Find(CameraName))
	{
		return (*Writer)->WriteFrame(Pixels, FrameIndex);
	}
	return false;
}

bool FGo2RawEpisodeWriter::AppendDepthFrame(const FString& CameraName, const TArray<uint16>& Pixels, int32 Width, int32 Height, int64 FrameIndex)
{
	if (!bInitialized || Pixels.Num() != Width * Height)
	{
		return false;
	}

	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	if (!ImageWrapper.IsValid())
	{
		return false;
	}
	if (!ImageWrapper->SetRaw(Pixels.GetData(), Pixels.Num() * sizeof(uint16), Width, Height, ERGBFormat::Gray, 16))
	{
		return false;
	}

	const TArray64<uint8>& Compressed = ImageWrapper->GetCompressed();
	return FFileHelper::SaveArrayToFile(Compressed, *BuildDepthPngPath(CameraName, FrameIndex));
}

void FGo2RawEpisodeWriter::WriteEpisodeMeta(const TSharedRef<FJsonObject>& MetaObject)
{
	if (!bInitialized)
	{
		return;
	}

	FString JsonString;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&JsonString);
	FJsonSerializer::Serialize(MetaObject, Writer);
	FFileHelper::SaveStringToFile(JsonString, *FPaths::Combine(Config.OutputDirectory, TEXT("episode_meta.json")));
}

void FGo2RawEpisodeWriter::Finalize()
{
	if (!bInitialized)
	{
		return;
	}

	for (TPair<FString, TUniquePtr<FGo2RgbVideoWriter>>& Pair : RgbWriters)
	{
		Pair.Value->Finalize();
	}
	RgbWriters.Empty();
	FramesArchive.Reset();
	EventsArchive.Reset();
	DepthDirectories.Empty();
	bInitialized = false;
}

bool FGo2RawEpisodeWriter::IsInitialized() const
{
	return bInitialized;
}

bool FGo2RawEpisodeWriter::WriteJsonLine(FArchive& Archive, const TSharedRef<FJsonObject>& Object) const
{
	FString JsonString;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&JsonString);
	if (!FJsonSerializer::Serialize(Object, Writer))
	{
		return false;
	}

	JsonString.AppendChar(TEXT('\n'));
	FTCHARToUTF8 Utf8(*JsonString);
	Archive.Serialize((void*)Utf8.Get(), Utf8.Length());
	return true;
}

FString FGo2RawEpisodeWriter::BuildDepthPngPath(const FString& CameraName, int64 FrameIndex) const
{
	const FString* DepthDirectory = DepthDirectories.Find(CameraName);
	return DepthDirectory ? FPaths::Combine(*DepthDirectory, FString::Printf(TEXT("%05lld.png"), FrameIndex)) : FString();
}
