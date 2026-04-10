#pragma once

#include "CoreMinimal.h"
#include "Async/AsyncWork.h"

class FArchive;
class IImageWrapperModule;

struct FGo2EpisodeWriterConfig
{
	FString OutputDirectory;
	FString SceneDescription;
	int32 EpisodeIndex = INDEX_NONE;
	int32 CaptureWidth = 640;
	int32 CaptureHeight = 480;
	int32 FramesPerSecond = 10;
	TArray<FString> CameraNames;
};

/** Describes one image write request dispatched to a background thread. */
struct FGo2WriteRequest
{
	FString FilePath;
	TArray<uint8> PixelData;
	int32 Width = 0;
	int32 Height = 0;
	bool bIsDepth = false; // false = BGRA 8-bit RGB, true = Gray 16-bit depth
};

/** Async task that performs PNG compression + file save on a worker thread. */
class FGo2AsyncWriteTask : public FNonAbandonableTask
{
public:
	explicit FGo2AsyncWriteTask(FGo2WriteRequest&& InRequest, IImageWrapperModule* InImageModule);

	void DoWork();

	FORCEINLINE TStatId GetStatId() const
	{
		RETURN_QUICK_DECLARE_CYCLE_STAT(FGo2AsyncWriteTask, STATGROUP_ThreadPoolAsyncTasks);
	}

private:
	FGo2WriteRequest Request;
	IImageWrapperModule* ImageModule = nullptr;
};

class UESIM_API FGo2RawEpisodeWriter
{
public:
	static constexpr int32 MaxPendingTasks = 32;

	FGo2RawEpisodeWriter();
	~FGo2RawEpisodeWriter();

	bool Initialize(const FGo2EpisodeWriterConfig& InConfig);

	/** Append metadata JSON line — called from game thread. */
	void AppendFrame(const TSharedRef<FJsonObject>& FrameObject);
	void AppendEvent(const TSharedRef<FJsonObject>& EventObject);

	/** Enqueue an RGB frame for async compression + write. Pixel data is moved in. */
	bool EnqueueRgbWrite(const FString& CameraName, TArray<FColor>&& Pixels, int64 FrameIndex);

	/** Enqueue a depth frame for async compression + write. Pixel data is moved in. */
	bool EnqueueDepthWrite(const FString& CameraName, TArray<uint16>&& Pixels, int32 Width, int32 Height, int64 FrameIndex);

	/** Enqueue raw float16 depth data — conversion to uint16 happens on the background thread. */
	bool EnqueueDepthWriteRaw(const FString& CameraName, TArray<FFloat16>&& RawDepth, int32 Width, int32 Height, int64 FrameIndex);

	/** Reap completed tasks (non-blocking). Call regularly from game thread. */
	void ReapCompletedTasks();

	/** Returns the number of in-flight async write tasks. */
	int32 GetPendingTaskCount() const;

	/** Block until all pending tasks complete. Call before Finalize(). */
	void FlushPendingWrites();

	void WriteEpisodeMeta(const TSharedRef<FJsonObject>& MetaObject);
	void Finalize();
	bool IsInitialized() const;

private:
	bool WriteJsonLine(FArchive& Archive, const TSharedRef<FJsonObject>& Object) const;
	FString BuildRgbPngPath(const FString& CameraName, int64 FrameIndex) const;
	FString BuildDepthPngPath(const FString& CameraName, int64 FrameIndex) const;

	FGo2EpisodeWriterConfig Config;
	TUniquePtr<FArchive> FramesArchive;
	TUniquePtr<FArchive> EventsArchive;
	TMap<FString, FString> RgbDirectories;
	TMap<FString, FString> DepthDirectories;
	bool bInitialized = false;

	/** Cached module pointer — avoids per-frame LoadModuleChecked. */
	IImageWrapperModule* CachedImageModule = nullptr;

	/** In-flight async tasks. */
	TArray<FAsyncTask<FGo2AsyncWriteTask>*> InFlightTasks;
};
