#include "Recording/Go2RawEpisodeWriter.h"

#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// ---------------------------------------------------------------------------
// FGo2AsyncWriteTask
// ---------------------------------------------------------------------------

FGo2AsyncWriteTask::FGo2AsyncWriteTask(FGo2WriteRequest&& InRequest, IImageWrapperModule* InImageModule)
	: Request(MoveTemp(InRequest))
	, ImageModule(InImageModule)
{
}

void FGo2AsyncWriteTask::DoWork()
{
	if (!ImageModule || Request.FilePath.IsEmpty())
	{
		return;
	}

	TSharedPtr<IImageWrapper> ImageWrapper = ImageModule->CreateImageWrapper(EImageFormat::PNG);
	if (!ImageWrapper.IsValid())
	{
		return;
	}

	bool bSetOk = false;
	if (Request.bIsDepth)
	{
		bSetOk = ImageWrapper->SetRaw(
			Request.PixelData.GetData(),
			Request.PixelData.Num(),
			Request.Width,
			Request.Height,
			ERGBFormat::Gray,
			16);
	}
	else
	{
		bSetOk = ImageWrapper->SetRaw(
			Request.PixelData.GetData(),
			Request.PixelData.Num(),
			Request.Width,
			Request.Height,
			ERGBFormat::BGRA,
			8);
	}

	if (!bSetOk)
	{
		return;
	}

	const TArray64<uint8>& Compressed = ImageWrapper->GetCompressed();
	FFileHelper::SaveArrayToFile(Compressed, *Request.FilePath);
}

// ---------------------------------------------------------------------------
// FGo2RawEpisodeWriter
// ---------------------------------------------------------------------------

FGo2RawEpisodeWriter::FGo2RawEpisodeWriter() = default;

FGo2RawEpisodeWriter::~FGo2RawEpisodeWriter()
{
	Finalize();
}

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
		const FString RgbDirectory = FPaths::Combine(Config.OutputDirectory, TEXT("rgb"), CameraName);
		IFileManager::Get().MakeDirectory(*RgbDirectory, true);
		RgbDirectories.Add(CameraName, RgbDirectory);

		const FString DepthDirectory = FPaths::Combine(Config.OutputDirectory, TEXT("depth"), CameraName);
		IFileManager::Get().MakeDirectory(*DepthDirectory, true);
		DepthDirectories.Add(CameraName, DepthDirectory);
	}

	// Cache the ImageWrapper module once — it stays loaded for the engine lifetime.
	CachedImageModule = FModuleManager::GetModulePtr<IImageWrapperModule>(TEXT("ImageWrapper"));
	if (!CachedImageModule)
	{
		CachedImageModule = &FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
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

bool FGo2RawEpisodeWriter::EnqueueRgbWrite(const FString& CameraName, TArray<FColor>&& Pixels, int64 FrameIndex)
{
	if (!bInitialized || !CachedImageModule)
	{
		return false;
	}

	if (Pixels.Num() != Config.CaptureWidth * Config.CaptureHeight)
	{
		return false;
	}

	// Reap finished tasks before enqueueing to keep the list bounded.
	ReapCompletedTasks();

	FGo2WriteRequest Request;
	Request.FilePath = BuildRgbPngPath(CameraName, FrameIndex);
	Request.Width = Config.CaptureWidth;
	Request.Height = Config.CaptureHeight;
	Request.bIsDepth = false;
	// Move raw pixel bytes into the request.
	Request.PixelData.SetNumUninitialized(Pixels.Num() * sizeof(FColor));
	FMemory::Memcpy(Request.PixelData.GetData(), Pixels.GetData(), Request.PixelData.Num());

	FAsyncTask<FGo2AsyncWriteTask>* Task = new FAsyncTask<FGo2AsyncWriteTask>(MoveTemp(Request), CachedImageModule);
	InFlightTasks.Add(Task);
	Task->StartBackgroundTask();
	return true;
}

bool FGo2RawEpisodeWriter::EnqueueDepthWrite(const FString& CameraName, TArray<uint16>&& Pixels, int32 Width, int32 Height, int64 FrameIndex)
{
	if (!bInitialized || !CachedImageModule)
	{
		return false;
	}

	if (Pixels.Num() != Width * Height)
	{
		return false;
	}

	ReapCompletedTasks();

	FGo2WriteRequest Request;
	Request.FilePath = BuildDepthPngPath(CameraName, FrameIndex);
	Request.Width = Width;
	Request.Height = Height;
	Request.bIsDepth = true;
	Request.PixelData.SetNumUninitialized(Pixels.Num() * sizeof(uint16));
	FMemory::Memcpy(Request.PixelData.GetData(), Pixels.GetData(), Request.PixelData.Num());

	FAsyncTask<FGo2AsyncWriteTask>* Task = new FAsyncTask<FGo2AsyncWriteTask>(MoveTemp(Request), CachedImageModule);
	InFlightTasks.Add(Task);
	Task->StartBackgroundTask();
	return true;
}

bool FGo2RawEpisodeWriter::EnqueueDepthWriteRaw(const FString& CameraName, TArray<FFloat16>&& RawDepth, int32 Width, int32 Height, int64 FrameIndex)
{
	if (!bInitialized || !CachedImageModule)
	{
		return false;
	}

	if (RawDepth.Num() != Width * Height)
	{
		return false;
	}

	ReapCompletedTasks();

	// Convert float16 → uint16 here, then pass to the normal write path.
	// This runs on the game thread but is just a fast bulk conversion;
	// alternatively we could defer to the write task, but the memcpy cost
	// is negligible compared to PNG compression.
	const int32 NumPixels = Width * Height;
	TArray<uint16> DepthPixels;
	DepthPixels.SetNumUninitialized(NumPixels);
	for (int32 i = 0; i < NumPixels; ++i)
	{
		const float Value = RawDepth[i].GetFloat();
		DepthPixels[i] = static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(Value), 0, 65535));
	}

	FGo2WriteRequest Request;
	Request.FilePath = BuildDepthPngPath(CameraName, FrameIndex);
	Request.Width = Width;
	Request.Height = Height;
	Request.bIsDepth = true;
	Request.PixelData.SetNumUninitialized(DepthPixels.Num() * sizeof(uint16));
	FMemory::Memcpy(Request.PixelData.GetData(), DepthPixels.GetData(), Request.PixelData.Num());

	FAsyncTask<FGo2AsyncWriteTask>* Task = new FAsyncTask<FGo2AsyncWriteTask>(MoveTemp(Request), CachedImageModule);
	InFlightTasks.Add(Task);
	Task->StartBackgroundTask();
	return true;
}

void FGo2RawEpisodeWriter::ReapCompletedTasks()
{
	for (int32 i = InFlightTasks.Num() - 1; i >= 0; --i)
	{
		if (InFlightTasks[i]->IsDone())
		{
			delete InFlightTasks[i];
			InFlightTasks.RemoveAtSwap(i);
		}
	}
}

int32 FGo2RawEpisodeWriter::GetPendingTaskCount() const
{
	return InFlightTasks.Num();
}

void FGo2RawEpisodeWriter::FlushPendingWrites()
{
	for (FAsyncTask<FGo2AsyncWriteTask>* Task : InFlightTasks)
	{
		Task->EnsureCompletion();
		delete Task;
	}
	InFlightTasks.Empty();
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

	FlushPendingWrites();

	FramesArchive.Reset();
	EventsArchive.Reset();
	RgbDirectories.Empty();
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

FString FGo2RawEpisodeWriter::BuildRgbPngPath(const FString& CameraName, int64 FrameIndex) const
{
	const FString* RgbDirectory = RgbDirectories.Find(CameraName);
	return RgbDirectory ? FPaths::Combine(*RgbDirectory, FString::Printf(TEXT("%05lld.png"), FrameIndex)) : FString();
}
